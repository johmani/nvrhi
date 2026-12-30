#!/usr/bin/env python3
"""
Reusable libclang AST inspection and refactoring tool for NVRHI / Engine.

Setup (once):
    pip install libclang

Usage:
    python Scripts/refactor-ast.py check
    python Scripts/refactor-ast.py find StringView data
    python Scripts/refactor-ast.py rename-member StringView m_data data
    python Scripts/refactor-ast.py rename-member StringView m_data data --apply
    python Scripts/refactor-ast.py getter-to-field StringView data data
    python Scripts/refactor-ast.py getter-to-field StringView data data --apply

Notes:
  - Dry-run by default; pass --apply to write edits.
  - Never reads or edits generated Libs/nvrhi.h or Libs/engine.h.
  - Auto-detects Visual Studio (via vswhere.exe) and Windows SDK on Windows.
  - After applying refactors, re-run premake5 amalgamate and verify the build.
  - Macros and uninstantiated templates may contain extra references; always
    review `git diff` and compile to catch anything libclang could not resolve.
"""

import argparse
import os
import subprocess
import sys

try:
    import clang.cindex as ci
except ImportError:
    print("ERROR: libclang is not installed. Run: pip install libclang", file=sys.stderr)
    sys.exit(1)

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))

ACTIVE_NVRHI_TUS = [
    "src/common/core.cpp",
    "src/common/dxgi-format.cpp",
    "src/common/format-info.cpp",
    "src/common/misc.cpp",
    "src/common/platform-windows.cpp",
    "src/common/utils.cpp",
    "src/d3d11/d3d11-buffer.cpp",
    "src/d3d11/d3d11-commandlist.cpp",
    "src/d3d11/d3d11-compute.cpp",
    "src/d3d11/d3d11-constants.cpp",
    "src/d3d11/d3d11-device.cpp",
    "src/d3d11/d3d11-graphics.cpp",
    "src/d3d11/d3d11-queries.cpp",
    "src/d3d11/d3d11-resource-bindings.cpp",
    "src/d3d11/d3d11-shader.cpp",
    "src/d3d11/d3d11-texture.cpp",
]

IGNORED_SUBPATHS = (
    os.path.normcase(os.path.join("Libs", "nvrhi.h")),
    os.path.normcase(os.path.join("Libs", "engine.h")),
)


def detect_windows_system_includes():
    includes = []
    vswhere = os.path.join(
        os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"),
        "Microsoft Visual Studio", "Installer", "vswhere.exe",
    )
    if os.path.isfile(vswhere):
        try:
            vs_path = subprocess.check_output(
                [vswhere, "-latest", "-property", "installationPath"],
                text=True,
            ).strip()
            msvc_root = os.path.join(vs_path, "VC", "Tools", "MSVC")
            if os.path.isdir(msvc_root):
                versions = sorted(os.listdir(msvc_root))
                if versions:
                    includes.append(os.path.join(msvc_root, versions[-1], "include"))
        except Exception:
            pass

    sdk_root = os.path.join(
        os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"),
        "Windows Kits", "10", "Include",
    )
    if os.path.isdir(sdk_root):
        versions = sorted(
            d for d in os.listdir(sdk_root)
            if os.path.isdir(os.path.join(sdk_root, d)) and d[0].isdigit()
        )
        if versions:
            latest = os.path.join(sdk_root, versions[-1])
            for sub in ("ucrt", "um", "shared"):
                p = os.path.join(latest, sub)
                if os.path.isdir(p):
                    includes.append(p)
    return includes


