# Engine port & arena migration: handoff

Single source of truth for `https://github.com/johmani/nvrhi`, branch `r3` (step 63 patch is based on commit `1c0da04`).

## 1. Start here & workflow

```sh
git clone -b r3 https://github.com/johmani/nvrhi.git && cd nvrhi
git apply <patch>            # only if the user attached an unfinished patch
bash Scripts/sandbox-check.sh
```

- **Don't set up the sandbox by hand.** The script installs MinGW and premake, generates the headers and shader stand-ins, and checks all examples (under a minute once MinGW is installed). If it is missing, it is in the attached patch. If it breaks, fix it.
- **Agents may edit the script.** Add whatever helps validate the current step (another source file, define, variant or test), and keep reusable checks in it for the next agent. Don't remove checks or widen `KNOWN` to get a pass without telling the user why. Say in the reply what changed in the script.
- **Attached patch = unfinished step.** Apply it before anything else, continue the same step and patch number, and return one cumulative patch against `r3` (`git add -N . && git diff --binary > nvrhi-stepNN.patch`). If it doesn't apply, tell the user instead of rewriting it.

- Read this whole file before changing code. Do **not** read or grep the generated headers `Libs/nvrhi.h` or `Libs/engine.h` (gitignored); work in `include/`, `src/`, `Engine/`, and `Examples/`.
- Take the first step in Section 5 whose status is not `done`. Do **one step only**, and do not start the next step until the user has built and run the current one on Windows.
- While fixing one problem, keep the same patch number. Increment only when the step is done.
- Deliver each step as one patch on top of `r3` containing the code changes **and** this updated file.
- Small reviewable patches, no unrelated changes, and don't go past an unresolved architecture or lifetime problem.
- Never report a check as passed if it was not run.

### How to update this file
1. Update the **Status** table in Section 5.
2. In **Recent steps (Section 6)**, keep only the **last 3 steps**. Delete older step summaries and test logs — they live in git history.
3. Move any newly discovered permanent rule or gotcha into Section 3, and any new open limitation into Section 8.
4. Once a step in Section 5 is `done` and verified on Windows, shorten its spec to a one-line summary (or delete it).

## 2. Goal & big picture

Port the engine and NVRHI to a single-header, DX11-first C-style C++ codebase with **no `std` and no CRT requirement** (`NoCRT = true` must keep building). `include/nvrhi/common/core.h` is a general base library with no NVRHI or engine dependency.

- **NVRHI restyle (done for D3D11):** plain structs (no OOP/virtuals/access specifiers), free-function API, builder pattern removed, `ComPtr` for COM, `MessageCallback` struct, `nvrhi.h` stb-style single header.
- **Engine port (steps 1–54 done):** `Plugin` namespace, simdjson, GLFW (Windows), `DeviceContext`/`ModulesContext`, key-binding/string-map APIs, and zip API removed; `Taskflow` behind `ENABLE_JOPES`; window events behind `ENABLE_WINDOW_EVENTS`; `Libs/engine.h` stb-style single header; `Examples/Triangle`, `SpinningCube`, `FeatureTest`, `Tiny2D`, and `DeferredRenderer`.
- **Single-header library layout (`Libs/`):** all projects add `includedirs { RootDir .. "/Libs" }`. Generated headers live at `Libs/nvrhi.h` and `Libs/engine.h` (gitignored); header-only libs sit in `Libs/` (`Libs/Camera.h`); libs with shaders use a subfolder (`Libs/Tiny2D/` with `Tiny2D.h`, `Shaders/`, `Embeded/`). Generated shader headers (`Embeded/{dxbc,dxil,spirv}`) and default log file (`Log.txt`, renamed from `Core` in `Engine/Core.h`) are also gitignored.
- **Current big task — arena migration (steps 55–63):** replace heap-owning containers with raddebugger-style arenas and arena-backed containers (`ArenaTemp`, `ArenaScope`, `Slice`, `Stack`, `Queue`, `Map`, `ChunkList`, `Array`), one container kind at a time.

## 3. Decisions, style & rules

