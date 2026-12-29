# Engine port: handoff

State as of 2026-12-29 (step 59). Read this whole file before changing code.

## 1. Start here

Repo: https://github.com/johmani/nvrhi, branch `r3`. Its latest commit is the current state: nothing needs to be attached to a new chat.

```sh
git clone -b r3 https://github.com/johmani/nvrhi.git && cd nvrhi
```

How each step goes:

1. The agent clones `r3` and delivers one patch on top of its latest commit.
2. The user reviews it, applies it, and commits and pushes it to `r3`.
3. The next step, or the next agent, starts from that new latest commit.

If a step named as done in Section 5 is not in `r3`, ask the user before building on it. The patch includes the code changes **and** the updated `temp/ENGINE-PORT-HANDOFF.md` (the new step in Section 5, remaining items in Section 6, testing status in Section 8).

## 2. The task

Port the engine to the new NVRHI style and API.

**Target: no `std` or CRT usage in engine code.** Use the replacements in `include/nvrhi/common/core.h`, and add missing ones there (for example `StringView`). Follow the NVRHI style, don't just swap types.

### API changes
- Remove the `Plugin` namespace. (done)
- Classes that don't need class semantics become structs. (done)
- Remove `ToString` / `FromString` / `Map` for input codes, event types and categories. (done)
- Put application event types behind `ENABLE_WINDOW_EVENTS`, off by default. (done)
- Remove only these input functions: `GetModifiers`, `Triggered`, `RegisterKeyBinding`, `GetKeyBindings`, `MakeShortCut`, `GetShortCut`, `SerializeKeyBindings`, `DeserializeKeyBindings`. (done)
- Remove simdjson. (done in the code)

### Lifetime
- Remove `DeviceContext` (move `managers` into `ApplicationContext`) and `ModulesContext`. Keep destruction order. (done)

### Jobs
- Put Taskflow-dependent code behind `ENABLE_JOPES` and remove Taskflow from the build. Keep `SetMainThreadMaxJobsPerFrame` and `SubmitToMainThread` enabled. (code done)
- `JOPES` is spelled as in the task. It was asked whether `JOBS` was meant; not answered, so keep `JOPES`.

### GLFW (done for Windows, patch 14)
- Remove GLFW. Keep the public API where possible.
- Events-based API stays behind `ENABLE_WINDOW_EVENTS`.
- Implement the immediate-mode window/platform API in `WindowsPlatform` with Win32, structured so other platforms can be added later.

### Keep for the future
Don't delete inactive platform or backend code (Vulkan, D3D12, Linux). Disabled is not deleted.

### Order
1. Replace `std` / CRT.
2. Remove simdjson, disable Taskflow.
3. Remove GLFW.
4. Other platform replacements (filesystem and so on).

In practice dependency removal was done first, so removed code never had to be ported.

### Amalgamation (done, patch 15)
Add `AmalgamateEngine()` to the **existing root `premake5.lua`**, next to `Amalgamate()`. The `amalgamate` and `build` actions should produce `engine.h` as well as `nvrhi.h`. It is an stb-style single header:

```cpp
#define NVRHI_IMPLEMENTATION
#define ENGINE_IMPLEMENTATION
#define ENGINE_ENTRYPOINT // optional
#include "engine.h"
```

Define these in one source file only. `engine.h` requires `nvrhi.h`. Layout of the generated file:

1. Header comment, include guard `ENGINE_SINGLE_HEADER_H`.
2. If no `NVRHI_HAS_*` is defined, define `NVRHI_HAS_D3D11 1`.
3. `MergeFiles(EngineApiFiles, known, out)`.
4. Implementation files inside `#ifdef ENGINE_IMPLEMENTATION`.
5. `Engine/EntryPoint.h` inside `#ifdef ENGINE_ENTRYPOINT`.

Write the file only when its content changed. Requirements: correct include order, no duplicates, internal includes handled, conditional compilation preserved, separate compilation still works, and the single header is tested on its own.

### Working rules
While working on one problem, keep the same patch number and fix that patch until it does the job. Increment only when the problem is done.

With each new patch, always output an updated ENGINE-PORT-HANDOFF.md with the new step, remaining items, and testing status.

Small reviewable patches, no unrelated changes, document each one, and don't go past an unresolved architecture or lifetime problem.

## 3. Decisions made with the user

- The old engine `premake5.lua` was only for understanding the old build. It isn't needed.
- Changed: `std` and CRT are now removed from disabled code too (see step 29). `stb` stays as third-party code; NFD is replaced and the zip API is removed.
- Port the D3D11 path to the new NVRHI API first. D3D12 and Vulkan stay on the old API behind their guards, because NVRHI `r2` doesn't support them yet. They don't build if enabled.

## 4. Code style

- `std` is banned in new code.
- Decided with the user: replacing `std` means proper types in `core.h`. No workarounds or shortcuts.
- Types, functions, methods, namespaces: PascalCase. Acronyms stay uppercase.
- Locals, parameters, struct members: camelBack, no prefix. Bools without `is`/`has`/`should`.
- Globals `g_`, statics `s_`, constants `c_`, each followed by PascalCase. Macros `UPPER_CASE`.
- Plain `enum Name { Name_Value }`, never `enum class`.
- No namespace whose only job is to wrap an enum. A struct may keep its enum inside, with the same naming (`Cursor::Mode_Disabled`).
- Only structs: no `class`, no access specifiers.
- Aliases PascalCase; primitive aliases lowercase (`uint32`).
- Don't nest a function call inside another call's arguments; use a local first.
- No trivial forwarding wrappers.
- A function returning variable-size data takes `Arena*` first and returns a `StringView` / `Slice` or fills one. Containers that stay heap-based until their step are still out-parameters.
- A function with a result arena that needs scratch calls `ScratchBegin(arena)`.
- Raw string literals for long SQL strings.
- Refactor passes also fix duplicated or sloppy code and remove dead commented-out code.

`core.h` itself uses std-like lowercase names (`push_back`, `size`). Match the file you are editing.

## 5. Done so far

