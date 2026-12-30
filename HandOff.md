# Engine port & arena migration: handoff

Single source of truth for `https://github.com/johmani/nvrhi`, branch `r3` (step 61 patch is based on commit `9d7e0a0`).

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
- Plain `enum Name { Name_Value }`, never `enum class`. No namespace whose only job is wrapping an enum.
- Only `struct`: no `class`, no access specifiers.
- `template <...>` on its own line above what it applies to.
- Aliases `PascalCase`; primitive aliases lowercase (`uint32`, `uint8`, etc.).
- Don't nest a function call inside another call's arguments; use a local first. No trivial forwarding wrappers.
- Logging is `printf`-style (`LOG_*`), messages via `MESSAGE_ERROR` / `MESSAGE_WARN` / `MESSAGE_INFO` (`ENABLE_MESSAGE`).
- Inactive platform/backend code (`d3d12/`, `vulkan/`, Linux) is kept, not deleted. Disabled is not deleted.

### Key user decisions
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

### Every step on Windows (by the user)
1. `ThirdParty\premake\premake5.exe amalgamate`, then `ThirdParty\premake\premake5.exe vs2022`.
2. MSVC `Debug` and `Dist` with `NoCRT = true` and `false` (toggle `NoCRT` in root `premake5.lua`).
3. `FeatureTest` passes (exit code is failure count; `-quiet` skips message box).
4. `Triangle`, `SpinningCube`, `Tiny2D`, and `DeferredRenderer` draw, resize, and exit with no device leak message.

## 5. Current plan: arena migration (steps 55–63)

> **Currently working on:** Step 61 delivered, waiting for a Windows build/run.
> **Next step:** Step 62 (NVRHI arrays), after the user confirms step 61.

Steps 1–54 (engine port, D3D11 `inline` fix, `Tiny2D` + `Camera.h`, `offsetof` & `Math` operators in `core.h`) are **done**.

| Step | Content | Status |
|---|---|---|
| 55 | Arena, scratch, `Slice` | done (user confirmed builds & runs) |
| 56 | `Stack`, `Queue` | done (user confirmed builds & runs) |
| 57 | `HashMap` to `Map` | done |
| 58 | Engine string APIs to arenas | done (user confirmed) |
| 59 | Engine-owned strings and lifetimes | done (user confirmed) |
| 60 | NVRHI strings; resources copy their desc | done (user confirmed builds & runs) |
| 61 | Engine arrays | delivered, waiting for Windows build |
| 62 | NVRHI arrays and desc slices | not started |
| 63 | Remove `String`, `formatString`, `pathJoin`, `HeapArray` | not started |

### Step 61: engine arrays (delivered)
Layers, windows and CPU profiler records are `ArenaArray`s, device managers and back buffer framebuffers are `StaticArray`s, adapters and shader macros are `Slice`s, and the GPU profiler is off behind `ENABLE_GPU_PROFILER`. Done when all examples draw, resize and exit cleanly.