def build_args():
    args = [
        "-x", "c++",
        "-std=c++20",
        "-DNVRHI_HAS_D3D11=1",
        "-DNVRHI_WITH_DX11=1",
        "-DNVRHI_SHARED_LIBRARY_BUILD=0",
        f"-I{os.path.join(ROOT, 'include')}",
        f"-I{os.path.join(ROOT, 'src', 'common')}",
        f"-I{os.path.join(ROOT, 'src', 'd3d11')}",
        f"-I{os.path.join(ROOT, 'Engine')}",
        f"-I{os.path.join(ROOT, 'Libs')}",
    ]
    if os.name == "nt":
        args.extend([
            "-fms-compatibility",
            "-fms-extensions",
            "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
            "-D_WIN64",
            "-DWIN32",
            "-D_WINDOWS",
        ])
        for inc in detect_windows_system_includes():
            args.append(f"-isystem{inc}")
    return args


def in_repo(path):
    if not path:
        return False
    norm = os.path.normcase(os.path.abspath(path))
    if not norm.startswith(os.path.normcase(ROOT)):
        return False
    for ignored in IGNORED_SUBPATHS:
        if ignored in norm:
            return False
    return True


def relpath(path):
    return os.path.relpath(os.path.abspath(path), ROOT).replace("\\", "/")


def get_owner_name(cursor):
    ref = cursor.referenced
    if not ref or not ref.semantic_parent:
        return None
    return ref.semantic_parent.spelling


def parse_all_tus(tu_paths, args):
    index = ci.Index.create()
    parsed = []
    for rel in tu_paths:
        full = os.path.join(ROOT, rel)
        if not os.path.isfile(full):
            print(f"SKIP (missing): {rel}")
            continue
        tu = index.parse(full, args=args)
        errs = [d for d in tu.diagnostics if d.severity >= ci.Diagnostic.Error]
        if errs:
            print(f"{rel}: {len(errs)} error(s)")
            for e in errs[:5]:
                print(f"  {e.location.file}:{e.location.line}: {e.spelling}")
        else:
            print(f"{rel}: 0 errors")
        parsed.append((rel, tu))
    return parsed


def iter_repo_cursors(cursor):
    if cursor.location.file and in_repo(cursor.location.file.name):
        yield cursor
    for ch in cursor.get_children():
        yield from iter_repo_cursors(ch)


def apply_edits(edits, dry_run=True):
    """edits: dict[abs_path, set[(start_offset, end_offset, replacement)]]"""
    total = 0
    for path in sorted(edits):
        items = sorted(edits[path], key=lambda x: (x[0], x[1]), reverse=True)
        # Deduplicate overlapping ranges
        filtered = []
        last_start = None
        for start, end, repl in items:
            if last_start is not None and end > last_start:
                continue
            filtered.append((start, end, repl))
            last_start = start

        total += len(filtered)
        print(f"{relpath(path)}: {len(filtered)} edit(s)")
        if dry_run:
            continue

        with open(path, "rb") as f:
            data = f.read()
        for start, end, repl in filtered:
            data = data[:start] + repl.encode("utf-8") + data[end:]
        with open(path, "wb") as f:
            f.write(data)

    mode = "DRY RUN" if dry_run else "APPLIED"
    print(f"\n[{mode}] Total edits: {total}")


def cmd_check(parsed, _opts):
    return 0


def cmd_find(parsed, opts):
    hits = {}
    for _, tu in parsed:
        for c in iter_repo_cursors(tu.cursor):
            if c.spelling != opts.member:
                continue
            if c.kind in (ci.CursorKind.FIELD_DECL, ci.CursorKind.CXX_METHOD):
                parent = c.semantic_parent.spelling if c.semantic_parent else None
                if parent == opts.owner:
                    key = (relpath(c.location.file.name), c.location.line, c.location.column)
                    hits[key] = c.kind.name
            elif c.kind in (ci.CursorKind.MEMBER_REF_EXPR, ci.CursorKind.MEMBER_REF):
                if get_owner_name(c) == opts.owner:
                    key = (relpath(c.location.file.name), c.location.line, c.location.column)
                    ref_kind = c.referenced.kind.name if c.referenced else "?"
                    hits[key] = f"{c.kind.name} -> {ref_kind}"

    print(f"\n=== {opts.owner}::{opts.member} ({len(hits)} unique locations) ===")
    for (f, line, col), kind in sorted(hits.items()):
        print(f"  {f}:{line}:{col}  [{kind}]")
    return 0


