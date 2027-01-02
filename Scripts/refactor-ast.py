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
    python Scripts/refactor-ast.py unscope-enum Format --apply
    python Scripts/refactor-ast.py pascal-funcs nvrhi --header include/rhi/nvrhi.h --exclude hashValue --map sendMessage=ReportMessage --apply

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
    "src/core/core.cpp",
    "src/core/platform-windows.cpp",
    "src/rhi/common/dxgi-format.cpp",
    "src/rhi/common/format-info.cpp",
    "src/rhi/common/misc.cpp",
    "src/rhi/common/utils.cpp",
    "src/rhi/d3d11/d3d11-buffer.cpp",
    "src/rhi/d3d11/d3d11-commandlist.cpp",
    "src/rhi/d3d11/d3d11-compute.cpp",
    "src/rhi/d3d11/d3d11-constants.cpp",
    "src/rhi/d3d11/d3d11-device.cpp",
    "src/rhi/d3d11/d3d11-graphics.cpp",
    "src/rhi/d3d11/d3d11-queries.cpp",
    "src/rhi/d3d11/d3d11-resource-bindings.cpp",
    "src/rhi/d3d11/d3d11-shader.cpp",
    "src/rhi/d3d11/d3d11-texture.cpp",
]

IGNORED_SUBPATHS = (
    os.path.normcase(os.path.join("Libs", "core.h")),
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
        f"-I{os.path.join(ROOT, 'src', 'rhi', 'common')}",
        f"-I{os.path.join(ROOT, 'src', 'rhi', 'd3d11')}",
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


def _strip_m_prefix(name):
    rest = name[2:]
    if not rest:
        return name
    return rest[0].lower() + rest[1:]


def cmd_strip_m_prefix(parsed, opts):
    target_hdrs = None
    if opts.header:
        target_hdrs = {os.path.normcase(os.path.abspath(os.path.join(ROOT, h))) for h in opts.header}

    # Phase 1: discover all (owner, field_name) pairs starting with m_
    fields = {}
    for _, tu in parsed:
        for c in iter_repo_cursors(tu.cursor):
            if c.kind != ci.CursorKind.FIELD_DECL:
                continue
            name = c.spelling
            if not name.startswith("m_") or len(name) <= 2:
                continue
            if target_hdrs is not None:
                loc_file = os.path.normcase(os.path.abspath(c.location.file.name)) if c.location.file else ""
                if loc_file not in target_hdrs:
                    continue
            parent = c.semantic_parent.spelling if c.semantic_parent else None
            if not parent:
                continue
            fields[(parent, name)] = _strip_m_prefix(name)

    print(f"\n=== m_ fields to rename ({len(fields)}) ===")
    for (owner, old), new in sorted(fields.items()):
        print(f"  {owner}::{old} -> {new}")

    # Phase 2: collect edits for FIELD_DECL, MEMBER_REF_EXPR, and MEMBER_REF
    edits = {}
    seen_locs = set()
    file_cache = {}

    def get_bytes(path):
        if path not in file_cache:
            with open(path, "rb") as f:
                file_cache[path] = f.read()
        return file_cache[path]

    for _, tu in parsed:
        for c in iter_repo_cursors(tu.cursor):
            name = c.spelling
            if not name.startswith("m_"):
                continue
            owner = None
            if c.kind == ci.CursorKind.FIELD_DECL:
                owner = c.semantic_parent.spelling if c.semantic_parent else None
            elif c.kind in (ci.CursorKind.MEMBER_REF_EXPR, ci.CursorKind.MEMBER_REF):
                owner = get_owner_name(c)
            else:
                continue
            new_name = fields.get((owner, name))
            if not new_name:
                continue

            loc = c.location
            abs_path = os.path.abspath(loc.file.name)
            key = (abs_path, loc.offset)
            if key in seen_locs:
                continue
            seen_locs.add(key)

            data = get_bytes(abs_path)
            span = None
            for tok in reversed(list(c.get_tokens())):
                if tok.spelling == name:
                    span = (tok.extent.start.offset, tok.extent.end.offset)
                    break
            if span is None:
                span = find_member_token_span(data, loc.offset, name)
            if span is not None:
                edits.setdefault(abs_path, set()).add((span[0], span[1], new_name))

    apply_edits(edits, dry_run=not opts.apply)
    return 0


def cmd_method_to_free(parsed, opts):
    """Rewrite Owner::method(args...) call sites to FreeName(obj, args...)."""
    mapping = {}
    if opts.method and opts.free_name:
        mapping[opts.method] = opts.free_name
    for entry in (opts.map or []):
        if "=" not in entry:
            print(f"ERROR: --map expects method=FreeName, got: {entry}", file=sys.stderr)
            return 1
        m, fn = entry.split("=", 1)
        mapping[m] = fn
    if not mapping:
        print("ERROR: provide method free_name or at least one --map method=FreeName", file=sys.stderr)
        return 1

    edits = {}
    seen_locs = set()
    file_cache = {}

    def get_bytes(path):
        if path not in file_cache:
            with open(path, "rb") as f:
                file_cache[path] = f.read()
        return file_cache[path]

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
            free_name = mapping.get(callee.spelling)
            if not free_name:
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

            data = get_bytes(abs_path)
            callee_children = list(callee.get_children())
            if not callee_children:
                # Implicit `this->method(...)` inside the struct itself — skip
                continue
            base = callee_children[0]
            base_start = base.extent.start.offset
            base_end = base.extent.end.offset
            if base_start >= base_end:
                continue
            base_text = data[base_start:base_end].decode("utf-8", errors="replace").strip()

            # Distinguish `obj.method(` vs `ptr->method(`
            between = data[base_end:c.extent.end.offset].decode("utf-8", errors="replace")
            is_arrow = between.lstrip().startswith("->")

            if opts.ptr:
                first_arg = base_text if is_arrow else f"&{base_text}"
            else:
                first_arg = f"*{base_text}" if is_arrow else base_text

            # Find '(' of the call and ')' at the end of extent
            lparen_idx = data.find(b"(", callee.extent.end.offset - 1)
            rparen_idx = data.rfind(b")", lparen_idx, c.extent.end.offset) if lparen_idx != -1 else -1
            if lparen_idx == -1 or rparen_idx == -1:
                continue
            args_text = data[lparen_idx + 1:rparen_idx].decode("utf-8", errors="replace").strip()
            if args_text:
                repl = f"{free_name}({first_arg}, {args_text})"
            else:
                repl = f"{free_name}({first_arg})"
            edits.setdefault(abs_path, set()).add((base_start, rparen_idx + 1, repl))

    apply_edits(edits, dry_run=not opts.apply)
    return 0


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


def _to_pascal(name):
    if "_" in name:
        return "".join(part[0].upper() + part[1:] if part else "" for part in name.split("_"))
    return name[0].upper() + name[1:]


def _is_in_namespace(cursor, ns_name):
    p = cursor.semantic_parent
    if ns_name in ("", "::", "global"):
        return p is not None and p.kind == ci.CursorKind.TRANSLATION_UNIT
    while p is not None and p.kind == ci.CursorKind.NAMESPACE:
        if p.spelling == ns_name:
            return True
        p = p.semantic_parent
    return False


def cmd_pascal_funcs(parsed, opts):
    target_hdr = os.path.normcase(os.path.abspath(os.path.join(ROOT, opts.header))) if opts.header else None
    excludes = set(opts.exclude or [])
    overrides = {}
    for entry in (opts.map or []):
        if "=" not in entry:
            print(f"ERROR: --map expects old=new, got: {entry}", file=sys.stderr)
            return 1
        old, new = entry.split("=", 1)
        overrides[old] = new

    # Phase 1: discover lowercase free functions in the target namespace (including nested namespaces)
    rename_map = {}
    for _, tu in parsed:
        for c in iter_repo_cursors(tu.cursor):
            if c.kind != ci.CursorKind.FUNCTION_DECL:
                continue
            if target_hdr is not None:
                loc_file = os.path.normcase(os.path.abspath(c.location.file.name)) if c.location.file else ""
                if loc_file != target_hdr:
                    continue
            name = c.spelling
            if not name or not name[0].islower() or name.startswith("operator") or name in excludes:
                continue
            if not _is_in_namespace(c, opts.namespace):
                continue
            rename_map[name] = overrides.get(name, _to_pascal(name))

    print(f"\n=== {opts.namespace}:: functions to rename ({len(rename_map)}) ===")
    for old in sorted(rename_map):
        if old in overrides:
            print(f"  {old} -> {rename_map[old]}  (override)")

    # Phase 2: collect edits for declarations, definitions, and references
    edits = {}
    seen_locs = set()
    file_cache = {}

    def get_bytes(path):
        if path not in file_cache:
            with open(path, "rb") as f:
                file_cache[path] = f.read()
        return file_cache[path]

    def find_span(cursor, name):
        for tok in reversed(list(cursor.get_tokens())):
            if tok.spelling == name:
                return (tok.extent.start.offset, tok.extent.end.offset)
        abs_path = os.path.abspath(cursor.location.file.name)
        data = get_bytes(abs_path)
        target = name.encode("utf-8")
        idx = data.find(target, cursor.location.offset)
        if idx != -1 and idx - cursor.location.offset < 200:
            return (idx, idx + len(target))
        return None

    for _, tu in parsed:
        for c in iter_repo_cursors(tu.cursor):
            name = c.spelling
            if name not in rename_map:
                continue
            if c.kind == ci.CursorKind.FUNCTION_DECL:
                if not _is_in_namespace(c, opts.namespace):
                    continue
            elif c.kind == ci.CursorKind.DECL_REF_EXPR:
                ref = c.referenced
                if not ref or ref.kind != ci.CursorKind.FUNCTION_DECL or not _is_in_namespace(ref, opts.namespace):
                    continue
            elif c.kind == ci.CursorKind.OVERLOADED_DECL_REF:
                if not c.referenced or not _is_in_namespace(c.referenced, opts.namespace):
                    continue
            else:
                continue

            loc = c.location
            if not loc.file or not in_repo(loc.file.name):
                continue
            abs_path = os.path.abspath(loc.file.name)
            key = (abs_path, loc.offset, name)
            if key in seen_locs:
                continue
            seen_locs.add(key)

            span = find_span(c, name)
            if span is not None:
                edits.setdefault(abs_path, set()).add((span[0], span[1], rename_map[name]))

    apply_edits(edits, dry_run=not opts.apply)
    return 0


def cmd_pascal_methods(parsed, opts):
    target_hdrs = {
        os.path.normcase(os.path.abspath(os.path.join(ROOT, h)))
        for h in (opts.header or [])
    }
    excludes = set(opts.exclude or [])
    overrides = {}
    for entry in (opts.map or []):
        if "=" not in entry:
            print(f"ERROR: --map expects old=new, got: {entry}", file=sys.stderr)
            return 1
        old, new = entry.split("=", 1)
        overrides[old] = new

    # Phase 1: discover lowercase CXX_METHODs declared in target_hdrs
    # Keyed by (owner_name, method_name) -> new_name
    rename_map = {}
    for _, tu in parsed:
        for c in iter_repo_cursors(tu.cursor):
            if c.kind != ci.CursorKind.CXX_METHOD:
                continue
            if target_hdrs:
                loc_file = os.path.normcase(os.path.abspath(c.location.file.name)) if c.location.file else ""
                if loc_file not in target_hdrs:
                    continue
            name = c.spelling
            if not name or not name[0].islower() or name.startswith("operator") or name in excludes:
                continue
            owner = c.semantic_parent.spelling if c.semantic_parent else None
            if not owner:
                continue
            rename_map[(owner, name)] = overrides.get(name, _to_pascal(name))

    print(f"\n=== Methods to rename ({len(rename_map)}) ===")
    for (owner, old) in sorted(rename_map):
        print(f"  {owner}::{old} -> {rename_map[(owner, old)]}")

    # Phase 2: collect edits for declarations, definitions, and member references
    edits = {}
    seen_locs = set()
    file_cache = {}

    def get_bytes(path):
        if path not in file_cache:
            with open(path, "rb") as f:
                file_cache[path] = f.read()
        return file_cache[path]

    def find_span(cursor, name):
        for tok in reversed(list(cursor.get_tokens())):
            if tok.spelling == name:
                return (tok.extent.start.offset, tok.extent.end.offset)
        abs_path = os.path.abspath(cursor.location.file.name)
        data = get_bytes(abs_path)
        target = name.encode("utf-8")
        idx = data.find(target, cursor.location.offset)
        if idx != -1 and idx - cursor.location.offset < 200:
            return (idx, idx + len(target))
        return None

    for _, tu in parsed:
        for c in iter_repo_cursors(tu.cursor):
            name = c.spelling
            if not name or not name[0].islower():
                continue
            if c.kind == ci.CursorKind.CXX_METHOD:
                owner = c.semantic_parent.spelling if c.semantic_parent else None
            elif c.kind in (ci.CursorKind.MEMBER_REF_EXPR, ci.CursorKind.DECL_REF_EXPR):
                ref = c.referenced
                if not ref or ref.kind != ci.CursorKind.CXX_METHOD:
                    continue
                owner = get_owner_name(c)
            else:
                continue

            if (owner, name) not in rename_map:
                continue

            loc = c.location
            if not loc.file or not in_repo(loc.file.name):
                continue
            abs_path = os.path.abspath(loc.file.name)
            key = (abs_path, loc.offset, name)
            if key in seen_locs:
                continue
            seen_locs.add(key)

            span = find_span(c, name)
            if span is not None:
                edits.setdefault(abs_path, set()).add((span[0], span[1], rename_map[(owner, name)]))

    apply_edits(edits, dry_run=not opts.apply)
    return 0


def cmd_rename_namespaces(opts):
    import re
    ns_map = {}
    for entry in opts.map:
        if "=" not in entry:
            print(f"ERROR: --map expects old=new, got: {entry}", file=sys.stderr)
            return 1
        old, new = entry.split("=", 1)
        ns_map[old] = new

    global_prefix = {}
    for entry in (opts.global_prefix or []):
        if "=" not in entry:
            print(f"ERROR: --global-prefix expects old=relpath, got: {entry}", file=sys.stderr)
            return 1
        old, rel = entry.split("=", 1)
        global_prefix.setdefault(old, set()).add(rel.replace("\\", "/"))

    skip_files = {s.replace("\\", "/") for s in (opts.skip or [])}
    skip_files.update(("Libs/nvrhi.h", "Libs/engine.h"))

    names_alt = "|".join(sorted(ns_map.keys(), key=len, reverse=True))
    token_re = re.compile(
        r"//[^\n]*"
        r"|/\*[\s\S]*?\*/"
        r'|"(?:\\.|[^"\\])*"'
        r"|(?P<decl>\bnamespace\s+)(?P<dname>(?:" + names_alt + r")(?:\s*::\s*(?:" + names_alt + r"|\w+))*)"
        r"|(?P<ref>\b)(?P<rname>" + names_alt + r")(?P<colon>\s*::)"
    )

    def repl_chain(chain):
        parts = re.split(r"(\s*::\s*)", chain)
        return "".join(ns_map.get(p, p) for p in parts)

    total = 0
    for root in ("include", "src/core", "src/rhi/common", "src/rhi/d3d11", "src/engine", "Libs", "Examples"):
        root_abs = os.path.join(ROOT, root)
        if not os.path.isdir(root_abs):
            continue
        for dirpath, dirnames, filenames in os.walk(root_abs):
            dirnames[:] = [d for d in sorted(dirnames) if d != "Embeded"]
            for fn in sorted(filenames):
                if not (fn.endswith(".h") or fn.endswith(".cpp")):
                    continue
                abs_path = os.path.join(dirpath, fn)
                rel = relpath(abs_path)
                if rel in skip_files:
                    continue
                with open(abs_path, "rb") as f:
                    txt = f.read().decode("utf-8")
                count = 0

                def repl(m):
                    nonlocal count
                    if m.group("decl") is not None:
                        new_chain = repl_chain(m.group("dname"))
                        if new_chain != m.group("dname"):
                            count += 1
                            return m.group("decl") + new_chain
                        return m.group(0)
                    if m.group("rname") is not None:
                        old = m.group("rname")
                        new = ns_map[old]
                        start = m.start()
                        already_global = start >= 2 and txt[start - 2:start] == "::"
                        if new.startswith("::") and already_global:
                            return m.group(0)
                        if rel in global_prefix.get(old, set()) and not already_global:
                            new = "::" + new
                        count += 1
                        return new + m.group("colon")
                    return m.group(0)

                new_txt = token_re.sub(repl, txt)
                if count > 0 and new_txt != txt:
                    total += count
                    print(f"{rel}: {count} edit(s)")
                    if opts.apply:
                        with open(abs_path, "wb") as f:
                            f.write(new_txt.encode("utf-8"))

    mode = "APPLIED" if opts.apply else "DRY RUN"
    print(f"\n[{mode}] Total namespace edits: {total}")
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

    p_pf = sub.add_parser("pascal-funcs", help="Rename camelCase/snake_case free functions in a namespace to PascalCase.")
    p_pf.add_argument("namespace", help="Namespace to rename functions in (use 'global' for TU scope).")
    p_pf.add_argument("--header", help="Restrict discovery to declarations in this header (relative to repo root).")
    p_pf.add_argument("--exclude", action="append", help="Function name to leave unchanged (repeatable).")
    p_pf.add_argument("--map", action="append", help="Custom override old=new (repeatable).")
    p_pf.add_argument("--apply", action="store_true")

    p_pm = sub.add_parser("pascal-methods", help="Rename camelCase/snake_case struct methods to PascalCase.")
    p_pm.add_argument("--header", action="append", help="Restrict discovery to declarations in these header(s).")
    p_pm.add_argument("--exclude", action="append", help="Method name to leave unchanged (repeatable).")
    p_pm.add_argument("--map", action="append", help="Custom override old=new (repeatable).")
    p_pm.add_argument("--apply", action="store_true")

    p_mtf = sub.add_parser("method-to-free", help="Rewrite Owner::method(args) call sites to FreeName(obj, args).")
    p_mtf.add_argument("owner")
    p_mtf.add_argument("method", nargs="?")
    p_mtf.add_argument("free_name", nargs="?")
    p_mtf.add_argument("--map", action="append", help="Batch mapping method=FreeName (repeatable).")
    p_mtf.add_argument("--ptr", action="store_true", help="Pass pointer instead of value.")
    p_mtf.add_argument("--apply", action="store_true")

    p_sm = sub.add_parser("strip-m-prefix", help="Rename m_* fields to camelBack without m_ prefix.")
    p_sm.add_argument("--header", action="append", help="Restrict discovery to declarations in these header(s).")
    p_sm.add_argument("--apply", action="store_true")

    p_rns = sub.add_parser("rename-namespaces", help="Token-safe rename of namespace declarations and qualifiers.")
    p_rns.add_argument("--map", action="append", required=True, help="Mapping old=new (repeatable).")
    p_rns.add_argument("--global-prefix", action="append", help="old=file where old:: becomes ::new:: (repeatable).")
    p_rns.add_argument("--skip", action="append", help="Repo-relative path to skip (repeatable).")
    p_rns.add_argument("--apply", action="store_true")

    opts = parser.parse_args()
    if opts.command == "rename-namespaces":
        return cmd_rename_namespaces(opts)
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
    if opts.command == "pascal-funcs":
        return cmd_pascal_funcs(parsed, opts)
    if opts.command == "method-to-free":
        return cmd_method_to_free(parsed, opts)
    if opts.command == "strip-m-prefix":
        return cmd_strip_m_prefix(parsed, opts)
    if opts.command == "pascal-methods":
        return cmd_pascal_methods(parsed, opts)
    return 1


if __name__ == "__main__":
    sys.exit(main())