### Step 62: NVRHI arrays and desc slices
- `BindingLayoutDesc::bindings`, `BindingSetDesc::bindings`, `rt::PipelineDesc::shaders` / `hitGroups`, `bottomLevelGeometries`, `counts` → `Slice<T>`. Remove `addBottomLevelGeometry`.
- `matMulFormats` query takes `Arena*`.
- Resources copy these arrays into their single heap block; keep explicit ref add/release for binding sets.
- Add `==` and hashing for `Slice` where descs are compared/hashed.
- `bytecode`, `attributes`, `resources` move into the resource block; NVAPI semantic arrays use scratch.
- `utils.cpp` `convertSetToLayout` builds in scratch; `utils.h` `m_Allocated` uses `memAlloc`.
- Update every example including `Tiny2D` and `DeferredRenderer`. Callers pass named arrays (a temporary braced list won't compile, preventing dangling pointers):

```cpp
nvrhi::BindingSetItem items[] = { nvrhi::BindingSetItem::ConstantBuffer(0, buffer) };
nvrhi::BindingSetDesc desc = { .bindings = items };
```

### Step 63: cleanup
- Delete `String`, `formatString`, `pathJoin`, and `Array` once nothing that builds uses them (the GPU profiler records still use `Array` when `ENABLE_GPU_PROFILER` is defined). Keep `StaticArray`, `Pair`, and `StringView`.
- Record that `src/d3d12`, `src/vulkan`, and `state-tracking.*` still use `String`, `Array`, and `HashMap` and must be converted when ported.

## 6. Recent steps & testing status (last 3 only)

- **Step 61 (delivered, waiting for Windows build):** engine arrays, as summarized in Section 5. Also: `CreateStaticShader` / `CreateShaderLibrary` take `Slice<ShaderMacro>` (pass `{}` instead of `nullptr`) and always look the permutation up; `EnumerateAdapters` is one shared DXGI helper that releases each adapter; `BUILTIN_PROFILE_GPU_END` called a function that doesn't exist, fixed; at most 8 device managers.
  - *Checks:* `sandbox-check.sh` passes, now with an `ENABLE_GPU_PROFILER` variant. Profiler macros compiled with the switch on and off. `ArenaArray` tested on Linux with ASan/UBSan (temporary harness); `FeatureTest` gained `TestArenaArray`. Not linked, built with MSVC, or run. D3D12 and Vulkan changes not compiled. `EnumerateAdapters` has no caller, so it is compiled only.
  - *Check on Windows:* `Debug` and `Dist` (`NoCRT` true/false), `FeatureTest`, all examples draw, resize and exit with no leaks.
- **Step 60 (`9d7e0a0` — done):** NVRHI desc strings are `StringView`s copied into the resource.
- **Step 59 (`b6f39ec` — done):** engine-owned strings and lifetimes moved to arenas.

## 7. Remaining backlog (outside arena plan)

- `FileWatcher` not implemented on Linux.
- GPU profiler: disabled. When it returns, move its records to their own arena (`TimerQueryHandle` has a destructor, so hold raw queries and release them before the device).
- Vulkan backend: move to new NVRHI API and off GLFW once `r2`/`r3` supports Vulkan. D3D12/Vulkan also need `inline` definitions checked (like D3D11 had in step 54) and `HashMap` → `Map` when ported.
- `Tiny2D`: sprites (recommended: 16-slot texture array + `switch` in `main_ps`) and text (`msdf-atlas-gen` or another glyph source) still unported behind `ENABLE_TINY2D_SPRITE` / `ENABLE_TINY2D_TEXT`.
- NVRHI D3D11 `writeBuffer` uses `D3D11_MAP_WRITE` for partial writes to `CpuAccessMode::Write` buffers (invalid for dynamic buffers; found in step 54, not fixed).
- `DeviceInstanceDesc::vulkanLibraryName` is still a `String` (Vulkan port or step 63).
- Optional / undecided: `Mutex` using `SRWLOCK` on Windows; high-resolution waitable timer for frame limiter.

## 8. Open limits & risks

- No blocking risks.
- A layer that pops during a layer loop shifts the array, so one layer can be skipped for that frame.
- `ShaderDesc::pCustomSemantics` and `pCoordinateSwizzling` are still caller pointers in the stored desc, so `getDesc()` must not read them after the create call (and custom semantic names are now views).
- 64-bit only; `size_t` and `ptrdiff_t` keep their names.
- `NO_CRT` trig functions return NaN beyond ±1,048,576 rad. Other libm functions added as needed (so far: `atan2f`, `fabsf`, `expf`).
- `_mm_pause` is not in the `#pragma intrinsic` list (check MSVC if `Mutex::lock` is compiled in).
- `d3d12/`, `vulkan/`, and `validation/` are untouched and do not build; `state-tracking.*` and `versioning.h` are unused by the DX11 build.
- `state-tracking.cpp` passes `utils::DebugNameToString` (now a `StringView`) to `%s`. Change to `%.*s` when porting D3D12 or Vulkan.
- Remaining `private:` labels in `core.h` (`StaticArray`, `String`).