def find_member_token_span(data_bytes, start_offset, name):
    target = name.encode("utf-8")
    idx = data_bytes.find(target, start_offset)
    if idx == -1:
        return None
    return (idx, idx + len(target))


def cmd_rename_member(parsed, opts):
    edits = {}
    file_cache = {}

    def get_bytes(path):
        if path not in file_cache:
            with open(path, "rb") as f:
                file_cache[path] = f.read()
        return file_cache[path]

    seen_locs = set()
    for _, tu in parsed:
        for c in iter_repo_cursors(tu.cursor):
            if c.spelling != opts.old:
                continue
            loc = c.location
            abs_path = os.path.abspath(loc.file.name)
            key = (abs_path, loc.offset)
            if key in seen_locs:
                continue

            match = False
            if c.kind == ci.CursorKind.FIELD_DECL:
                parent = c.semantic_parent.spelling if c.semantic_parent else None
                match = (parent == opts.owner)
            elif c.kind in (ci.CursorKind.MEMBER_REF_EXPR, ci.CursorKind.MEMBER_REF):
                match = (get_owner_name(c) == opts.owner)

            if not match:
                continue

            seen_locs.add(key)
            data = get_bytes(abs_path)
            # For MEMBER_REF_EXPR, spelling location can start at the base expr;
            # search forward from extent end backwards or exact token.
            tokens = list(c.get_tokens())
            span = None
            for tok in reversed(tokens):
                if tok.spelling == opts.old:
                    span = (tok.extent.start.offset, tok.extent.end.offset)
                    break
            if span is None:
                span = find_member_token_span(data, loc.offset, opts.old)
            if span is not None:
                edits.setdefault(abs_path, set()).add((span[0], span[1], opts.new))

    apply_edits(edits, dry_run=not opts.apply)
    return 0


def cmd_getter_to_field(parsed, opts):
    edits = {}
    seen_locs = set()

    for _, tu in parsed:
        for c in iter_repo_cursors(tu.cursor):
            if c.kind != ci.CursorKind.CALL_EXPR:
                continue
            children = list(c.get_children())
            if not children:
                continue
            callee = children[0]
            if callee.kind != ci.CursorKind.MEMBER_REF_EXPR:
                continue
            if callee.spelling != opts.getter:
                continue
            if get_owner_name(callee) != opts.owner:
                continue
            if not callee.referenced or callee.referenced.kind != ci.CursorKind.CXX_METHOD:
                continue

            abs_path = os.path.abspath(c.location.file.name)
            key = (abs_path, c.extent.start.offset, c.extent.end.offset)
            if key in seen_locs:
                continue
            seen_locs.add(key)

            # Replace the trailing `<getter>()` tokens with `<field>`
            tokens = list(c.get_tokens())
            # Expect ..., <getter>, (, )
            if len(tokens) >= 3 and tokens[-1].spelling == ")" and tokens[-2].spelling == "(" and tokens[-3].spelling == opts.getter:
                start = tokens[-3].extent.start.offset
                end = tokens[-1].extent.end.offset
                edits.setdefault(abs_path, set()).add((start, end, opts.field))

    apply_edits(edits, dry_run=not opts.apply)
    return 0