| Step | Content |
|---|---|
| 1 | Removed Plugins, string/enum maps, key binding APIs, `KeyBindingDesc`, `CodeStrPair`, simdjson. Events behind `ENABLE_WINDOW_EVENTS`, Taskflow behind `ENABLE_JOPES`. |
| 2 | `DeviceContext` and `ModulesContext` merged into `ApplicationContext` with an explicit destructor. Classes to structs, `m_` removed. Fixed `SharedLib::HasSymbol` (was always false). |
| 3 | Added `Array::insert` and `Array::erase` to `core.h`. `LayerStack` and device managers use `Array`. |
| 4 | D3D11 path on the new NVRHI API. WRL `ComPtr` for COM. `DefaultMessageCallback` replaced by `LogDeviceMessage`. |
| 5 | Added `StringView` to `core.h`, `String` conversions, and `hashValue` for both. |
| 6 | Fixed engine asserts with a message never firing (since patch 3, `core.h` replaced the engine's `CORE_ASSERT`). |
| 7 | `~ApplicationContext` no longer uses `std::sort` / `std::vector` / `std::pair`, no nested `waitForIdle` call. `LinuxPlatform.cpp` is no longer a module unit and compiles. |
| 8 | `formatString` supports `%f` (width, precision, `-`, `0`). |
| 9 | Added path helpers to `core.h`: `pathFileName`, `pathStem`, `pathExtension`, `pathParent`, `pathJoin`, `isPathSeparator`, `pathRootLength`. |
| 10 | `LOG_*`, `CORE_ERROR_MESSAGE` and engine assert logging use `printf` style. Fixed wrong placeholders. Removed two `CORE_ASSERT("Unknown Key", false)` lines that never fired. |
| 11 | Platform file layer for Win32 and Linux, recursive operations in `Core.cpp`. `FileSystem`, `Log` and `ApplicationDesc` use `StringView` / `String`. |
| 12 | `SharedLib`, module loading and the entry point ported. UTF-8 command line on Windows. Added `OS::StartDetached` and `OS::GetCommandLineUtf8`. |
| 13 | Event `ToString` returns `String`. Removed `operator<<` for events. |
| 14 | GLFW replaced by a Win32 window and input layer in `WindowsPlatform.cpp` (message fiber, custom title bar, XInput, theme changes). Fixed off-by-one mouse button, gamepad button and joystick indices. |
| 15 | `AmalgamateEngine()` writes `engine.h` (Windows, D3D11). Triangle example uses it and links the C runtime; the other examples stay without it. |
| 16 | `Core.h` includes every standard header the engine uses (first MSVC errors). |
| 17 | Remaining non-Vulkan `std::string` / `std::string_view` moved to `String` / `StringView`: window title, adapter and renderer names, shader macros, profiler, HTTP, font queries. |
| 18 | Teardown: all modules get `OnModuleShutdown`, then layers are deleted, then libraries are unloaded. |
| 19 | `HashMap::erase`; `modules` uses `HashMap`; input state uses `bool` arrays; job queue and profiler stacks use `Array`. Fixed a deadlock when a main-thread job submitted another. `core.h` calls `::move` / `::swap` so `std` element types work. |
| 20 | Added `Stack` and `Queue` (ring buffer) to `core.h`. The profiler stacks and the main-thread queue use them. |
| 21 | `std::vector` / `std::pair` to `Array` / `Pair`, except Vulkan and the disabled file dialogs. |
| 22 | Callbacks are function pointers with `void* userData`: main-thread jobs, `FileWatcher`, audio device, window events. |
| 23 | Removed `Ref`, `Scope`, `CreateRef`, `CreateScope`. The `modules` map owns `ModuleData`; `GetModuleData` returns a plain pointer. |
| 24 | `std::mutex` and lock guards to `Mutex` / `LockGuard`, `std::array` to `StaticArray` and plain structs (disabled file dialogs excepted), `std::optional` removed from `AdapterInfo`. |
| 25 | `std::chrono` timing, `std::this_thread::sleep_for` and `std::tm` removed: `Timer` uses `Application::GetTime`, added `OS::SleepSeconds` and `OS::DateTime`. |
| 26 | `<random>` replaced by `PCG32` in `core.h`, seeded with `OS::FillRandom`. `Random64()` reads its ID from `OS::FillRandom`, which fixes a data race on its old shared engine. Added `hashValue` for `Random64`, so it and its aliases work as `HashMap` keys. |
| 27 | `std::thread` replaced by `Thread` and `hardwareThreadCount()` in `core.h`, implemented in `platform-windows.cpp`. Fixed `FileWatcher` terminating on restart or destruction after its thread had exited by itself. |
| 28 | Remaining removable `std` uses and unused `std` headers removed. `Buffer` uses `memAlloc` / `memFree`. `HttpGet` cancel flag is `volatile int32`. |
| 29 | Image APIs take `StringView`. The zip API (`ExtractZip`, miniz) is removed, decided with the user. File dialogs use Win32 `IFileDialog` instead of NFD and are always built. |
| 30 | `namespace Math` moved from the engine to `core.h`. `Math::min` / `max` are now the `core.h` ones. |
| 31 | `atan2f` and `fabsf` added to `core.cpp` (from musl), `exit` to `OS::Exit`, `RefreshTimeZone` and `std::hash<Core::Random64>` removed. |
| 32 | The `NoCRT` switch in the root `premake5.lua` now covers the Triangle and the engine. `ShaderBlob.h` uses `String` / `Array`. `WinMain` is used with `CORE_NO_CRT`. Added `wideLength` to `core.h`. Removed the CRT needs of `wcs*`, `thread_local` (fiber local storage) and the one global destructor (`s_ClientName`). |
| 33 | Removed `<stdint.h>` from `Core.h` and `ShaderBlob.h`. The engine and `ShaderBlob.h` use the `core.h` types (`uint32` and so on) instead of `uint32_t`. |
| 34 | Removed the unused `ENUM_CLASS_FLAG_OPERATORS` macro from `Base.h`, and the duplicate `#include <initializer_list>` from `Core.h` (`core.h` provides it). |
| 35 | Vulkan members and getters in `Core.h` use `String` / `Array`, so `<string>` and `<vector>` are gone; `VulkanDeviceManager.cpp` updated to match. Include cleanup: repeated `nvrhi` includes in `Core.h`, the second `windows.h` in `EntryPoint.h`, `stdlib.h` in `LinuxPlatform.cpp`. |
| 36 | Fixed `FileWatcher::Stop` hanging when called before the thread had issued its read. `Start` opens the directory (overlapped) and creates a stop event; `Watch` waits on the read or the stop event. Removed a duplicate `running` check. |
| 37 | `FileWatcher` no longer reads stale data when its buffer overflows. It logs a warning and sends `FileWatcherEvent::Overflow`. Added the missing `void* userData` parameter to `FileWatcher::Start` in `LinuxPlatform.cpp` (still not implemented). |
| 38 | `SpinningCube` and `FeatureTest` use `engine.h`, with the same premake setup as `Triangle`. The cube draws off screen and copies to the back buffer, and now follows window resizes. `FeatureTest` runs headless inside `CreateApplication` and leaves with `OS::Exit`. No Win32 or D3D11 calls in these examples or `Triangle`. Added `DeviceInstanceDesc::messageCallback`, warning and info message boxes (`ErrorMessage` is now `ShowMessage`, UTF-8), a `CORE_ENABLE_ERROR_MESSAGE` switch and a D3D11 device leak report at teardown. |
| 39 | Mouse position, gamepad axes and window content scale return `Math::float2`. `DeviceDesc::api` is one value; removed `BackendCount` and the backend fallback loop. Removed `FrameInfo`: layers take `Timestep`, and `Window::framebuffer` holds the frame's back buffer. Gamepad events are skipped when there is no event callback. The device manager list and `GetDevice(index)` stay, decided with the user. |
| 40 | Events are plain data: `enum EventType { EventType_... }` and `Event` with unnamed union members named like the type. Removed the event classes, both `EVENT_CLASS_*` macros, `DispatchEvent`, categories, `ToString`, `handled`, and the never-sent `KeyHeld` / `WindowMoved`. `Layer::OnEvent` returns `bool`. No getter function, decided with the user. `Triangle` enables window and gamepad events, logs each one in `OnEvent`, and calls `AllocConsole` so the log is visible. |
| 41 | The D3D11 swap chain is created with `CreateSwapChainForHwnd` and `DXGI_SCALING_NONE`, so the old frame is not stretched during resize. |
| 42 | Consistency renames: `outWeight` to `outHeight`, `Image::isValid` to `IsValid`, `shouldPause` to `paused`. The user wants `isVSync`, `isTitleBarHit`, `isNvidia`, `isHDR`, `isDir` and `hasLength` kept as they are. `CORE_ENABLE_*` macros are now `ENABLE_*`. |
| 43 | All enums are plain `Name_Value`. Removed the namespaces around `Key`, `MouseKey`, `Joystick`, `GamepadButton` and `GamepadAxis`, and the `KeyCode`, `MouseCode`, `JoystickCode`, `GamepadCode` and `GamepadAxisCode` aliases. Removed the unused `Modifier` / `ModifierCode`. Converted `Cursor::Mode` (stays inside `Cursor`, field `CursorMode` is now `mode`), `HttpResult`, `AppDataType`, `FileWatcherEvent` and `AccentShade`. Values and underlying sizes are unchanged. |
| 44 | Message boxes mirror logging: `ShowMessage` and `MessageType` became `Message::Error` / `Warn` / `Info`, the `CORE_*_MESSAGE` macros became `MESSAGE_ERROR` / `MESSAGE_WARN` / `MESSAGE_INFO`, `ENABLE_ERROR_MESSAGE` became `ENABLE_MESSAGE`, and `CORE_LOG_LEVEL` became `LOG_LEVEL`. `core.h` in NVRHI has no logging or message code and was not changed. |
| 45 | `SetDeadZoon` / `deadZoon` are now `SetDeadZone` / `deadZone`. The gamepad input functions use `(Joystick id, GamepadButton button)` in both the header and the source. |
| 46 | Implementations moved from `core.h` to `core.cpp`: `formatString` and its helpers (now private to the `.cpp`), the path functions, `StringView::find` / `rfind`, `String::assign` / `append`, `hashValue(StringView)`, and the seeded `PCG32` constructor and `Next(bound)`. Templates, `constexpr` code and small hot functions stay in the header. |
| 47 | Configurations follow the user's old game premake: `Debug`, `Release`, `Profile`, `Dist` with `BUILD_*` macros, `NDEBUG` only in `Dist`. `Base.h` and `EntryPoint.h` read `BUILD_*` (before, the `CORE_*` ones were never defined, so every build acted as Dist). `CORE_ASSERT` is now `ASSERT` everywhere (NVRHI and engine), defined once in `core.h` with an optional message, on in all configurations except `Dist`. `CORE_VERIFY` and `ENABLE_VERIFY` are removed. `NOT_YET_IMPLEMENTED` works inside `if` / `else`. Removed `AlignUp`, `Hash`, `HasFlags`, `CORE_BIND_EVENT_FN`. Fixed `CORE_PROFILE_ALLOC` (parameter is `ptr`). `ASSERT` depends only on `BUILD_DIST`, so builds without it have asserts on even with `NDEBUG`. Tracy is used only when `TRACY_ENABLE` is defined. Renamed `CORE_UNREACHABLE`, `CORE_PLATFORM_WINDOWS`, `CORE_PLATFORM_LINUX`, `CORE_NO_CRT` and `CORE_FORCE_DISCRETE_GPU` to drop the `CORE_` prefix. `DEBUGBREAK` moved from `Base.h` to `core.h` and `coreAssertFail` uses it. It covers MSVC and POSIX (`raise(SIGTRAP)`); web is left for later. MinGW (used for checks in the sandbox) gets `__debugbreak` from `<intrin.h>`. The mobile path is untested. |
| 48 | `Window` is a plain struct with free functions: `InitWindow`, `DestroyWindow`, `SetWindowTitle`, `MaximizeWindow`, `MinimizeWindow`, `RestoreWindow`, `ShowWindow`, `HideWindow`, `FocusWindow`, `ToggleWindowFullScreen` (now `void`), `IsWindowMaximized`, `IsWindowMinimized`, `IsWindowFocused`, `GetWindowContentScale`, `UpdateWindowEvents`. Removed `GetNativeHandle` (read `handle`), `IsFullScreen`, `GetWidth`, `GetHeight` (read `desc`). Members reordered: `isTitleBarHit` is the only one the app writes on the main window; the rest are under an "owned by the engine" comment. `Triangle` and `SpinningCube` updated. |
| 49 | `Input` keyboard, mouse and cursor functions read the last focused engine window (`ApplicationContext::inputWindow`, set on `WM_SETFOCUS`, back to the main window in `DestroyWindow`). `PollWindowEvents` uses it too. Gamepad state and dead zone stay on the main window. No public API change. |
| 50 | Closing a second window no longer shuts down the app. `Window::closeRequested` is set on `WM_CLOSE` and cleared by `InitWindow`; the app destroys its own windows. `Triangle` has a tool window test: F2 open / close, F3 cursor lock, F11 full screen on the focused window, input state in the main title. |
| 51 | The engine manages every window: `ApplicationContext::windows`, filled by `InitWindow` / `DestroyWindow`. `InitWindow` creates the swap chain when a device exists, and the frame loop sets `framebuffer` and presents for each window that is not minimized. `pauseOnMinimize` pauses when all windows are minimized, `pauseOnFocusLoss` when none has focus. `Triangle` no longer drives its tool window's swap chain. |
| 52 | `FeatureTest` also tests the engine: path helpers, directories, text and binary files, recursive copy / rename / delete with non-ASCII paths, `FileWatcher` (stop right after start, added, modified, overflow), `Thread` and `Mutex`. Not covered: main-thread jobs (the test never enters the run loop), modules, file dialogs, gamepads. |
| 53 | `Window` cannot be copied or moved, and its destructor asserts that it was destroyed. |
| 54 | New `Examples/Tiny2D`, from github.com/johmani/Tiny2D (`1579b65`), ported to the engine and D3D11: lines, circles, boxes, wireframes. Sprite and text code is kept unported under `ENABLE_TINY2D_SPRITE` / `ENABLE_TINY2D_TEXT` (off, `#error` if defined); no `msdf-atlas-gen` or font header. Shader header includes for DXBC, DXIL and SPIR-V are behind `NVRHI_HAS_*`; only DXBC is built. `Examples/Tiny2D/main.cpp` uses interactive `OrbitCamera` and `FlyCamera` ported from `cameraRef.txt` (Tab switches, F focuses, scroll wheel behind `ENABLE_WINDOW_EVENTS`). Added `quat`, `float4x4`, `angleAxis`, `transformMatrix`, `lookAt`, `perspective`, `radians`, `exp`, `length(quat)`, `normalize(quat)` and a few vector operators to `core.h` `Math`, plus `expf` to `src/common/core.cpp` for `NO_CRT`. Fixed along the way: line list thickness on second vertices, wire shapes ignoring `thickness`, buffer resize copying a count as bytes. Also fixes MSVC LNK2019 from a second source file: 39 public functions were defined `inline` in `d3d11-backend.h`, now in the `d3d11-*.cpp` files. |
| 55 | First step of `temp/Plan.md`: arena, `ArenaTemp`, `ArenaScope`, two scratch arenas per thread (per fiber on Windows) and `Slice` in `core.h` / `core.cpp`, with virtual memory, scratch slots and `ArenaFatal` in `platform-windows.cpp`. `ChunkList` is left for the step that uses it. `ArenaPopTo` clamps to the block header, which the plan appendix did not (`ArenaPop` could move into the header). `ListDirectory` uses `PushWide` with scratch as the trial. Arena tests added to `FeatureTest`. |
| 56 | `Stack` and `Queue` in `core.h` are now linked lists on an arena with `StackPush` / `StackPop` / `QueuePush` / `QueuePop`; the old templates are gone. `ApplicationContext` has `permanentArena` (profiler stacks) and `jobArena` (main-thread queue, under its mutex). Tests in `FeatureTest`; `Triangle` logs a main-thread job test. Fixed in the same step: `Stack` and `Queue` members were uninitialized inside `ApplicationContext` (intermittent crash in `NodeAlloc`); containers now default to empty. |
| 57 | `HashMap` is gone; `core.h` has `Map` on an arena. Modules use it in `permanentArena`; the D3D11 blend, depth stencil and rasterizer caches use it in a device arena and release their COM objects in `~Device`. Texture and buffer view caches are `d3d11::ViewCache`, a heap list that dies with the resource. `elementStrides` is a plain array. `state-tracking.*` is out of the amalgamation (files kept). Module load and unload still has never been run. |
| 58 | Engine string APIs use arenas: `PushString`, `PushFormat`, `PushPathJoin`, `ChunkList` (`PushWide` / `PushUtf8` are private to `WindowsPlatform.cpp`). File, directory, dialog, command line, HTTP, font name, app data and `SharedLib::GetError` functions take `Arena*`. `pathJoin`, `ToWide`, `ToUtf8` and `Widen` are removed; `formatString` stays for NVRHI. `LOG_*` and `MESSAGE_*` format into scratch. Fixed: `ScratchSlots` keeps the last error, which `FlsGetValue` cleared before `LOG_*` read `LastError()`. New `FeatureTest` checks. Fixed D3D11 `beginMarker`: names are converted as UTF-8 and stay terminated when too long. |
| 59 | Engine-owned strings and lifetimes. `ApplicationContext::frameArena` (cleared each frame), `ModuleData::arena`. Strings of `WindowDesc`, `ApplicationDesc`, `ModuleData`, `AdapterInfo`, `FontInfo` and the renderer name are `StringView`s copied into the owning arena. Windows do not store their title (`Plan.md` had a window arena) and `WindowDesc::iconFilePath` is removed, both decided with the user. `FileWatcher::target` uses a fixed 4096 byte buffer. `EnumerateAdapters` and `QueryFont` take `Arena*` (`QueryFont` was missed in step 58). `FileWatcher` cannot be copied. `InitWindow` asserts the window is not open. New checks in `FeatureTest`; `Triangle` logs the permanent arena position when the tool window opens. |

Behavior to know:
- Since step 59 the engine copies the strings of `ApplicationDesc` and `WindowDesc` in the `ApplicationContext` constructor and `InitWindow`. They only have to be valid until then.
- Since step 59 `window.desc.title` is empty after `InitWindow`, so set it again when reopening a window with its old desc. `WindowDesc::iconFilePath` is gone: the icon is the `ENGINE_ICON` resource. The Windows layer does not read `iconFilePath` (the icon is the `ENGINE_ICON` resource).
- Since step 59 `FileWatcher::Start` fails for paths of 4096 bytes or more.
- Since step 59 `ModuleData::name` is valid until the module is unloaded, and `AdapterInfo::name` and `FontInfo::filePath` live in the arena passed to the call. Replace `.c_str()` on these with `.data()`.
- `frameArena` is for the main thread only. Anything pushed to it is gone at the start of the next frame.
- Profiler record names are not copied: the `StringView` passed to `CPUBegin` / `GPUBegin` or a scope must outlive the record.
- Since step 58 a returned `StringView` / `Slice` is valid until its arena is popped below it or released. Strings from these functions are zero terminated, so `.data()` works with `%s`.
- Since step 58 app code passes an arena: `ReadTextFile`, `ReadBinaryFile`, `ListDirectory`, `ExecutablePath`, `GetAppDataPath`, `GetExecutableVersion`, the file dialogs, `QuerySystemFontFamilyName`, `GetCommandLineUtf8`, `HttpGet`, `SharedLib::GetError`.
- Since step 58 `LOG_*` and `MESSAGE_*` are statements (`do { } while (0)`), not expressions.
- Since step 58 `HttpGet` has no length limit on host, path and headers, and no longer returns `HttpResult_InvalidArgument`.
- Since step 55 a failed arena allocation ends the program in every configuration. Do not use scratch from a global constructor.
- Since step 53 a `Window` that goes away while open hits an `ASSERT` (not in `Dist`). Do not open or close windows from an event callback: it can run while the engine is looping over `ApplicationContext::windows`.
- Since step 48 app code calls `Core::SetWindowTitle(window, title)` and so on; the `Window` methods are gone.
- A second window can be created with `InitWindow` (not run). Since step 51 the engine creates its swap chain and presents it; the app draws into `framebuffer`, which is null on the frame the window is created and while it is minimized (also for the main window with `pauseOnMinimize` off). The app still owns the `Window` and must call `DestroyWindow` before it goes away. Since step 49 `Input` keyboard, mouse and cursor functions follow the last focused window, so main-window code also sees keys typed in another window unless it checks `IsWindowFocused`. Since step 50 only closing the main window shuts down the app (events off); for other windows check `closeRequested` and call `DestroyWindow`. A `Window` must not be moved or copied after `InitWindow`.
- Since step 47 build scripts define `NO_CRT`, not `CORE_NO_CRT`. An old define is silently ignored.
- Since step 47 app build scripts must define `BUILD_DEBUG`, `BUILD_RELEASE`, `BUILD_PROFILE` or `BUILD_DIST`. `CORE_DEBUG` and the like are ignored.
- `ASSERT` is active in Debug, Release and Profile, not Dist. A failure breaks into the debugger and execution continues on resume; without a debugger the program ends (no engine log entry). CRT builds print to `stderr`, `NoCRT` builds write to the debugger output.
- Former `CORE_VERIFY` checks and `NOT_YET_IMPLEMENTED` now break into the debugger without an engine log entry, and end the program if no debugger is attached (except in Dist).
- `Release` no longer defines `NDEBUG`, so other `NDEBUG` code (NVRHI debug checks and live resource counts) is now on in Release and Profile.
- `ThirdParty/tracy` is not in the repo. Without it the Profile macros do nothing.
- Since step 46 `formatBuffer`, `FormatOut` and `formatFloatDigits` are not public. The path functions and `formatString` need the NVRHI implementation at link time. Regenerate `nvrhi.h`.
- Since step 45 app code calls `Input::SetDeadZone`.
- Since step 43 app code uses `Key_A`, `MouseKey_Left`, `Joystick_0`, `GamepadButton_A`, `GamepadAxis_Left`, `Cursor::Mode_Disabled`, `HttpResult_Ok`, `AppDataType_Local`, `FileWatcherEvent_Added` and `AccentShade_Base`. The enum name replaces the old `...Code` alias.
- An integer no longer converts to `Key`, `MouseKey`, `Joystick`, `GamepadButton` or `GamepadAxis` without a cast. These enums have no `++`: loop over an `int` and cast.
- Since step 42 app code must use `Image::IsValid` and the `ENABLE_*` macro names. An old `CORE_ENABLE_*` define is silently ignored.
- `DeviceDesc::messageCallback` receives NVRHI messages in place of the engine log (D3D11 only).
- App code does not call platform APIs. If the engine lacks something, add it to the engine.
- The D3D11 device manager sends an error to the message callback if the device still has references at teardown.
- Show message boxes through `MESSAGE_ERROR`, `MESSAGE_WARN` and `MESSAGE_INFO`. They do nothing unless `ENABLE_MESSAGE` is defined; the three examples define it in their premake files.
- Since step 44 old `ENABLE_ERROR_MESSAGE` and `CORE_LOG_LEVEL` defines are silently ignored.
- `SpinningCube` and `FeatureTest` generated from their own folders now link the C runtime, like `Triangle`.
- On `FileWatcherEvent::Overflow` the path is the watched target and changes were lost. Rescan it. `switch` statements over the event may need the new case.
- `FileWatcher::Start` now logs open failures on the calling thread. `running` is `volatile int32`.
- `FileWatcher::Stop` must not be called from its own callback (the thread would join itself). This was already so before step 36.
- `ENUM_CLASS_FLAG_OPERATORS` is gone. App code that used it must define its own operators.
- `Core.h` no longer includes `<stdint.h>`. App code that uses `uint32_t` and the like should include it or switch to `uint32`.
- With `NO_CRT`, do not add globals that have destructors (they need `atexit`) or use `thread_local`.
- With `NO_CRT`, `Random::GetGenerator` is per fiber, not only per thread.
- The log client name is cut to 63 bytes.
- `ShaderMake::FormatShaderNotFoundMessage` returns `String`; `EnumeratePermutationsInBlob` fills an `Array<String>`.
- The `NoCRT` switch applies to builds from the root. A Triangle generated from its own folder links the C runtime.
- `userData` must stay valid until the callback runs (for `FileWatcher`, until `Stop` returns). Never pass the address of a local to a queued job.
- Jobs still queued at shutdown are dropped without running, so heap `userData` owned by a job is not freed.
- `GetModuleData` returns a pointer that is valid until the module is unloaded. A module cannot unload itself from `OnModuleShutdown`.
- `ShaderMacro` holds `const char*`, because ShaderMake needs null-terminated strings. Pass `.c_str()`.
- `HttpGet` fills a `String`. If it stops early (cancel, too large, read failure), the body is empty. `Incomplete` still returns what arrived.
- `QuerySystemFontFamilyName` and adapter names are now UTF-8, not ANSI.
- `String64` converts to `StringView` up to the first zero, not all 64 bytes.
- All engine paths are UTF-8. App code passes `.c_str()` when it has a `std::string`.
- `Copy` is always recursive and takes `CopyMode_Fail` (default), `CopyMode_Overwrite` or `CopyMode_Skip` instead of `std::filesystem::copy_options`.
- `ReadBinaryFile` fills an `Array`. `ReadTextFile` returns `bool` and fills a `String`.
- `ReadTextFile` on Windows turns CRLF into LF. The old one left trailing zero characters.
- `HasSymbol`, `GetSymbol`, `GetFunction` and `GetVariable` take `const char*`.
- Float values in event strings print with six decimals.
- App code must convert its `LOG_*` calls from `{}` to `printf` style, and pass `.c_str()` for strings. GCC and Clang warn on a mismatch, **MSVC does not**.
- `formatString` has no `%g`, `%e`, `%p`, `+` or `#`.
- `Base.h` includes the NVRHI headers and then replaces `CORE_ASSERT`. NVRHI inline code keeps NVRHI's assert. Keep that include order.
- With events off, the window close callback calls `Application::Shutdown()` directly.
- `~LayerStack` is now `LayerStack::Clear()`, `~Window` is now `Window::Destroy()`.
- Teardown order: GPU queries, running jobs, main-thread queue, module shutdown (last loaded first), layers, jobs and queue again, module libraries, window and swap chain, devices.
- A layer's `OnDetach` can now run after its module's `OnModuleShutdown`, if the module did not pop it.
- `UnloadModule` called while the app runs does not remove layers. The module must pop and delete its own in `OnModuleShutdown`.
- The validation layer isn't ported in `r2`; it is behind `ENABLE_NVRHI_VALIDATION`.
- App code must use the new types. Layers override `OnBegin` / `OnUpdate` / `OnEnd` with `Timestep`, and read `Application::GetWindow().framebuffer`. It is null outside those calls, when headless and when `BeginFrame` fails.
- The engine needs `memAlloc` / `memFree` from the NVRHI implementation at link time.
- `DeviceDesc::api` defaults to D3D11, then D3D12, then Vulkan, by what is compiled in. There is no fallback: if that backend fails, the app exits.
- `AdapterInfo::uuid` and `luid` are structs with `bytes`; check `uuidValid` / `luidValid` before reading.
- `Mutex` is a spinlock. The log holds it during console and file writes.
- `OS::LocalTime` takes Unix seconds (`int64_t`) and returns `OS::DateTime`: full year, month from 1, no year day or DST flag. It returns zeros on failure.
- `Timer::start` is a `double` in seconds.
- `OS::SleepSeconds` rounds up to whole milliseconds on Windows.
- `Random::GetGenerator` returns `PCG32&`. It does not work with `std` distributions or `std::shuffle`. Random sequences differ from before.
- Steps 26 to 28 change `core.h`, so regenerate `nvrhi.h`.
- `OS::LocalTime` follows the current Windows time zone. Apps use it instead of `localtime`; `OS::RefreshTimeZone` is gone and its calls should be deleted.
- `Random64` is not a key in `std` containers without your own hasher. `HashMap` works.
- `OS::Exit` does not run static destructors or `atexit` handlers on Windows.
- `Math::min` / `max` take two arguments of the same type.
- Dialogs return `bool` and fill a `String`. Filters are `Pair<StringView, StringView>`.
- Image paths are UTF-8.
- `Core.h` no longer includes most `std` headers. App code must include what it uses.
- `HttpGet` takes `const volatile int32* cancel`; set it with `atomicStore`.
- `Core::Hash` uses `hash_combine`: values differ from before, it is no longer `constexpr`, and it does not accept `std` class types.
- `Thread` is implemented for Windows only. It must not move while running, and `join` must be called before it is destroyed.
- Keep forward declarations and dependent implementations out of the middle of headers: declare in the header, define in the `.cpp`.
- `Random64` makes unique IDs for assets and entities. `Random64()` costs a system call; if entities are spawned in very large numbers, use a counter for the ones that are not saved.

- Patch 14: gamepads are XInput only. Mouse button events send `MouseKey` values. The app icon resource is `ENGINE_ICON`. Theme accent is `0xAARRGGBB` (not compared with the old GLFW fork). Linux has no window layer now. Vulkan still references GLFW.
- Patch 14 testing: MinGW syntax check only (`Core.cpp` clean, one older error in `WindowsPlatform.cpp`). Not linked or run.

## 6. Remaining

### Next
1. `FileWatcher` is not implemented on Linux.
2. Vulkan: move to the new NVRHI API and off GLFW once `r2` supports Vulkan.
3. Jobs stay disabled (`ENABLE_JOPES`), decided with the user. A `Jops::Run` / `Group` / `Wait` API on `Thread` was proposed, not accepted.

- The user reports that the code through patch 31 compiles and runs well (with the C runtime).
- Patches 21 to 23: MinGW syntax check and triangle link only. Callbacks and modules not run.
- Patch 20: MinGW syntax check and triangle link; `Stack` and `Queue` run under AddressSanitizer and UBSan against `std::deque`. Not run in the engine.
- Patch 19: MinGW syntax check and triangle link; `HashMap::erase` run under AddressSanitizer and UBSan. Profiler and job queue not run.
- Patch 18: MinGW syntax check and triangle link only. Shutdown with a loaded module has not been run.
- While `std` remains, include the header for every `std` symbol; MinGW hides missing ones.

4. Resize artifact: not fully solved, and the user decided to stop working on it. Do not reopen unless asked. Tried DirectComposition with drawing from `WM_NCCALCSIZE` / `WM_SIZE`: less visible, still there, and dropped at the user's request (too much code). Only the no-stretch behavior is wanted from it.

5. D3D12 and Vulkan were not checked for the same `inline` definition problem.
6. Tiny2D sprites need a texture binding that works on D3D11 (no bindless). Text needs `msdf-atlas-gen` or another glyph source. Both need porting.
7. NVRHI D3D11 `writeBuffer` uses `D3D11_MAP_WRITE` for a partial write to a `CpuAccessMode::Write` buffer, which dynamic buffers do not allow. Found by reading the code in step 54, not fixed. Tiny2D uses default-usage buffers.

### a. `std` / CRT (562 `std::` uses at the start)

Decided with the user:
- No path type. UTF-8 `String` / `StringView` plus free functions, UTF-16 only at the Win32 boundary. Public signatures change.
- Logging is `printf` style. (done)

Outside `VulkanDeviceManager.cpp`, the `std::` uses that remain are `std::initializer_list` (stays, decided with the user) and `SubmitTask` (`ENABLE_JOPES`).

C runtime: only `LinuxPlatform.cpp` and the Linux log clock call libc. `sinf`, `cosf`, `sqrtf`, `atan2f` and `fabsf` come from the CRT, or from `core.cpp` with `NO_CRT`. The `NO_CRT` engine build works since patch 32.

Decided with the user: replace `std` and CRT everywhere, including disabled code. `std::initializer_list` stays. The `#include` cleanup is a separate patch.

Rule decided with the user: the engine uses what `nvrhi` has; general code that is missing goes into `nvrhi`.

`stb` is third-party C code and still uses the C runtime.

Watch out:
- `StringView` is not null-terminated. Copy to a `String` before passing it to a C API.
- Decided with the user: function pointers with `void* userData` for now; revisit if not good enough. `SubmitTask` (`ENABLE_JOPES`) still takes `std::function`.
- The profiler scope stacks hold objects whose destructors end the scope. A container that moves elements on growth can trigger that.
- `core.h` declares global `min`, `max`, `move`, `swap`, which can be ambiguous with `std` ones on `std` types.

### b. Small items
- Vulkan still references GLFW.
- Optional: make `Mutex` use `SRWLOCK` on Windows, in a separate patch. Not decided.
- Optional: high-resolution waitable timer for the frame limiter. Not decided.

### c. NVRHI core & backend limits
- 64-bit only; `size_t` and `ptrdiff_t` keep their names.
- `NO_CRT` trig functions return NaN beyond ±1,048,576 rad; other libm functions need adding as needed (added so far: `atan2f`, `fabsf`, `expf`).
- `_mm_pause` is not in the `#pragma intrinsic` list (check on MSVC if `Mutex::lock` is compiled in).
- `d3d12/`, `vulkan/`, and `validation/` are untouched and do not build; `state-tracking.*` and `versioning.h` are unused by the DX11 build.
- Arena conversion: follow `temp/Plan.md`, next is step 60 after step 59 is built on Windows. Step 60 needs the user's answer on non-owning descs first. `DeviceInstanceDesc::vulkanLibraryName` is still a `String` (Vulkan port or step 63). Later: remove remaining `private:` labels in `core.h` (`StaticArray`, `String`). D3D12 and Vulkan still name `HashMap` and `TextureBindingKey_HashMap`, so they need `Map` when ported.

## 7. Open risk

None blocking. The `FileWatcher::Stop` hang was fixed in patch 36. The module unload / layer order problem was fixed in patch 18.

## 8. Testing status

Step 59 was started on the user's request; no separate Windows result for patch 58 was reported.

Patch 59: MinGW syntax check of the five examples against regenerated `engine.h` / `nvrhi.h`, with and without `NO_CRT`, gives the same 5 D3D11 header gap errors before and after. With a temporary header shim all five compile and link (C runtime, static), with and without `ENABLE_WINDOW_EVENTS`. `LinuxPlatform.cpp` GCC syntax check: same result before and after. Not run (Wine fails in the sandbox), not built with MSVC. Module load and unload has still never been run: there is no module project. Check on Windows: `Debug` and `Dist` with `NoCRT` true and false, `FeatureTest` passes, all examples draw and exit with no device leak message, titles of `Triangle` and `SpinningCube` update, and reopening the `Triangle` tool window (F2) many times logs the same permanent arena position.

Step 58 was started on the user's request for the next step; no separate Windows result for patch 57 was reported.

Patch 58: all five examples syntax check with MinGW before and after with the same known D3D11 header gaps, with and without `NO_CRT`. All five also link with MinGW (C runtime, static) using a temporary header shim for those gaps. `PushString`, `PushFormat`, `PushPathJoin` and `ChunkList` pass on Linux (AddressSanitizer, UBSan) with a stand-in platform file. `LinuxPlatform.cpp` passes a GCC syntax check. Not run on Windows (Wine crashes in the sandbox), not built with MSVC. Check on Windows: `FeatureTest` passes, all examples draw, log lines and the `Triangle` title look right, dropped files and file dialogs return correct paths, non-ASCII marker names show in a graphics debugger, the app restarts if asked to. No test for an empty drive root, `HttpGet`, dialogs or modules.

The user reports that patch 56 builds and runs.

Patch 57: the `Map` tests pass on Linux (AddressSanitizer, UBSan) with a stand-in platform file. MinGW syntax check of the five examples gives the same errors before and after, with and without `NO_CRT`. Not linked or built with MSVC; the D3D11 caches and modules have not run. Check on Windows: `FeatureTest` passes, all examples draw, and exit shows no device leak message.

The user reports that patch 55 builds and runs.

Patch 56: the container tests pass on Linux (AddressSanitizer, UBSan) with a stand-in platform file. MinGW syntax check of the five examples gives the same errors before and after, with and without `NO_CRT`. Not linked or built with MSVC; the job queue and profiler stacks have not run. Check on Windows: `FeatureTest` passes, `Triangle` logs `main thread jobs: PASS`, and every example exits cleanly.

Patch 55: the arena tests from `FeatureTest` plus a header clamp case pass on Linux (g++ `-std=c++20`, AddressSanitizer, UBSan) with a stand-in platform file, not committed. MinGW syntax check of the five examples against regenerated `engine.h` / `nvrhi.h`, with and without `NO_CRT`, gives the same errors before and after (D3D11 header gaps). `core.cpp` and `platform-windows.cpp` compile with MinGW both ways. The Windows platform code has not run. Not linked, not built with MSVC. Check on Windows: `Debug` and `Dist`, `NoCRT` true and false, `FeatureTest` passes, exit shows no leak report.

Patch 54: regenerated `nvrhi.h` and `engine.h` with `ThirdParty\premake\premake5.exe amalgamate`. Redid `Examples/Tiny2D` as a minimal port of the staged originals (keeping `Framebuffer`, `LinePass`, `InstancedPass<T>`, `CircleAttributes`, `BoxAttributes`, `s_Data`, tabs, and `vertexBufferPtr++` / `instanceDataPtr++` pointer-bump batching, backed by `memAlloc` / `memFree` staging memory and `nvrhi::writeBuffer` into default-usage buffers; `ENABLE_TINY2D_SPRITE` / `ENABLE_TINY2D_TEXT` sections kept intact behind their guards), then combined `Tiny2D.h` and `Tiny2D.cpp` into a single stb-style `Tiny2D.h` (`#ifdef TINY2D_IMPLEMENTATION`, defined in `main.cpp`; `Tiny2D.cpp` removed), and moved `CameraTransform`, `CameraView`, `OrbitCamera`, and `FlyCamera` into a single stb-style `Camera.h` (`#ifdef CAMERA_IMPLEMENTATION`, defined in `main.cpp`). Added `#ifndef offsetof` to `include/nvrhi/common/core.h` and moved the four vector operators (`-float3`, `float3*float3`, `float4+float4`, `float4*float`) up with the other vector operators in `namespace Math`. Shaders unchanged from the minimal D3D11 port. `Build\Tiny2D.vcxproj` (regenerated with `premake5 vs2022`) compiles and links cleanly with MSVC across all 4 tested combinations: `NoCRT=true` `Debug|x64` and `Dist|x64` (only pre-existing shader stamp and `LNK4210` warnings), and `NoCRT=false` `Debug|x64` and `Dist|x64` (only pre-existing shader stamp warnings). `premake5.lua` restored to `NoCRT=true`. Fixed along the way: `bufferIndex` set to `0` on interleaved vertex attributes (fixing black screen), `CreateInputLayout` avoids `static` `VertexAttributeDesc` arrays (which needed `atexit` under `NO_CRT`), `DrawLineStrip` reserves `(size - 1) * 2` vertices, `ResizeBuffer` copies `sizeof(T) * count` bytes, `DrawLineList` sets `thickness` on the second vertex, `DrawWireCylinder` / `DrawWireCapsule` pass `desc.thickness`. `Tiny2D.exe` was not run interactively. Earlier check notes: the first version failed to link with MSVC (`getDesc` for `Texture` and `Buffer`); fixed in the current file. Optimized MinGW objects of `main.cpp` and `Tiny2D.cpp` reproduced it and now have no missing `nvrhi`, `Core` or `Tiny2D` symbols. Separate D3D11 `.cpp` checks give the same result before and after. `Tiny2D.cpp` passes the MinGW syntax check (D3D11, Debug, events off and on); `main.cpp` shows only the known MinGW header gaps. Math checked numerically on Linux. `circle`, `line` and `box` shaders pass `glslangValidator` (not `fxc`). `premake5 vs2022` generates the project. Check on Windows: the shaders build, the scene draws with `OrbitCamera` / `FlyCamera` (Tab, F, mouse drag), resize, F11, and exit shows no device leak message.

The user reports that everything through patch 53 is all good on Windows.

Patch 53: MinGW syntax check of `Core.cpp` and `WindowsPlatform.cpp` (D3D11, Debug), events off and on, has no errors; example checks give the same result as before. Applies cleanly on top of 52. Not linked, run or built with MSVC.

Patch 52: `FeatureTest` gives the same MinGW syntax check result as before (only the D3D11 header gaps). Applies cleanly on top of 51. The new tests have not been run; MSVC not tried. A few error lines in the log are expected from the tests that must fail (copy without overwrite, reading a missing file).

Patch 51: MinGW syntax check of `Core.cpp` and `WindowsPlatform.cpp` (D3D11, Debug), events off and on, has no errors; example checks give the same result as before. Applies cleanly on top of 50. Not linked, run or built with MSVC. Check on Windows with `Triangle`: the tool window draws and resizes, stays live when only the main window is minimized, pauses when both are, can be reopened, and exit shows no device leak message.

The user reports that patch 50 works on Windows: the `Triangle` tool window checks and events are all fine.

Patch 50: MinGW syntax check of `Core.cpp`, `WindowsPlatform.cpp` (D3D11, Debug, events off and on) has no errors; example checks give the same result as before. Applies cleanly on top of 49. Not linked, run or built with MSVC. Check on Windows with `Triangle`: F2 opens and closes the tool window, its X button closes only it, keys and mouse follow focus, F3 and F11 work in both, and closing the main window with the tool open exits with no device leak message.

The user reports that patch 48 is all good.

Patch 49: MinGW syntax check of `Core.cpp` and `WindowsPlatform.cpp` (D3D11, Debug), events off and on, has no errors. Example checks match patch 48. Applies cleanly on top of 48. Not linked, run or built with MSVC. Check on Windows: input and cursor lock in the examples; with a second window, keys and mouse position follow focus.

Patch 48: MinGW syntax check of `Core.cpp` and `WindowsPlatform.cpp` (D3D11, Debug), events off and on, has no errors before and after (`-fpermissive`, warnings off). `premake5 amalgamate` runs and all example `main.cpp` files give the same result before and after (only MinGW D3D11 header gaps). Applies cleanly on top of 47. Not linked, run or built with MSVC. Check on Windows: `Triangle` and `SpinningCube` title updates and F11, pause on minimize, a file dialog, and controller events.

The user reports that patch 47 compiles and runs.

Patch 47: `premake5 --os=windows vs2022` gives the four configurations with the expected defines. The examples, engine files and `core.cpp` / `platform-windows.cpp` pass the same MinGW syntax check in all four (only the old header gaps and function pointer conversion). `ASSERT` with a message was run on Linux in all four configurations. The D3D11 files with MinGW errors are `d3d11-constants.cpp` and `d3d11-device.cpp`. The D3D12 and Vulkan files were renamed but not compiled. Applies cleanly on top of 46. Not linked or run on Windows, not built with MSVC, Tracy not tested.

Patch 46: a test of the moved functions (paths, `find`, hashing, `PCG32`, `formatString`) gives identical output before and after on Linux with AddressSanitizer and UBSan. `core.cpp` compiles with MinGW with and without `CORE_NO_CRT`. Engine and example MinGW syntax checks match. Applies cleanly on top of 45. Not linked for Windows, run there or built with MSVC.

The user reports that patch 45 is all good.

Patch 45: MinGW syntax checks of `Core.cpp`, `WindowsPlatform.cpp` and the three examples give the same result before and after. Applies cleanly on top of 44. Not linked, run or built with MSVC.

The user reports that patch 44 is all good.

Patch 44: MinGW syntax check of `Core.cpp` and `WindowsPlatform.cpp` (D3D11), with events and `CORE_DEBUG` off and on, gives the same result before and after. `Triangle`, `FeatureTest` and `SpinningCube` against a newly generated `engine.h`, with message boxes off and on, also match. Applies cleanly on top of 43. Vulkan and Linux files were not compiled. Not linked, run or built with MSVC.

The user said patch 43 is all good.

Patch 43: MinGW syntax check of `Core.cpp` and `WindowsPlatform.cpp` (D3D11), with events and `CORE_DEBUG` off and on, gives the same result before and after. `premake5 amalgamate` runs, and `Triangle`, `FeatureTest` and `SpinningCube` give the same MinGW syntax check result against the new `engine.h` (only MinGW header gaps and the old function pointer conversion). Applies cleanly on top of 42. The Vulkan and Linux files were not compiled. Not linked, run or built with MSVC.

The user reports that everything through patch 42 builds and runs.

Patch 42: MinGW syntax check of `Core.cpp` and `WindowsPlatform.cpp` (D3D11) gives the same result before and after, with events and `CORE_DEBUG` off and on. The image API, Vulkan and Linux code were not compiled. `engine.h` not regenerated; not linked, run or built with MSVC. Applies cleanly on top of 41.

Patch 41: applies cleanly on top of 1-40. MinGW syntax check passed earlier for the same code; not linked, run or built with MSVC. Check on Windows: run `premake5 amalgamate`, then confirm the image is not stretched during resize.

Patch 40: the examples and a test layer with `ENABLE_WINDOW_EVENTS` pass a MinGW syntax check (only the MinGW header gaps and one MinGW-only function pointer conversion). Not linked, run or built with MSVC. Run `Triangle` on Windows and confirm each event is logged.

The user reports that everything through patch 38 is all good.

Patch 39: `premake5 amalgamate` runs. `Triangle`, `FeatureTest` and `SpinningCube` pass a MinGW syntax check against the new `engine.h`, with events and `CORE_DEBUG` off and on; the only errors are five D3D11 symbols missing from MinGW headers, in `nvrhi.h`. Not linked, run or built with MSVC. `LinuxPlatform.cpp` and Vulkan were not compiled. Check on Windows: the three examples, and controller events with `ENABLE_WINDOW_EVENTS` and `setJoystickCallback` on.

The user reports that everything through patch 35 builds and runs, and that patch 36 is all good.

Patch 38: the first version crashed `SpinningCube` in `setGraphicsState` (a local `pso` hid the layer member); fixed in the current file, not yet run. Triangle, SpinningCube and FeatureTest compile with MinGW with and without `CORE_NO_CRT`, and link with the C runtime (MinGW header gaps worked around). Not run, not built with MSVC. `FeatureTest` writes its results to the log and shows an error or info box. Check on Windows: the cube spins, resizes and toggles with F11; `FeatureTest` passes all checks, including the D3D11 leak check.

Patch 37: `LinuxPlatform.cpp` GCC syntax check run before and after. `WindowsPlatform.cpp` MinGW syntax check gives the same result before and after, with events and `CORE_DEBUG` off and on. `engine.h` not regenerated; not linked, run or built with MSVC. Check on Windows: changing several hundred files at once gives `Overflow`, and later changes still call back.

Patch 36: `WindowsPlatform.cpp` MinGW syntax check gives the same result before and after, with events and `CORE_DEBUG` off and on. `engine.h` not regenerated; not linked, run or built with MSVC. Check on Windows: `Start` then immediately `Stop` on a quiet directory returns; file changes still call back; `Start` works again after `Stop`.

Patch 35: the `engine.h` Triangle compiles with MinGW with and without `CORE_NO_CRT`. A small file using the new `Core.h` Vulkan members passes a GCC syntax check with `NVRHI_HAS_VULKAN=1`. `LinuxPlatform.cpp` gives the same GCC result before and after. `VulkanDeviceManager.cpp` was not compiled. Not built with MSVC.

Patch 34: the `engine.h` Triangle compiles with MinGW with `CORE_NO_CRT`. Not built with MSVC.

Patch 33: the `engine.h` Triangle compiles with MinGW with and without `CORE_NO_CRT`, and with events and `CORE_DEBUG` on. `LinuxPlatform.cpp` gives the same GCC result before and after. The Vulkan file was not compiled. Not built with MSVC.

The user reports that patch 32 builds and runs with `NoCRT` both `true` and `false`. Which configurations and features were exercised was not said. This replaces the "not built with MSVC" note for patch 32 below.

The user reports that the code through patch 31 compiles and runs well with the C runtime.

Patch 32: the `engine.h` Triangle compiles with MinGW with and without `CORE_NO_CRT` (MinGW header gaps worked around with defines and `-fpermissive`). With `CORE_NO_CRT`, no `atexit`, `wcs*` or TLS symbols are left unresolved. `ShaderBlob.h` find and message functions ran on Linux under AddressSanitizer (UBSan reports the old unaligned header reads). Not linked, run or built with MSVC, so MSVC-only symbols may still be missing.

The user reports that the code through patch 25 compiles and runs well on Windows. Which features were exercised was not said.

Patch 26: MinGW and Linux syntax checks give the same result before and after. `PCG32` output matches `pcg-c-basic` for 1000 seeds, and the `Random` ranges were tested, both under AddressSanitizer and UBSan. `OS::FillRandom` has not run. Not built with MSVC. The patch applies cleanly on top of 25.

Patch 27: MinGW and Linux syntax checks give the same result before and after, also on the generated `nvrhi.h` and `engine.h`. `platform-windows.cpp` compiles with MinGW with and without `CORE_NO_CRT`. `Thread` and `FileWatcher` have not run. Not built with MSVC. The patch applies cleanly on top of 26.

Patch 28: MinGW and Linux syntax checks give the same result before and after, also on the generated single headers. `Examples/Triangle` and the changed templates pass a MinGW syntax check. The Vulkan include additions were not compiled. Not linked, run or built with MSVC. The patch applies cleanly on top of 27.

Patch 29: `Core.cpp` passes a MinGW syntax check with the image API on, against current `stb` sources. The dialog code passes it as part of `WindowsPlatform.cpp`. Other checks give the same result as before. Nothing was linked or run. The patch applies cleanly on top of 28.

Patch 30: MinGW and Linux syntax checks give the same result before and after, also on the generated single headers. A file using the `Math` functions passes a syntax check, and `core.cpp` compiles with and without `CORE_NO_CRT`. Not linked, run or built with MSVC. The patch applies cleanly on top of 29.

Patch 31: the new `atan2f` was compared with glibc on about 40 million input pairs; the largest difference was 1 ulp. MinGW and Linux syntax checks give the same result before and after. `core.cpp` compiles with and without `CORE_NO_CRT`. MSVC warned C4163 that `fabsf` is not an intrinsic, so it was removed from `#pragma function`. The fix has not been rebuilt with MSVC. The patch applies cleanly on top of 30.

Patch 25: MinGW syntax check of `Core.cpp` and `WindowsPlatform.cpp` as for patch 24, same result before and after. `LinuxPlatform.cpp` GCC syntax check has one error before and after (`FileWatcher::Start` declaration mismatch). The Linux clock, sleep and local time code ran under AddressSanitizer and UBSan. The Windows time code has not run. The patch applies cleanly on top of 24.

Patch 24: MinGW syntax check of `Core.cpp` and `WindowsPlatform.cpp` (D3D11), with events and `CORE_DEBUG` both off and both on. Same result before and after: the only error is the old function pointer to `void*` one. Not linked or run. The Vulkan edits were not compiled. The patch applies cleanly on top of 14-23.

Patch 17: `Core.cpp` passes a MinGW syntax check with events and `CORE_DEBUG` off and on; `WindowsPlatform.cpp` has the same one older error before and after. The triangle links from `engine.h` with MinGW (placeholder shaders, stubs for two missing SDK symbols). `ENABLE_JOPES` was not checked (no Taskflow headers).

- `Core.cpp`: GCC syntax check on Linux against the `r2` headers. The remaining errors are the custom GLFW symbols, `std::println`, `std::chrono::zoned_time`, and a qualified name on `FileSystem::ReadTextFile`. These can hide later errors.
- D3D11 section of `WindowsPlatform.cpp`: MinGW syntax check passed. The rest of that file wasn't compiled.
- `Array::insert` / `erase`: run under AddressSanitizer and UBSan.
- Image and file dialog code: syntax checked only, never linked or run.

Since patch 13:
- `Core.cpp`: the only errors left in all four configurations are the custom GLFW symbols.
- File, log and shared library code ran on Linux under AddressSanitizer and UBSan (`fs_test.cpp`; `gen.py linux fs_common.cpp` extracts the sections from `Core.cpp`).
- The Windows file code compiles and links into the same test with MinGW but **has never run**. Wine did not work in the sandbox. Run `fs_test.cpp` on Windows first.

Since patch 10:
- `%f`: matches `snprintf` in about 1.2 million cases under sanitizers (`formatfloat_test.cpp`).
- Path helpers: match `std::filesystem` on random paths; Windows rules checked with fixed cases (`path_test.cpp`).
- Log formats: GCC `-Wformat` is clean on the compiled parts. D3D12, Vulkan and other disabled blocks were not format checked.

Since patch 7:
- `StringView`: tested under AddressSanitizer and UBSan (`stringview_test.cpp`, not part of the patches).
- `Core.cpp`: same errors before and after patches 5 to 7, with no flags, `ENABLE_WINDOW_EVENTS`, `ENABLE_JOPES` and `CORE_DEBUG`.
- `WindowsPlatform.cpp` (D3D11 build): MinGW syntax check of the whole file leaves one error, a function pointer to `void*` conversion, the same before and after.
- `LinuxPlatform.cpp`: GCC syntax check passed. Not linked.
- NVRHI `common` and `d3d11`: same MinGW errors before and after (missing SDK symbols in MinGW headers).

Check on MSVC: window opens, resizes and closes; shutdown with a module loaded.

To repeat the `Core.cpp` check: copy `Core.h` and `Base.h` into a temp `Core/` folder, then run `g++ -std=c++23 -fsyntax-only` on `Core.cpp` with `-DLOG_LEVEL=1 -DGLFW_INCLUDE_NONE -DNVRHI_HAS_D3D11`, and include paths for the temp folder, `nvrhi/include`, GLFW and ShaderMake. Compare errors before and after each change, with `ENABLE_WINDOW_EVENTS` and `ENABLE_JOPES` both off and on.

## 9. NVRHI restyle background (historical, from `NVRHI-progress.md`)

> Note: These notes are from the earlier NVRHI restyle before the engine port renamed macros (e.g. `CORE_ASSERT` is now `ASSERT`, `CORE_NO_CRT` is now `NO_CRT`).

**Base:** NVIDIA-RTX/NVRHI commit `bf0bbd9b666a7297492beb1999a4ddc0dfded143`, the last commit that still has the DX11 backend (upstream removed it in `9b1d021`).
**Goal:** A DX11-first RHI based on nvrhi: no std, API kept compatible with DX12/Vulkan for later, smallest possible Release exe, shipped as a single header.

### What the NVRHI restyle did
- **std removed** from the common layer and the D3D11 backend. `core.h` has its own containers (`Array`, `StaticArray`, `HashMap`, `Pair`), `String` and `formatString`, atomics and `Mutex`, all with no namespace.
- **Own types and assert:** `int32`/`uint32`/`uint64`... instead of `<stdint.h>`, and `ASSERT` (originally `CORE_ASSERT`). `core.h` includes only `<stdarg.h>`, `<initializer_list>` and `<string.h>` (CRT mode).
- **`core.cpp`:** global `new`/`delete`, and in no-CRT mode `memcpy`/`memset`/`strlen`... and `floorf`/`ceilf`/`sqrtf`/`sinf`/`cosf`/`tanf` (later plus `atan2f`, `fabsf`, `expf`).
- **`platform-windows.cpp`:** heap allocator, `WinMainCRTStartup` entry point, compiler hooks (`_fltused`, `_purecall`).
- **Config macros:** `NO_CRT` (originally `CORE_NO_CRT`), `CORE_NO_GLOBAL_NEW`, `CORE_NO_ENTRY`.
- **Removed:** Aftermath, `containers.h`, CMake, `tests/` and the GitHub workflows.
- **Other fixes:** nvrhi no longer calls libm (`floorToInt`/`ceilToInt`). `checked_cast` only uses `dynamic_cast` when RTTI is on.
- **D3D11 backend files** stay split by object type. `core.h`, `core.cpp` and `platform-windows.cpp` are grouped with banner comments.
- **Free-function API:** converted the API to free functions.
- **No CRT in Debug and Release:** removed the `NDEBUG` requirement. Asserts now print to the Visual Studio Output window and break.
- **`premake5.lua`:** `NoCRT = true/false` switches the CRT off or on. Upgraded to C++20.
- **Builder pattern removed:** fields are assigned directly or with `= {}`. 18 methods that do extra work remain, all `void`, so nothing chains.
- **Examples:** `Triangle`, `SpinningCube`, and `FeatureTest` updated to the new style.
- **Plain structs:** OOP removed from `nvrhi.h`, `d3d11.h`, and `src/d3d11/` (`IResource`, `RefCounter`, `IMessageCallback`, virtuals, access specifiers).
- **Ref counting & bindings:** opaque structs with free `AddRef`/`Release`, `ComPtr` for COM, `MessageCallback` struct, `BindingSetItem` releases by type.

### Original build & test notes
- **Release flags:** size optimization, `NDEBUG`, `NO_CRT`, `/NODEFAULTLIB:libcmt.lib /NODEFAULTLIB:msvcrt.lib`, `/Gs1048576` plus a fully committed 1 MB stack, `/Zc:threadSafeInit-`, no `/GL`, RTTI and exceptions off.
- **Earlier tests:** 3.2M-case `formatString` check against `snprintf`, mem/str functions against libc, math against libm (within 1 ULP), containers under ASan/UBSan/TSan, and `new`/`delete`.
