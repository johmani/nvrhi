#!/usr/bin/env bash
# Linux sandbox setup and compile check for coding agents. Run from anywhere:
#   bash Scripts/sandbox-check.sh
# Installs what is missing, regenerates Libs/*.h and syntax checks the D3D11 build with MinGW.
# Agents: edit this to validate more (see HandOff.md, section 1). Don't weaken it to get a pass.
# It does NOT link, run, compile shaders or replace the MSVC build on Windows.
set -euo pipefail

PREMAKE_VERSION=5.0.0-beta4   # same as ThirdParty/premake/premake5.exe
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TOOLS="${TOOLS_DIR:-/tmp/nvrhi-tools}"
CXX=x86_64-w64-mingw32-g++

# Errors caused by MinGW's older D3D11 headers. Every other error fails the check.
KNOWN="D3D11_FILTER_REDUCTION_TYPE_(STANDARD|COMPARISON|MINIMUM|MAXIMUM)|D3D_SET_OBJECT_NAME_N_A"

mkdir -p "$TOOLS"
if ! command -v $CXX >/dev/null; then
    echo "== installing mingw-w64"
    SUDO=""; [ "$(id -u)" = 0 ] || SUDO=sudo
    $SUDO apt-get install -y -q mingw-w64 >"$TOOLS/apt.log" 2>&1 ||
        { $SUDO apt-get update -q >>"$TOOLS/apt.log" 2>&1; $SUDO apt-get install -y -q mingw-w64 >>"$TOOLS/apt.log" 2>&1; } ||
        { tail -20 "$TOOLS/apt.log"; exit 1; }
fi
PREMAKE="$TOOLS/premake5"
if [ ! -x "$PREMAKE" ]; then
    echo "== downloading premake $PREMAKE_VERSION"
    curl -fsSL -o "$TOOLS/premake.tar.gz" "https://github.com/premake/premake-core/releases/download/v$PREMAKE_VERSION/premake-$PREMAKE_VERSION-linux.tar.gz"
    tar xzf "$TOOLS/premake.tar.gz" -C "$TOOLS"
    chmod +x "$PREMAKE"
fi

echo "== amalgamate"
cd "$ROOT"
"$PREMAKE" amalgamate >"$TOOLS/amalgamate.log" 2>&1 || { cat "$TOOLS/amalgamate.log"; exit 1; }

# Empty stand-ins for the fxc output, kept outside the repo
STUB="$TOOLS/stub"
rm -rf "$STUB"; mkdir -p "$STUB"
SOURCES=(Examples/*/main.cpp Libs/Tiny2D/Tiny2D.h)
: >"$STUB/shaders.h"
# Embeded/<kind>/<name>.bin.h declares g_<name>_<kind>. Some names are only built by macros
{ grep -rhoE 'Embeded/(dxbc|dxil|spirv)/[A-Za-z0-9_]+\.bin\.h' "${SOURCES[@]}" || true; } | sort -u |
    while IFS=/ read -r dir kind file; do
        mkdir -p "$STUB/$dir/$kind"; : >"$STUB/$dir/$kind/$file"
        echo "static const unsigned char g_${file%.bin.h}_$kind[1] = {0};" >>"$STUB/shaders.h"
    done

FAILED=0
check() # name, compiler arguments
{
    local name="$1"; shift
    local log="$TOOLS/check.log" status=0
    $CXX -std=c++20 -fsyntax-only -fpermissive -w -I"$STUB" -ILibs -Iinclude -IThirdParty \
        -include "$STUB/shaders.h" "$@" >"$log" 2>&1 || status=$?
    local new known
    new=$(grep -E "(error|Error):" "$log" | grep -vE "$KNOWN" || true)
    known=$(grep -cE "error:.*($KNOWN)" "$log" || true)
    if [ -n "$new" ] || { [ $status != 0 ] && [ "$known" = 0 ]; }; then
        echo "FAIL  $name"; { [ -n "$new" ] && echo "$new" || cat "$log"; } | head -20
        FAILED=1
    else
        echo "ok    $name ($known known)"
    fi
}

echo "== syntax check"
for flags in "" "-DENABLE_MESSAGE" "-DNO_CRT" "-DNDEBUG -DBUILD_DIST" "-DENABLE_GPU_PROFILER"; do
    echo "-- ${flags:-default}"
    for main in Examples/*/main.cpp; do
        # shellcheck disable=SC2086
        check "$main" $flags "$main"
    done
done

# The Engine project compiles the real sources, so each one has to stand alone
echo "-- Engine project"
for source in src/core/{core,platform-windows}.cpp src/rhi/common/{format-info,misc,utils,dxgi-format}.cpp src/rhi/d3d11/*.cpp src/engine/{engine,platform-windows}.cpp; do
    check "$source" -DENABLE_MESSAGE -DNVRHI_HAS_D3D11=1 -DNVRHI_IMPLEMENTATION -DNOMINMAX -DNO_CRT "$source"
done

echo "-- linux"
if g++ -std=c++20 -fsyntax-only -fpermissive -w -ILibs -Iinclude -IThirdParty src/engine/platform-linux.cpp >"$TOOLS/check.log" 2>&1; then
    echo "ok    src/engine/platform-linux.cpp"
else
    echo "FAIL  src/engine/platform-linux.cpp"; head -20 "$TOOLS/check.log"; FAILED=1
fi

[ $FAILED = 0 ] && echo "ALL CHECKS PASSED (syntax only)" || echo "CHECKS FAILED"
exit $FAILED