def cmd_unscope_enum(parsed, opts):
    edits = {}
    seen_locs = set()

    for _, tu in parsed:
        for c in iter_repo_cursors(tu.cursor):
            if c.kind == ci.CursorKind.ENUM_DECL and c.spelling == opts.name and c.is_scoped_enum():
                abs_path = os.path.abspath(c.location.file.name)
                key = (abs_path, "decl", c.extent.start.offset)
                if key not in seen_locs:
                    seen_locs.add(key)
                    tokens = list(c.get_tokens())
                    # Replace: `enum`, `class`, `<Name>` -> `enum <Name>`
                    for i in range(len(tokens) - 2):
                        if tokens[i].spelling == "enum" and tokens[i + 1].spelling == "class" and tokens[i + 2].spelling == opts.name:
                            edits.setdefault(abs_path, set()).add(
                                (tokens[i].extent.start.offset, tokens[i + 2].extent.end.offset, f"enum {opts.name}")
                            )
                            break
                    for ch in c.get_children():
                        if ch.kind == ci.CursorKind.ENUM_CONSTANT_DECL:
                            val = ch.spelling
                            toks = list(ch.get_tokens())
                            for tok in toks:
                                if tok.spelling == val:
                                    edits.setdefault(abs_path, set()).add(
                                        (tok.extent.start.offset, tok.extent.end.offset, f"{opts.name}_{val}")
                                    )
                                    break
            elif c.kind == ci.CursorKind.DECL_REF_EXPR and c.referenced and c.referenced.kind == ci.CursorKind.ENUM_CONSTANT_DECL:
                parent = c.referenced.semantic_parent
                if not parent or parent.spelling != opts.name or not parent.is_scoped_enum():
                    continue
                val = c.referenced.spelling
                abs_path = os.path.abspath(c.location.file.name)
                key = (abs_path, "ref", c.extent.start.offset, c.extent.end.offset)
                if key in seen_locs:
                    continue
                seen_locs.add(key)
                tokens = list(c.get_tokens())
                if len(tokens) >= 3 and tokens[-3].spelling == opts.name and tokens[-2].spelling == "::" and tokens[-1].spelling == val:
                    start = tokens[-3].extent.start.offset
                    end = tokens[-1].extent.end.offset
                    edits.setdefault(abs_path, set()).add((start, end, f"{opts.name}_{val}"))
                elif len(tokens) >= 1 and tokens[-1].spelling == val:
                    start = tokens[-1].extent.start.offset
                    end = tokens[-1].extent.end.offset
                    edits.setdefault(abs_path, set()).add((start, end, f"{opts.name}_{val}"))

    apply_edits(edits, dry_run=not opts.apply)
    return 0


def main():
    parser = argparse.ArgumentParser(description="libclang AST inspection & refactoring helper for NVRHI.")
    parser.add_argument("--tu", action="append", help="Extra translation unit (relative to repo root).")
    sub = parser.add_subparsers(dest="command", required=True)

    sub.add_parser("check", help="Parse active translation units and report errors.")

    p_find = sub.add_parser("find", help="Find all AST-resolved references to Owner::member.")
    p_find.add_argument("owner")
    p_find.add_argument("member")

    p_ren = sub.add_parser("rename-member", help="Rename a field declaration and its references.")
    p_ren.add_argument("owner")
    p_ren.add_argument("old")
    p_ren.add_argument("new")
    p_ren.add_argument("--apply", action="store_true")

    p_g2f = sub.add_parser("getter-to-field", help="Rewrite Owner::getter() calls to Owner::field.")
    p_g2f.add_argument("owner")
    p_g2f.add_argument("getter")
    p_g2f.add_argument("field")
    p_g2f.add_argument("--apply", action="store_true")

    p_ue = sub.add_parser("unscope-enum", help="Convert enum class Name { Val } to enum Name { Name_Val }.")
    p_ue.add_argument("name")
    p_ue.add_argument("--apply", action="store_true")

    opts = parser.parse_args()
    tu_paths = list(ACTIVE_NVRHI_TUS)
    if opts.tu:
        tu_paths.extend(opts.tu)

    args = build_args()
    parsed = parse_all_tus(tu_paths, args)

    if opts.command == "check":
        return cmd_check(parsed, opts)
    if opts.command == "find":
        return cmd_find(parsed, opts)
    if opts.command == "rename-member":
        return cmd_rename_member(parsed, opts)
    if opts.command == "getter-to-field":
        return cmd_getter_to_field(parsed, opts)
    if opts.command == "unscope-enum":
        return cmd_unscope_enum(parsed, opts)
    return 1


if __name__ == "__main__":
    sys.exit(main())
