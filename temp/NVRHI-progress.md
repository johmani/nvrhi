# NVRHI restyle: progress so far

**Base:** NVIDIA-RTX/NVRHI commit `bf0bbd9b666a7297492beb1999a4ddc0dfded143`, the last commit that still has the DX11 backend (upstream removed it in `9b1d021`).
**Deliverable:** `nvrhi-t5.patch`, the full change on that commit, plus `premake5.lua` and `generate.bat` outside the repo.

## Goal
A DX11-first RHI based on nvrhi: no std, API kept compatible with DX12/Vulkan for later, smallest possible Release exe, shipped as a single header.

## What the patch does
- **std removed** from the common layer and the D3D11 backend. `core.h` has its own containers (`Array`, `StaticArray`, `HashMap`, `Pair`), `String` and `formatString`, atomics and `Mutex`, all with no namespace.
- **Own types and assert:** `int32`/`uint32`/`uint64`... instead of `<stdint.h>`, and `CORE_ASSERT`. `core.h` includes only `<stdarg.h>`, `<initializer_list>` and `<string.h>` (CRT mode).
- **`core.cpp`:** global `new`/`delete`, and in no-CRT mode `memcpy`/`memset`/`strlen`... and `floorf`/`ceilf`/`sqrtf`/`sinf`/`cosf`/`tanf`.
- **`platform-windows.cpp`:** heap allocator, `WinMainCRTStartup` entry point, compiler hooks (`_fltused`, `_purecall`).
- **Config macros:** `CORE_NO_CRT`, `CORE_NO_GLOBAL_NEW`, `CORE_NO_ENTRY`.
- **Removed:** Aftermath, `containers.h`, CMake, `tests/` and the GitHub workflows.
- **Other fixes:** nvrhi no longer calls libm (`floorToInt`/`ceilToInt`). `checked_cast` only uses `dynamic_cast` when RTTI is on.
- **D3D11 backend files** stay split by object type. `core.h`, `core.cpp` and `platform-windows.cpp` are grouped with banner comments.
- convert the api to free functions
- **No CRT in Debug and Release :** removed the `NDEBUG` requirement. Asserts now print to the Visual Studio Output window and break.
- **`premake5.lua`:** `NoCRT = true/false` switches the CRT off or on. Upgraded to C++20.
- **Builder pattern removed :** fields are assigned directly or with `= {}`. 18 methods that do extra work remain, all `void`, so nothing chains.
- **Examples:** `Triangle`, `SpinningCube`, and `FeatureTest` updated to the new style.
- **Plain structs:** OOP removed from `nvrhi.h`, `d3d11.h`, and `src/d3d11/` (`IResource`, `RefCounter`, `IMessageCallback`, virtuals, access specifiers).
- **Ref counting & bindings:** opaque structs with free `AddRef`/`Release`, `ComPtr` for COM, `MessageCallback` struct, `BindingSetItem` releases by type.

## Build setup (outside the repo)
- **Layout:** `NVRHI/`, `Examples/<name>/main.cpp`, `premake5.lua`, `generate.bat`, generated `nvrhi.h`.
- **`generate.bat`:** `1` runs `amalgamate` and writes the single header (define `NVRHI_IMPLEMENTATION` in exactly one `.cpp`). `2` runs `vs2022` and writes `Build/NVRHIExamples.sln`.
- **Examples:** each folder in `Examples/` with a `main.cpp` becomes a project. Projects only use `nvrhi.h` and never touch the repo. Libraries come from `#pragma comment(lib)` in the example code.
- **Release flags:** size optimization, `NDEBUG`, `CORE_NO_CRT`, `/NODEFAULTLIB:libcmt.lib /NODEFAULTLIB:msvcrt.lib`, `/Gs1048576` plus a fully committed 1 MB stack, `/Zc:threadSafeInit-`, no `/GL`, RTTI and exceptions off.


## Verification
- **Compile and link:** compiles in normal, `NDEBUG` and no-CRT modes with mingw, and the no-CRT link of the Triangle has no unresolved symbols.
- **Tests:** 3.2M-case `formatString` check against `snprintf`, mem/str functions against libc, math against libm (within 1 ULP), containers under ASan/UBSan/TSan, and `new`/`delete`.
- **Not run:** nothing was built with MSVC on my side.

## Known limits
- Trig functions return NaN beyond ±1,048,576 rad. Any other libm function (`atan2f`, `powf`...) needs adding.
- 64-bit only. `size_t` and `ptrdiff_t` keep their names.
- `_mm_pause` is not in the `#pragma intrinsic` list, which could matter on MSVC if `Mutex::lock` is compiled in.
- `d3d12/`, `vulkan/` and `validation/` are untouched and do not build. `state-tracking.*` and `versioning.h` are unused by the DX11 build.


## Next
arena allocator; remove remaining `private:` labels in `core.h` (`StaticArray`, `String`, `HashMap`); later convert `d3d12/`, `vulkan/`, and `validation/`.