### Code style
- `std` and CRT are banned in new code (including disabled code). `std::initializer_list` stays.
- Types, functions, methods, namespaces: `PascalCase` (acronyms stay uppercase).
- Locals, parameters, struct members: `camelBack`, no prefix.
- Globals `g_`, statics `s_`, constants `c_`, each followed by `PascalCase`. Macros `UPPER_CASE`.
- Plain `enum` (never `enum class`), Allman braces with one enumerator per line (e.g. `enum Name\n{\n    Name_Value,\n};`). No namespace whose only job is wrapping an enum.
- Only `struct`: no `class`, no access specifiers.
- `template <...>` on its own line above what it applies to (with a blank line above function templates).
- Aliases `PascalCase`; primitive aliases lowercase (`uint32`, `uint8`, etc.).
- Don't nest a function call inside another call's arguments; use a local first. No trivial forwarding wrappers.
- Logging is `printf`-style (`LOG_*`), messages via `MESSAGE_ERROR` / `MESSAGE_WARN` / `MESSAGE_INFO` (`ENABLE_MESSAGE`).
- Inactive platform/backend code (`d3d12/`, `vulkan/`, Linux) is kept, not deleted. Disabled is not deleted.

### Key user decisions
- NVRHI namespaces are `RHI` (was `nvrhi`), `Utils`, `D3D11`, `RT`, `Cluster`, and `CoopVec` (engine wrapper namespace is `Core::GPU`, renamed from `Core::RHI` to avoid colliding with global `RHI`). `RHI::sendMessage` is `RHI::ReportMessage` (avoids Win32 `SendMessage` macro collision). HLSL/math names in `core.h`, CRT/libm wrappers, and `begin`/`end` (required for C++ range-`for`) keep their standard lowercase names.
- Stay close to raddebugger's arena (`src/base/base_arena.h`/`.c`, commit `d33d0a4`).
- Arena types carry the `Arena` name (`ArenaTemp`, `ArenaScope`), and keep `name`, `file`, and `line` in every configuration including `Dist`.
- `JOPES` stays spelled `ENABLE_JOPES` (jobs disabled).
- `stb` stays as third-party C code.
- Build configurations: `Debug`, `Release`, `Profile`, `Dist` with `BUILD_*` macros (`NDEBUG` only in `Dist`). `NO_CRT` (not `CORE_NO_CRT`), `ASSERT` (not `CORE_ASSERT`, active except in `Dist`), `ENABLE_*` (not `CORE_ENABLE_*`).
- `DeviceDesc::api` is one value (no fallback loop). App code never calls platform APIs.
- `Window` is a plain struct with free functions (`InitWindow`, `DestroyWindow`, `SetWindowTitle`, etc.); cannot be copied/moved; destructor asserts it was destroyed. Don't open/close windows from an event callback.

### Proposed defaults (unconfirmed — follow default unless user overrides)
| Question | Default | Ask before |
|---|---|---|
| App-settable allocation-failure handler | not added | — |
| Free list of popped blocks (`ARENA_FREE_LIST`) | off, as raddebugger | — |
| `FixedMap` | not added | — |
| General slot free list (remove any item, reuse its slot) | not added until something needs it | — |

- **Arena design follows raddebugger** (confirmed by the user). Don't carry `std` habits over: **no growing array that relocates its elements**, and no `std::vector`-like `Array<T>`.
- An arena per subsystem or lifetime is fine, especially for data that grows or shrinks. Not one per small object.

### Which container (confirmed by the user)
- **What has been pushed doesn't move.**
- Growing contiguous array: `ArenaArray<T>` (`core.h`). It owns a `NoChain` arena and never relocates. Append, insert and remove (the last two shift elements). Plain data only.
- **Don't add `next`/`prev` links to public structs** such as `Window` or `Layer` (rejected by the user); keep their pointers in an `ArenaArray`.
- Internal items that come and go: `next`/`prev` links. If the arena owns them, add a free list (a generation counter if handles outlive removal). An arena can't free a hole.
- Known size: count, then push once. Small fixed bound: `StaticArray`. Unknown size: `ChunkList`, then flatten.
- Shrinking from the end: `ArenaPop` / `ArenaPopTo`. All at once: `ArenaClear` / `ArenaRelease`.

### NVRHI desc arrays
- Desc arrays are `Slice`s with the same lifetime rules as desc strings. Callers pass named arrays.
- `rt` and micromap descs are not copied by D3D11 (not implemented). D3D12 and Vulkan must copy them when ported.

### NVRHI desc strings (confirmed by the user)
- Desc strings are `StringView`s and descs don't own them. Caller memory only has to live during the create call.
- A resource copies the strings into its own heap block, so `getDesc()` views last as long as the resource. A desc copied out of `getDesc()` must not be used after the resource is released without setting its strings again.

### Arena design & rules (strict)
An arena reserves a large address range (default 64 MB), commits in steps (default 64 KB), and bumps a position forward. Popping moves `pos` back. Full blocks chain (`ArenaFlag_NoChain` forbids chaining). Caller-owned buffers never chain and are never freed. Two scratch arenas exist per thread (**per fiber** on Windows). Allocation failure ends the program in every configuration, including `Dist`.

- **Lifetime:** pointers/views are valid until their arena is popped below them or released.
- **Ownership of results:** functions returning variable-size data take `Arena*` as their **first parameter** (replaces the old out-parameter rule).
- **Conflicts:** if a function takes a result arena and needs scratch, call `ScratchBegin(arena)`. With several caller arenas, pass all of them.
- **No destructors/constructors:** `PushArray` rejects types with destructors. Memory is zeroed; default member initializers are not run.
- **Zero means empty:** a zeroed container is empty. Containers still default members to zero (heap objects aren't auto-zeroed).
- **One arena per container.** Don't end an `ArenaTemp` on that arena if the container grew since it began.
- **Contiguity:** two pushes are not guaranteed to be contiguous (a new block may chain between them).
- **Threads:** arenas are not thread safe.
- **Arena names:** stored as raw pointers without copying — pass literals or long-lived memory.
- **GPU resources / objects that die individually:** stay heap-allocated with ref counting; don't put their owned containers in a long-lived arena.
- **Strings:** pushed strings are null-terminated; arbitrary `StringView`s are not (print with `%.*s`).

### Engine arenas (added in steps 56–59)
| Arena | Owner | Released / cleared |
|---|---|---|
| `permanent` | `ApplicationContext` | shutdown |
| `job` | main-thread queue | shutdown |
| `frame` | `ApplicationContext` | start of each frame |
| `module` | each `ModuleData` | unload, after its layers are deleted |
| `cpuProfiler`, `windows`, `layers` | their `ArenaArray` | shutdown (the profiler is never cleared per frame, times accumulate) |

- `WindowDesc::title` is a `StringView` read by `InitWindow` and not kept (`iconFilePath` removed).
- `ApplicationDesc::workingDirectory`, `logFile`, adapter names, `ModuleData::name` are copied into their owning arena.
- `FileWatcher::target` uses a fixed path buffer; callback path is valid only during the callback.
- With `NO_CRT`, avoid globals with destructors (`atexit`) and `thread_local` (use FLS).

## 4. Build & verification pipeline

### Every step in a sandbox (state exactly which ran)
1. Run `bash Scripts/sandbox-check.sh` before editing (baseline) and after. It runs `premake5 amalgamate`, then a MinGW syntax check of every example (which includes NVRHI, D3D11 and the Windows engine) in default, `NO_CRT`, `NDEBUG` + `BUILD_DIST` and `ENABLE_GPU_PROFILER` variants.
   - Passing means no errors except the known MinGW D3D11 header gaps (5 per example).
   - It needs `apt-get` (or MinGW already installed) and access to `github.com` for premake.
   - **Not covered:** linking, running, shader compilation, MSVC, `LinuxPlatform.cpp`, Vulkan, D3D12, NVAPI.
2. Only when `core.h` changes: build & run tests of the new code on Linux with `-std=c++20 -Wall -Wextra -fsanitize=address,undefined` (using a temporary stand-in platform file, not committed).
3. Verify the patch applies cleanly on top of the stated base commit (`git apply --check` on a fresh clone).

### Every step on Windows
1. Build with `Scripts\generate.bat` (runs `amalgamate` for `Libs/nvrhi.h` + `Libs/engine.h`, `premake5 vs2022`, and `MSBuild`, then prints exe sizes):
   ```powershell
   Scripts\generate.bat build --config=Debug
   Scripts\generate.bat build --config=Dist
   ```
   Optional: `--target=FeatureTest` builds a single project (`Build\<Name>.vcxproj`); valid configs are `Debug`, `Release` (default), `Profile`, `Dist`. Toggle `NoCRT` in root `premake5.lua` (`true` = no CRT, `false` = static CRT) and rebuild both `Debug` and `Dist`.
2. Run `FeatureTest` and check its exit code (failure count; `-quiet` skips the message box). Because it is a GUI-subsystem exe, wait on it in PowerShell:
   ```powershell
   (Start-Process .\Build\Windows-x86_64\Debug\Bin\FeatureTest.exe -ArgumentList "-quiet" -Wait -PassThru -NoNewWindow).ExitCode
   (Start-Process .\Build\Windows-x86_64\Dist\Bin\FeatureTest.exe -ArgumentList "-quiet" -Wait -PassThru -NoNewWindow).ExitCode
   ```
3. Run `Triangle`, `SpinningCube`, `Tiny2D`, and `DeferredRenderer` to confirm they draw, resize, and exit with no device leak message.

### AST refactoring helper (`Scripts/refactor-ast.py`)
- Requires `pip install libclang` (bundles `libclang.dll`; auto-detects VS/MSVC and Windows SDK via `vswhere.exe`). Run with `PYTHONDONTWRITEBYTECODE=1` to avoid leaving `Scripts/__pycache__/`.
- **Agents should extend `Scripts/refactor-ast.py` directly** whenever a refactoring task isn't supported yet — keep reusable subcommands in this script rather than writing one-off scripts in scratch folders.
- Dry-run by default: `check`, `find <Owner> <member>`, `rename-member <Owner> <old> <new> [--apply]`, `getter-to-field <Owner> <getter> <field> [--apply]`, `unscope-enum <Name> [--apply]`, `pascal-funcs <namespace> [--header path] [--exclude name] [--map old=new] [--apply]`, `pascal-methods [--header path] [--exclude name] [--map old=new] [--apply]`, `strip-m-prefix [--header path] [--apply]`, `method-to-free <Owner> [method free_name] [--map method=FreeName] [--ptr] [--apply]`, `rename-namespaces --map old=new [--global-prefix old=relpath] [--skip relpath] [--apply]` (pass `--tu <path>` to include extra translation units). Never edits `Libs/nvrhi.h` or `Libs/engine.h`; review `git diff` for macros, uninstantiated templates, and amalgamated `Engine/` files (`Core.cpp`, `WindowsPlatform.cpp`), and re-run `premake5 amalgamate` after edits.

## 5. Current plan: arena migration (steps 55–63)

> **Currently working on:** Arena migration (steps 55–63) and active PascalCase/namespace cleanup complete.
> **Next step:** Pick the next item from Section 7 (e.g., `d3d12/`/`vulkan/` port or `Engine/Base.h` low-priority style cleanups).

Steps 1–54 (engine port, D3D11 `inline` fix, `Tiny2D` + `Camera.h`, `offsetof` & `Math` operators in `core.h`) are **done**.

| Step | Content | Status |
|---|---|---|
| 55 | Arena, scratch, `Slice` | done (user confirmed builds & runs) |
| 56 | `Stack`, `Queue` | done (user confirmed builds & runs) |
| 57 | `HashMap` to `Map` | done |
| 58 | Engine string APIs to arenas | done (user confirmed) |
| 59 | Engine-owned strings and lifetimes | done (user confirmed) |
| 60 | NVRHI strings; resources copy their desc | done (user confirmed builds & runs) |
| 61 | Engine arrays | done (user confirmed builds & runs) |
| 62 | NVRHI arrays and desc slices | done (user confirmed builds & runs) |
| 63 | Remove `String`, `formatString`, `Array` | done (user confirmed builds & runs) |

### Step 63: cleanup (done)
`String`, `formatString` and `Array` are deleted; `StaticArray`, `Pair` and `StringView` stay. Verified on Windows (`FeatureTest` and all examples build and run).

## 6. Recent steps & testing status (last 3 only)

- **RHI & `core.h` PascalCase & namespace rename (done — user confirmed builds & runs):** Renamed active NVRHI namespaces (`nvrhi` → `RHI`, `utils` → `Utils`, `d3d11` → `D3D11`, `rt` → `RT`, `cluster` → `Cluster`, `coopvec` → `CoopVec`, including `nvrhiHLSL.h` for `GpuVirtualAddress`/`IndirectInstanceDesc`) and `Core::RHI` → `Core::GPU` (no `::RHI::` prefixes needed). Renamed all `RHI::` free functions (`sendMessage` → `ReportMessage`), 38 struct methods in `nvrhi.h`/`utils.h`, `hash_to_u32` → `HashToU32` in `misc.h` (`b0a71fd`), plus `hashValue` → `HashValue` everywhere, 21 utility/platform free functions in `core.h`, and 22 container/`Thread`/`Mutex` methods in `core.h` (`StaticArray`, `StringView`, `Thread`, `Mutex`; keeping HLSL/math, CRT/libm wrappers, and `begin`/`end` lowercase). Extended `Scripts/refactor-ast.py` with `pascal-funcs`, `pascal-methods` (including `DECL_REF_EXPR`), and `rename-namespaces`.
  - *Checks:* `Scripts\generate.bat build --config=Debug` and `--config=Dist` exit `0` (all 5 examples build & link); user confirmed all examples run cleanly on Windows. `d3d12/`, `vulkan/`, `validation/`, and `state-tracking.*` still use the old names until ported.
- **Style & enum cleanup (`1cb264d`, `24c7b4c`, `2afc6f3`, `68b19d6` — done):** Normalized `template <typename>`, `using` aliases, east-const, `operator==` spacing, and `nullptr` in active code. Converted all 45 NVRHI `enum class` types to plain `enum Name { Name_Value }` (`unscope-enum` added to `refactor-ast.py`). Renamed `ModuleData::currentLoadOrder` → `s_CurrentLoadOrder`.
- **Container cleanup & AST helper (`ec7a32e` — done):** Refactored `StaticArray` and `StringView` to plain `data`/`size` fields and added `Scripts/refactor-ast.py`. (Arena migration step 63 completed in `3fd2a48`.)

## 7. Remaining backlog (outside arena plan)

- `FileWatcher` not implemented on Linux.
- GPU profiler: disabled behind `ENABLE_GPU_PROFILER`.
- Vulkan backend: move to new NVRHI API and off GLFW once `r2`/`r3` supports Vulkan. D3D12/Vulkan also need `inline` definitions checked (like D3D11 had in step 54) and `String`, `formatString`, `Array` and `HashMap` must be replaced when ported.
- `Tiny2D`: sprites (recommended: 16-slot texture array + `switch` in `main_ps`) and text (`msdf-atlas-gen` or another glyph source) still unported behind `ENABLE_TINY2D_SPRITE` / `ENABLE_TINY2D_TEXT`.
- NVRHI D3D11 `writeBuffer` uses `D3D11_MAP_WRITE` for partial writes to `CpuAccessMode::Write` buffers (invalid for dynamic buffers; found in step 54, not fixed).
- Code that still uses the removed `String`, `formatString`, `Array` or `HashMap` and does not build: `src/d3d12`, `src/vulkan`, `src/common/state-tracking.*`, the Vulkan fields in `Engine/Core.h`, `VulkanDeviceManager.cpp`, and `DX12SwapChain` in `WindowsPlatform.cpp`.
- Optional / undecided: `Mutex` using `SRWLOCK` on Windows; high-resolution waitable timer for frame limiter.

### Struct methods → free functions
Keep C++-forced members (ctors/dtors, operators, `begin`/`end` for range-`for`, and RAII scope guards such as `LockGuard`, `ArenaScope`, `ScopedMarker`, `ScopedBuffer`, `CPUScope`, `GPUScope`, `Window`). Use short, natural English names (matching `Window`: `InitWindow`, `DestroyWindow`, `SetWindowTitle`) and pass non-null structs by reference (`Timer&` / `const Timer&`, `FileWatcher&`, etc.). `m_` member prefix in `utils.h`/`src/d3d11/` was intentionally kept as-is.

| File | Struct | Methods | Status |
|---|---|---|---|
| `include/nvrhi/common/core.h` | `Mutex` | `MutexLock`, `MutexUnlock` | done (`a1a99a8`) |
| `include/nvrhi/common/core.h` | `Thread` | `ThreadStart`, `ThreadJoin` | done (`a1a99a8`) |
| `include/nvrhi/common/core.h` | `PCG32` | `PCG32Next` | done (`a1a99a8`) |
| `include/nvrhi/common/core.h` | `StringView` | `StrEmpty`, `StrFront`, `StrBack`, `StrSubstr`, `StrFind`, `StrRfind`, `StrStartsWith`, `StrEndsWith` | done (uncommitted) |
| `include/nvrhi/common/core.h` | `StaticArray` | `Front`, `Back`, `Empty`, `MaxSize`, `Fill`, `PushBack`, `PopBack`, `Resize`, `EmplaceBack` | pending |
| `include/nvrhi/utils.h` | `BitSetAllocator` | `Allocate`, `Release`, `GetCapacity` | pending |
| `include/nvrhi/nvrhi.h` | `ComponentMapping` | `IsIdentity`, `Pack`, `Unpack` | pending |
| `include/nvrhi/nvrhi.h` | `TextureDesc` | `SetClearValue`, `EnableAutomaticStateTracking` | pending |
| `include/nvrhi/nvrhi.h` | `BufferDesc` | `EnableAutomaticStateTracking` | pending |
| `include/nvrhi/nvrhi.h` | `ShaderSpecialization` | `UInt32`, `Int32`, `Float` | pending |
| `include/nvrhi/nvrhi.h` | `RasterState` | `SetSamplePositions` | pending |
| `include/nvrhi/nvrhi.h` | `ViewportState` | `AddViewportAndScissorRect` | pending |
| `include/nvrhi/nvrhi.h` | `FramebufferAttachment` | `SetArraySlice`, `SetMipLevel` | pending |
| `include/nvrhi/nvrhi.h` | `FramebufferInfo` | `FormatsEqual` | pending |
| `include/nvrhi/nvrhi.h` | `GeometryDesc` | `SetTransform`, `SetTriangles`, `SetAABBs`, `SetSpheres`, `SetLss` | pending |
| `include/nvrhi/nvrhi.h` | `InstanceDesc` | `SetTransform` | pending |
| `include/nvrhi/nvrhi.h` | `AccelStructDesc` | `SetTopLevelMaxInstances` | pending |
| `include/nvrhi/nvrhi.h` | `BindingLayoutItem` | `GetArraySize`, `PushConstants`, etc. | pending |
| `include/nvrhi/nvrhi.h` | `BindingLayoutDesc` | `SetRegisterSpaceAndDescriptorSet` | pending |
| `include/nvrhi/nvrhi.h` | `BindingSetItem` | `None`, `Texture_SRV`, `Texture_UAV`, `ConstantBuffer`, `Sampler`, etc. (15 factories) | pending |
| `include/nvrhi/nvrhi.h` | `ShaderTableDesc` | `EnableCaching` | pending |
| `Engine/Core.h` | `Timestep` | `Seconds`, `Milliseconds` | done |
| `Engine/Core.h` | `Timer` | `Reset`, `ElapsedSeconds`, `ElapsedMilliseconds`, `ElapsedMicroseconds`, `ElapsedNanoseconds` | done |
| `Engine/Core.h` | `Random` / `Random64` | `struct Random` → `namespace Random` (`Random64` keeps only ctors/operator/friend) | done |
| `Engine/Core.h` | `Buffer` | `Copy`, `Allocate`, `Release`, `As` | pending |
| `Engine/Core.h` | `Image` | `SaveAsPNG`, `SaveAsJPG`, `SaveAsBMP`, `IsValid`, `GetWidth`, `GetHeight`, `GetChannels`, etc. | pending |
| `Engine/Core.h` | `SharedLib` | `IsLibLoaded`, `HasSymbol`, `GetVariable`, `GetSymbol`, `GetFunction`, `OpenLib`, `CloseLib`, `GetSymbolAddress`, `GetLibError` | done |
| `Engine/Core.h` | `LayerStack` | Inlined into `Application::*` and `~ApplicationContext()`; `static RemoveLayer` in `Core.cpp` | done |
| `Engine/Core.h` | `FileWatcher` | `StartWatcher`, `StopWatcher`, `WatchLoop` | done |
| `Engine/Core.h` | `ApplicationContext` | `RunApplication` | done |
| `Engine/Core.h` | `SwapChain`, `DeviceManager`, `Layer` | Virtual interfaces (separate de-virtualization step) | pending |

## 8. Open limits & risks

- No blocking risks.
- A layer that pops during a layer loop shifts the array, so one layer can be skipped for that frame.
- `ShaderDesc::pCustomSemantics` and `pCoordinateSwizzling` are still caller pointers in the stored desc, so `getDesc()` must not read them after the create call (and custom semantic names are now views).
- 64-bit only; `size_t` and `ptrdiff_t` keep their names.
- `NO_CRT` trig functions return NaN beyond ±1,048,576 rad. Other libm functions added as needed (so far: `atan2f`, `fabsf`, `expf`).
- `_mm_pause` is not in the `#pragma intrinsic` list (check MSVC if `Mutex::lock` is compiled in).
- `d3d12/`, `vulkan/`, and `validation/` are untouched and do not build; `state-tracking.*` and `versioning.h` are unused by the DX11 build.
- `state-tracking.cpp` passes `utils::DebugNameToString` (now a `StringView`) to `%s`. Change to `%.*s` when porting D3D12 or Vulkan.
