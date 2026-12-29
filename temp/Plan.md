# Plan: arena allocation in NVRHI and the engine

Written 29 December 2026 against `https://github.com/johmani/nvrhi`, branch `r3`, commit `d070ab2`. Line numbers below are from that commit and will drift.

## 0. Start here (for a person or an agent)

1. Read `temp/ENGINE-PORT-HANDOFF.md` completely. Its code style and working rules still apply.
2. Read sections 1 to 4 of this file.
3. Take the first step in section 5 whose status is not `done`. Do **one step only**.
4. Deliver it as one patch on top of `r3`, containing the code, the updated handoff and this file's status table.
5. Do not start the next step until the user has built and run the current one on Windows.

```sh
git clone -b r3 https://github.com/johmani/nvrhi.git && cd nvrhi
```

While fixing one problem, keep the same patch number. Increment only when the step is done.

### Status

| Step | Content | Status |
|---|---|---|
| 55 | Arena, scratch, `Slice` | done |
| 56 | `Stack`, `Queue` | delivered, waiting for Windows build |
| 57 | `HashMap` to `Map` | not started |
| 58 | Engine string APIs to arenas | not started |
| 59 | Engine-owned strings and lifetimes | not started |
| 60 | NVRHI strings; resources copy their desc | not started |
| 61 | Engine arrays | not started |
| 62 | NVRHI arrays and desc slices | not started |
| 63 | Remove `String`, `HeapArray` | not started |

## 1. Goal and decisions

`include/nvrhi/common/core.h` is a **general base library for any project**. Nothing in it may depend on NVRHI or the engine. It gets an arena allocator and arena-backed containers. NVRHI and the engine are converted one container kind at a time. This is a fresh project, so APIs may change now; they get locked afterwards.

### Decided by the user

- Stay close to raddebugger's arena (`src/base/base_arena.h` / `.c`, checked at commit `d33d0a4`).
- C-style C++. No `std`, no CRT requirement (`NoCRT = true` must keep building).
- New API goes in `core.h`, `core.cpp` and `platform-windows.cpp`. One kind per step.
- Arena types carry the `Arena` name (`ArenaTemp`, `ArenaScope`).
- `template <...>` goes on its own line, above what it applies to.
- Arenas keep `name`, `file` and `line` in every configuration, including `Dist`, as raddebugger does.

### Proposed, not confirmed (use the default unless the user says otherwise)

| Question | Default | Ask before |
|---|---|---|
| `Stack` / `Queue` as templates, or raddebugger's `SLLStackPush` / `SLLQueuePush` macros | templates (Appendix) | step 56 |
| NVRHI descs stop owning memory (`StringView`, `Slice`) | yes | **step 60, wait for an answer** |
| `ArenaScope` (destructor) as well as manual `ArenaTempEnd` | keep both | step 55 |
| App-settable handler for allocation failure | not added | step 55 |
| Free list of popped blocks (`ARENA_FREE_LIST`) | off, as raddebugger | |
| `FixedMap`, growing `Array` in place | not added | |

## 2. How the arena works

An arena reserves a large address range, commits it in steps and allocates by moving a position forward. Moving the position back frees everything after it.

```
block: [header 128 B][used......][committed, free][reserved only....]
                                 ^pos             ^committed        ^reserved
```

- Defaults: 64 MB reserve, 64 KB commit.
- A full block chains a new one. `ArenaFlag_NoChain` forbids that.
- A caller-owned buffer can back an arena. It never chains and is never freed by the arena.
- Two scratch arenas per thread (per **fiber** on Windows), chosen by a conflict list.
- A failed allocation ends the program in every configuration, including `Dist`.

## 3. Rules for all code

- **Lifetime:** a pointer or view is valid until its arena is popped below it or released. Nothing checks this for you.
- **Ownership of results:** a function returning variable-size data takes `Arena*` as its first parameter. This replaces the handoff's rule that such functions fill a container passed as an out-parameter; update handoff section 4 in step 58.
- **Conflicts:** if a function takes a result arena and needs scratch, call `ScratchBegin(arena)`. With several caller arenas, pass all of them.
- **No destructors, no constructors:** `PushArray` rejects types with destructors. Memory is zeroed and default member values are not applied.
- **Zero means empty:** a zeroed container is empty. Containers also default their members to zero, because a member of a heap object is not zeroed by itself.
- **One arena per container.** Do not end an `ArenaTemp` on that arena if the container grew since it began.
- **Contiguity:** two pushes are not guaranteed to be neighbours, because a new block can start between them.
- **Threads:** an arena is not thread safe.
- **Arena names:** the arena stores the `name` pointer without copying the text. Pass a literal, or memory that lives at least as long as the arena.
- **Objects that die one at a time** (GPU resources) stay on the heap with reference counting.
- **A container owned by such an object cannot use a long-lived arena.** Its memory would stay after the object dies.
- **Strings:** every pushed string is followed by a zero. An arbitrary `StringView` is not.

## 4. Inventory at `d070ab2`

`Embeded/`, `core.h` and `core.cpp` are excluded.

| Type | Where (line numbers) |
|---|---|
| `Stack` | `Engine/Core.h` 920, 926 |
| `Queue` | `Engine/Core.h` 915 |
| `HashMap` | `Engine/Core.h` 906; `resourcebindingmap.h` 58; `d3d11-backend.h` 177-180, 208, 209, 266, 426-428; `state-tracking.h` 120, 121 |
| `String` | `Engine/Core.h` (33 lines), `Core.cpp` (23), `WindowsPlatform.cpp` (39), `LinuxPlatform.cpp` (20), `VulkanDeviceManager.cpp` (12), `EntryPoint.h` 26, 30, 70; `nvrhi.h` 296, 481, 675, 703, 822, 828, 829, 1288, 1536, 2505, 2512, 2555; `utils.h` 97-105; `utils.cpp`; `d3d11-backend.h` 145; `d3d11-device.cpp` 31; `d3d11-resource-bindings.cpp` 228; `state-tracking.*`; `FeatureTest` (15), `SpinningCube` 334, `Triangle` 172 |
| `Array` | `Engine/Core.h` (22 lines), `Core.cpp` (15), `WindowsPlatform.cpp` (44), `LinuxPlatform.cpp` 167, `VulkanDeviceManager.cpp` (8), `EntryPoint.h` 26, 29; `nvrhi.h` 1294, 1534, 1818, 2184, 2522, 2523, 2672; `utils.h` 120; `utils.cpp` 76; `d3d11-backend.h` 224, 264, 351; `d3d11-shader.cpp` 48-212; `state-tracking.h`; `FeatureTest` 467 |

`String`, `Array` and `HashMap` are also used by `src/d3d12` and `src/vulkan`, which are on the old API and do not build.

## 5. Steps

Every step ends with the checks in section 6.

### Step 55: arena, scratch, Slice

Changes only `core.h`, `core.cpp`, `platform-windows.cpp`, `FeatureTest` and one trial function.

Take the arena code from the Appendix. It already uses only `core.h` types, so **add no `#include` for it**: no `<stddef.h>`, `<stdint.h>`, `<assert.h>` or any other CRT header. Drop the `#pragma once` lines when pasting.

The platform file must provide what `arena.h` declares at its end:

| Function | Windows |
|---|---|
| `ReserveMemory` | `VirtualAlloc(nullptr, size, MEM_RESERVE, PAGE_READWRITE)` |
| `CommitMemory` | `VirtualAlloc(memory, size, MEM_COMMIT, PAGE_READWRITE) != nullptr` |
| `ReleaseMemory` | `VirtualFree(memory, 0, MEM_RELEASE)` |
| `ScratchSlots` | one `FlsAlloc` slot holding both arena pointers; its callback releases them |
| `ArenaFatal` | write like `coreAssertFail` (no `formatString`, `OutputDebugStringA`), then `DEBUGBREAK()` and `ExitProcess`. Must work in `Dist` |

Placement in `core.h`: after `memAlloc` / `PlacementTag`, with the other declarations; bodies in `core.cpp`. Templates stay in the header.

Allocate the FLS slot in a namespace-scope static initializer, not a function-local static: the build uses `/Zc:threadSafeInit-`. Do not use scratch from a global constructor.

Trial use: add `PushWide(Arena*, StringView)` in `WindowsPlatform.cpp` and use it with scratch in `ListDirectory` only.

```cpp
ArenaScope scratch(ScratchBegin());
const wchar_t* wide = PushWide(scratch, pattern);
```

Do not add `ChunkList` until a step uses it.

**Tests (`FeatureTest`):** zeroed and aligned pushes; more than one block; one push larger than a block; position restored after `ArenaTemp` and `ArenaScope`; scratch differs from its conflict; caller-owned buffer; `PushSlice`; different scratch arenas on a second `Thread`.

**Done when:** all pass with `NoCRT` true and false, and exit shows no leak report.

### Step 56: Stack and Queue

The only users are in the engine, so replace the old templates in the same step. No rename is needed.

- Add `Stack<T>`, `Queue<T>`, `ListNode<T>` from `containers.h` (Appendix). Delete the old `Stack` and `Queue`.
- Add `Arena* permanentArena` to `ApplicationContext`. Release it last in the destructor.
- Profiler scope stacks (`CPUMarker`, `GPUMarker` are plain data) use `permanentArena`.
- `mainThreadQueue` gets its own `jobArena`, touched only while `mainThreadQueueMutex` is held.
- New calls: `StackPush(arena, stack, value)`, `bool StackPop(stack, out)`, `QueuePush`, `QueuePop`.

**Tests:** order of push and pop, reuse of popped nodes, and a main-thread job that submits another job (deadlocked once, step 19). `FeatureTest` never enters the run loop, so test the job queue in `Triangle`.

**Done when:** profiler scopes balance and jobs run in order.

### Step 57: HashMap to Map

- Add `Map<K, V>` from `containers.h`. It needs `hashValue(key)` and `==`; `core.h` already has `hashValue`. Put `Map` after it. `Map` picks slots from the low bits, so check the hash is well mixed for integers and pointers.
- **Modules:** `Map<ModuleHandle, ModuleData*>` in `permanentArena`. Loops become `MapEach`. Do not add or remove during `MapEach`; collect first. Unload order already comes from `loadOrder`, so iteration order does not matter.
- **D3D11 state caches** (`m_BlendStates`, `m_DepthStencilStates`, `m_RasterizerStates`): `Map<size_t, ID3D11...*>` in a device arena. `Map` rejects `ComPtr`, so store raw pointers and `Release` each in the device destructor. `map[key]` becomes `MapFind` then `MapSet`.
- **Texture and buffer view caches** (lines 177-180, 208, 209): **do not use `Map`.** They belong to resources that die one at a time. Use a linked list of nodes from `memAlloc`; the resource destructor releases the views and frees the nodes. Update `resourcebindingmap.h` to match.
- `elementStrides`: binding slots are bounded, so use `StaticArray<uint32, c_MaxVertexAttributes>` (0 means unset).
- `state-tracking.h/.cpp` is compiled into `nvrhi.h` but only D3D12 and Vulkan use it. Remove both from `ImplFiles` in `premake5.lua`. Keep the files.
- Delete `HashMap`.

**Tests:** find, set, overwrite, remove, reuse, growth past 16 slots, `MapEach` count. Load and unload a module; this has never been run.

**Done when:** tests pass, all examples draw, and the D3D11 leak check is clean.

### Step 58: engine string APIs

Add `PushString`, `PushFormat` (move `formatString`'s internals to write into an arena), `PushPathJoin` (from `pathJoin`), `PushUtf8`. Add `ChunkList<T>` for results of unknown length.

| Now | After |
|---|---|
| `bool ReadTextFile(path, String&)` | `bool ReadTextFile(Arena*, path, StringView&)` |
| `bool ReadBinaryFile(path, Array<uint8>&)` | `bool ReadBinaryFile(Arena*, path, Slice<uint8>&)` |
| `bool ListDirectory(path, Array<String>&)` | `bool ListDirectory(Arena*, path, Slice<StringView>&)` |
| `String ExecutablePath()` | `StringView ExecutablePath(Arena*)` |
| `String GetAppDataPath(name, type)` | `StringView GetAppDataPath(Arena*, name, type)` |
| `bool GetExecutableVersion(file, String&)` | `bool GetExecutableVersion(Arena*, file, StringView&)` |
| `OpenFile`, `SaveFile`, `SelectFolder` | take `Arena*`, fill `StringView&` |
| `String QuerySystemFontFamilyName()` | `StringView QuerySystemFontFamilyName(Arena*)` |
| `void GetCommandLineUtf8(Array<String>&)` | `Slice<StringView> GetCommandLineUtf8(Arena*)` |
| `HttpGet(..., String& body, ...)` | takes `Arena*`, fills `StringView&` |
| `SharedLib::GetError()` | takes `Arena*`, returns `StringView` |

Convert the engine's `formatString` calls to `PushFormat` (`Base.h` 2, `Core.cpp` 5, `WindowsPlatform.cpp` 3), the engine's `pathJoin` calls to `PushPathJoin`, and the `String` and `formatString` uses in `FeatureTest`, `SpinningCube` and `Triangle`.

Replace `ToWide`, `ToUtf8` and `Widen` with `PushWide` / `PushUtf8`. Replace old signatures; do not keep both. Update `LinuxPlatform.cpp` too (GCC syntax check). `EntryPoint.h` keeps `argv` in an arena that lives as long as `main`.

**Tests:** the existing file and path tests in `TestEngine`, including non-ASCII names; an empty drive root; a path longer than 260 characters.

### Step 59: engine-owned strings and lifetimes

| Arena | Owner | Released or cleared |
|---|---|---|
| permanent (added in step 56) | `ApplicationContext` | shutdown |
| job (added in step 56) | main-thread queue | shutdown |
| frame | `ApplicationContext` | start of each frame |
| window | each `Window` | `DestroyWindow` |
| module | each `ModuleData` | unload, after its layers are deleted |

- `WindowDesc::title`, `iconFilePath`: `StringView`, copied by `InitWindow`. `SetWindowTitle` writes a fixed buffer, because repeated pushes would grow the arena.
- `ApplicationDesc::workingDirectory`, `logFile`, adapter names, `ModuleData::name`: `StringView` copied into the owning arena.
- `FileWatcher::target`: fixed path buffer. The callback's path is valid only during the callback.
- Do not open or close windows from an event callback (existing rule).

**Tests:** reopen the tool window in `Triangle` many times; load and unload a module many times; arena positions must not keep growing.

### Step 60: NVRHI strings (needs the user's answer on descs)

`debugName`, `entryName`, `exportName` and attribute / semantic `name` fields become `StringView`. The memory behind a desc only has to live during the create call. Each D3D11 resource copies what it keeps into **its own single heap block**:

```
[ resource struct | "debugName\0" | "entryName\0" | bytecode ]
```

`memAlloc` the total size, construct with `PlacementTag`, point the stored desc at the copies. `getDesc()` views stay valid while the resource is held. No arena owns this.

Convert the NVRHI `formatString` calls to `PushFormat` with scratch: `utils.cpp` (11), `d3d11-texture.cpp` (11), `d3d11-buffer.cpp` (4), `d3d11-graphics.cpp` (3), `d3d11-device.cpp` (2), `d3d11-shader.cpp` (2), `d3d11-queries.cpp` (1). Without this, step 63 cannot delete `String`.

`utils` `Generate*DebugName` take `Arena*` and return `StringView`. `Context::error` takes `StringView`. A desc string from a caller may not be zero-terminated, so print with `%.*s`.

**Done when:** all examples draw, debug names appear in a graphics debugger, leak check clean.

### Step 61: engine arrays

First rename the old `Array` to `HeapArray` everywhere (mechanical, its own commit). Then add the new `Array<T>` and convert the engine. The new one rejects types with destructors:

| Member | Becomes |
|---|---|
| `swapChainFramebuffers` (holds handles) | `StaticArray` with a count, sized for the most back buffers allowed |
| `gpuProfilerRecords` (holds `TimerQueryHandle`) | `StaticArray` with a count |
| `cpuProfilerRecords`, `layers`, `windows`, `managers` | `Array` in `permanentArena`; add insert and erase for layers |
| `EnumerateAdapters(Array<AdapterInfo>&)` | `EnumerateAdapters(Arena*, Slice<AdapterInfo>&)` |
| `CreateStaticShader(..., const Array<ShaderMacro>*, ...)` | `Slice<ShaderMacro>` |
| Vulkan members in `Core.h` | change the declarations; bodies wait for the Vulkan port |

### Step 62: NVRHI arrays and desc slices

- `BindingLayoutDesc::bindings`, `BindingSetDesc::bindings`, `rt::PipelineDesc::shaders` / `hitGroups`, `bottomLevelGeometries`, `counts`: `Slice<T>`. Remove `addBottomLevelGeometry`.
- `matMulFormats` is an output: the query takes an `Arena*`.
- Resources copy these arrays into their block. Keep the explicit reference add and release for binding sets.
- `Slice` needs `==` and hashing where descs are compared or hashed.
- `bytecode`, `attributes`, `resources` move into the resource block. NVAPI semantic arrays use scratch.
- `utils.cpp` `convertSetToLayout` builds in scratch. `utils.h` `m_Allocated` uses `memAlloc`.
- Update every example that builds these descs, including `Tiny2D` and `DeferredRenderer`.

Callers change like this. A temporary braced list does not compile, which prevents dangling:

```cpp
nvrhi::BindingSetItem items[] = { nvrhi::BindingSetItem::ConstantBuffer(0, buffer) };
nvrhi::BindingSetDesc desc = { .bindings = items };
```

### Step 63: cleanup

Delete `String`, `formatString`, `pathJoin` and `HeapArray` once nothing that builds uses them. `StaticArray`, `Pair` and `StringView` stay. Record in the handoff that D3D12 and Vulkan must be converted when ported.

## 6. Checks for every step

In a sandbox (state exactly which were run):

1. New `core.h` code: build and run tests on Linux with `-std=c++20 -Wall -Wextra -fsanitize=address,undefined`. The platform file is Windows only, so write a temporary stand-in for the test and do not commit it.
2. MinGW syntax check of `Core.cpp`, `WindowsPlatform.cpp` and the examples, compared before and after. The handoff describes the known header gaps.
3. `premake5 amalgamate` regenerates `nvrhi.h` and `engine.h`.
4. The patch applies cleanly on the stated base.

On Windows, by the user:

1. `premake5 amalgamate`, then `premake5 vs2022`.
2. MSVC `Debug` and `Dist`, with `NoCRT = true` and `false`.
3. `FeatureTest` passes (exit code is the failure count; `-quiet` skips the message box).
4. `Triangle`, `SpinningCube`, `Tiny2D` and `DeferredRenderer` draw, resize and exit with no device leak message.

Never report a check as passed if it was not run.

## Appendix: source

No CRT headers. `memset`, the integer types and `ASSERT` come from `core.h`. Tested on Linux with g++ 13 (AddressSanitizer, UBSan, optimised) using a small test-only stand-in for `core.h` and the platform file. **Not compiled with MSVC, against the real `core.h` or on Windows.** Add only the parts the current step needs.

The `__has_trivial_destructor` branch is for GCC before 14. `__asan_*` is declared by hand so that no sanitizer header is needed.

### arena.h

```cpp
#pragma once
// Goes into core.h, after memAlloc / PlacementTag. Uses only core.h types and ASSERT.

constexpr size_t c_ArenaHeaderSize = 128;
#if defined(__EMSCRIPTEN__)
constexpr size_t c_ArenaReserveSize = 256 * 1024;
#else
constexpr size_t c_ArenaReserveSize = 64 * 1024 * 1024;
#endif
constexpr size_t c_ArenaCommitSize = 64 * 1024;

enum ArenaFlags { ArenaFlag_None = 0, ArenaFlag_NoChain = 1 << 0, ArenaFlag_Backing = 1 << 1 };

struct ArenaDesc
{
    size_t reserveSize = c_ArenaReserveSize;
    size_t commitSize = c_ArenaCommitSize;
    uint32 flags = ArenaFlag_None;
    const char* name = nullptr;
    void* backingBuffer = nullptr; // caller memory of reserveSize bytes; the arena never chains or frees it
};

struct Arena
{
    Arena* prev;        // previous block in the chain
    Arena* current;     // block being pushed to (valid on the first block)
#if ARENA_FREE_LIST
    Arena* freeLast;    // popped blocks kept for reuse (valid on the first block)
#endif
    uint32 flags;
    size_t commitSize;
    size_t reserveSize;
    size_t basePos;
    size_t pos;
    size_t committed;
    size_t reserved;
    const char* name;
    const char* file;   // where the arena was created
    int line;
};
static_assert(sizeof(Arena) <= c_ArenaHeaderSize, "arena header is too big");

struct ArenaTemp { Arena* arena; size_t pos; };

Arena* ArenaAlloc(const ArenaDesc& desc = {}, const char* file = __builtin_FILE(), int line = __builtin_LINE());
void   ArenaRelease(Arena* arena);
void*  ArenaPush(Arena* arena, size_t size, size_t align, bool zero = true);
size_t ArenaPos(Arena* arena);
void   ArenaPopTo(Arena* arena, size_t pos);
void   ArenaPop(Arena* arena, size_t amount);
void   ArenaClear(Arena* arena);
ArenaTemp   ArenaTempBegin(Arena* arena);
void   ArenaTempEnd(ArenaTemp temp);
ArenaTemp   ScratchBegin(Arena* const* conflicts = nullptr, size_t count = 0);
inline ArenaTemp ScratchBegin(Arena* conflict) { return ScratchBegin(&conflict, 1); }

// GCC before 14 has no __is_trivially_destructible
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ < 14
#define IS_TRIVIALLY_DESTRUCTIBLE(T) __has_trivial_destructor(T)
#else
#define IS_TRIVIALLY_DESTRUCTIBLE(T) __is_trivially_destructible(T)
#endif

template <class T>
T* PushArray(Arena* arena, size_t count)
{
    static_assert(IS_TRIVIALLY_DESTRUCTIBLE(T), "arenas never run destructors");
    size_t align = alignof(T) > 8 ? alignof(T) : 8;
    size_t size = count <= (size_t)-1 / sizeof(T) ? count * sizeof(T) : (size_t)-1;
    return (T*)ArenaPush(arena, size, align);
}

struct ArenaScope
{
    ArenaTemp temp;
    explicit ArenaScope(ArenaTemp t) : temp(t) {}
    ~ArenaScope() { ArenaTempEnd(temp); }
    ArenaScope(const ArenaScope&) = delete;
    ArenaScope& operator=(const ArenaScope&) = delete;
    operator Arena*() const { return temp.arena; }
};

template <class T>
struct Slice
{
    T* data = nullptr;
    size_t count = 0;

    Slice() = default;
    Slice(T* d, size_t n) : data(d), count(n) {}
    template <size_t N>
    Slice(T (&array)[N]) : data(array), count(N) {}

    T* begin() const { return data; }
    T* end() const { return data + count; }
    T& operator[](size_t i) const { ASSERT(i < count); return data[i]; }
};

template <class T>
Slice<T> PushSlice(Arena* arena, size_t count)
{
    return Slice<T>(PushArray<T>(arena, count), count);
}

// growing list of unknown size, raddebugger's "chunk list"
template <class T>
struct Chunk { Chunk* next; T* data; size_t count; size_t capacity; };
template <class T>
struct ChunkList { Chunk<T>* first; Chunk<T>* last; size_t count; };

template <class T>
T* ChunkListPush(Arena* arena, ChunkList<T>& list, const T& value, size_t chunkCapacity = 64)
{
    Chunk<T>* chunk = list.last;
    if (!chunk || chunk->count == chunk->capacity)
    {
        chunk = PushArray<Chunk<T>>(arena, 1);
        chunk->data = PushArray<T>(arena, chunkCapacity);
        chunk->capacity = chunkCapacity;
        if (list.last) list.last->next = chunk; else list.first = chunk;
        list.last = chunk;
    }
    T* slot = chunk->data + chunk->count++;
    *slot = value;
    list.count++;
    return slot;
}

template <class T>
Slice<T> PushSliceFromList(Arena* arena, const ChunkList<T>& list)
{
    Slice<T> result = PushSlice<T>(arena, list.count);
    size_t at = 0;
    for (Chunk<T>* chunk = list.first; chunk; chunk = chunk->next)
        for (size_t i = 0; i < chunk->count; i++)
            result.data[at++] = chunk->data[i];
    return result;
}

// implemented in the platform file
void*  ReserveMemory(size_t size);
bool   CommitMemory(void* memory, size_t size);
void   ReleaseMemory(void* memory, size_t size);
Arena** ScratchSlots(); // two pointers, per fiber on Windows
[[noreturn]] void ArenaFatal(const char* name, size_t size, const char* file, int line);
```

### arena.cpp

```cpp
// Goes into core.cpp. No includes: core.h provides memset, the platform file the rest.

#if defined(__SANITIZE_ADDRESS__)
extern "C" void __asan_poison_memory_region(void const volatile*, size_t);
extern "C" void __asan_unpoison_memory_region(void const volatile*, size_t);
#define ASAN_POISON(p, n) __asan_poison_memory_region(p, n)
#define ASAN_UNPOISON(p, n) __asan_unpoison_memory_region(p, n)
#else
#define ASAN_POISON(p, n) ((void)0)
#define ASAN_UNPOISON(p, n) ((void)0)
#endif

static size_t AlignUpPow2(size_t v, size_t a) { return (v + a - 1) & ~(a - 1); }

Arena* ArenaAlloc(const ArenaDesc& desc, const char* file, int line)
{
    const size_t page = 4096; // Windows: GetSystemInfo
    size_t reserve = desc.reserveSize;
    size_t commit = desc.reserveSize;
    uint32 flags = desc.flags;
    void* base = desc.backingBuffer;
    if (base)
    {
        flags |= ArenaFlag_NoChain | ArenaFlag_Backing;
        bool usable = reserve >= c_ArenaHeaderSize && ((size_t)base & (alignof(Arena) - 1)) == 0;
        if (!usable) ArenaFatal(desc.name, reserve, file, line);
    }
    else
    {
        reserve = AlignUpPow2(desc.reserveSize, page);
        commit = AlignUpPow2(desc.commitSize, page);
        if (commit > reserve) commit = reserve;
        base = ReserveMemory(reserve);
        if (!base || !CommitMemory(base, commit)) ArenaFatal(desc.name, reserve, file, line);
    }

    Arena* arena = (Arena*)base;
    *arena = Arena{};
    arena->current = arena;
    arena->flags = flags;
    arena->commitSize = desc.commitSize;
    arena->reserveSize = desc.reserveSize;
    arena->pos = c_ArenaHeaderSize;
    arena->committed = commit;
    arena->reserved = reserve;
    arena->name = desc.name;
    arena->file = file;
    arena->line = line;
    ASAN_POISON((uint8*)base + c_ArenaHeaderSize, commit - c_ArenaHeaderSize);
    return arena;
}

static void ReleaseChain(Arena* last)
{
    for (Arena* block = last, *prev = nullptr; block; block = prev)
    {
        prev = block->prev;
        ASAN_UNPOISON(block, block->committed);
        if (!(block->flags & ArenaFlag_Backing)) ReleaseMemory(block, block->reserved);
    }
}

void ArenaRelease(Arena* arena)
{
#if ARENA_FREE_LIST
    ReleaseChain(arena->freeLast); // before the chain, which holds 'arena'
#endif
    ReleaseChain(arena->current);
}

void* ArenaPush(Arena* arena, size_t size, size_t align, bool zero)
{
    if (size > (size_t)-1 / 2) ArenaFatal(arena->name, size, arena->file, arena->line);
    Arena* current = arena->current;
    size_t start = AlignUpPow2((size_t)current + current->pos, align) - (size_t)current;
    size_t end = start + size;

    if (current->reserved < end && !(arena->flags & ArenaFlag_NoChain))
    {
        Arena* block = nullptr;
#if ARENA_FREE_LIST
        for (Arena* b = arena->freeLast, *above = nullptr; b; above = b, b = b->prev)
        {
            if (b->reserved >= AlignUpPow2(b->pos, align) + size)
            {
                if (above) above->prev = b->prev; else arena->freeLast = b->prev;
                block = b;
                break;
            }
        }
#endif
        if (!block)
        {
            ArenaDesc desc = { arena->reserveSize, arena->commitSize, arena->flags, arena->name };
            if (size + c_ArenaHeaderSize + align > desc.reserveSize)
                desc.reserveSize = desc.commitSize = AlignUpPow2(size + c_ArenaHeaderSize + align, align);
            block = ArenaAlloc(desc, arena->file, arena->line);
        }
        block->basePos = current->basePos + current->reserved;
        block->prev = arena->current;
        arena->current = block;
        current = block;
        start = AlignUpPow2((size_t)current + current->pos, align) - (size_t)current;
        end = start + size;
    }

    if (current->reserved < end) ArenaFatal(arena->name, size, arena->file, arena->line);

    if (current->committed < end)
    {
        size_t target = AlignUpPow2(end, AlignUpPow2(current->commitSize, 4096));
        if (target > current->reserved) target = current->reserved;
        uint8* at = (uint8*)current + current->committed;
        if (!CommitMemory(at, target - current->committed)) ArenaFatal(arena->name, size, arena->file, arena->line);
        ASAN_POISON(at, target - current->committed);
        current->committed = target;
    }

    void* result = (uint8*)current + start;
    current->pos = end;
    ASAN_UNPOISON(result, size);
    if (zero) memset(result, 0, size);
    return result;
}

size_t ArenaPos(Arena* arena) { return arena->current->basePos + arena->current->pos; }

void ArenaPopTo(Arena* arena, size_t pos)
{
    size_t target = pos < c_ArenaHeaderSize ? c_ArenaHeaderSize : pos;
    Arena* current = arena->current;
    for (Arena* prev = nullptr; current->basePos >= target; current = prev)
    {
        prev = current->prev;
#if ARENA_FREE_LIST
        current->pos = c_ArenaHeaderSize;
        current->prev = arena->freeLast;
        arena->freeLast = current;
        ASAN_POISON((uint8*)current + c_ArenaHeaderSize, current->committed - c_ArenaHeaderSize);
#else
        ASAN_UNPOISON(current, current->committed);
        ReleaseMemory(current, current->reserved);
#endif
    }
    arena->current = current;
    size_t newPos = target - current->basePos;
    ASSERT(newPos <= current->pos);
    ASAN_POISON((uint8*)current + newPos, current->pos - newPos);
    current->pos = newPos;
}

void ArenaPop(Arena* arena, size_t amount)
{
    size_t pos = ArenaPos(arena);
    ArenaPopTo(arena, amount < pos ? pos - amount : 0);
}
void ArenaClear(Arena* arena) { ArenaPopTo(arena, 0); }
ArenaTemp ArenaTempBegin(Arena* arena) { return ArenaTemp{ arena, ArenaPos(arena) }; }
void ArenaTempEnd(ArenaTemp temp) { ArenaPopTo(temp.arena, temp.pos); }

ArenaTemp ScratchBegin(Arena* const* conflicts, size_t count)
{
    Arena** slots = ScratchSlots();
    for (size_t slot = 0; slot < 2; slot++)
    {
        Arena*& scratch = slots[slot];
        if (!scratch) scratch = ArenaAlloc({ .name = "scratch" });
        bool used = false;
        for (size_t i = 0; i < count; i++)
            used |= conflicts[i] == scratch;
        if (!used) return ArenaTempBegin(scratch);
    }
    ArenaFatal("scratch (every one conflicts)", 0, "?", 0);
}
```

### containers.h

**Do not paste this file whole.** `Array`, `Stack` and `Queue` have the same names as types already in `core.h`.

| Part | Add in | The old type |
|---|---|---|
| `ListNode`, `NodeAlloc`, `Stack`, `Queue` | step 56 | deleted in the same step |
| `MapNode`, `Map` | step 57 | `HashMap`, different name, no clash |
| `Array` and its functions | step 61 | renamed to `HeapArray` **first** |

```cpp
#pragma once
// Goes into core.h, after the arena and hashValue.

// General containers on an arena. A zeroed struct is an empty container.
// Functions that may allocate take the arena: always pass the same one for a given container.
// Removed nodes go to a free list and are reused. Pointers to values stay valid until that value is removed.

// growable, contiguous, indexable. Growing moves the elements, so do not keep pointers across a push.
// The old storage stays in the arena until it is popped or released.
template <class T>
struct Array
{
    T* data = nullptr;
    size_t count = 0;
    size_t capacity = 0;

    T* begin() const { return data; }
    T* end() const { return data + count; }
    T& operator[](size_t i) const { ASSERT(i < count); return data[i]; }
};

template <class T>
void ArrayReserve(Arena* arena, Array<T>& array, size_t wanted)
{
    if (wanted <= array.capacity) return;
    size_t capacity = array.capacity ? array.capacity * 2 : 8;
    if (capacity < wanted) capacity = wanted;
    T* data = PushArray<T>(arena, capacity);
    for (size_t i = 0; i < array.count; i++)
        data[i] = array.data[i];
    array.data = data;
    array.capacity = capacity;
}

template <class T>
T* ArrayPush(Arena* arena, Array<T>& array, const T& value)
{
    ArrayReserve(arena, array, array.count + 1);
    T* slot = array.data + array.count++;
    *slot = value;
    return slot;
}

// constant time, does not keep the order
template <class T>
void ArrayRemoveSwap(Array<T>& array, size_t index)
{
    ASSERT(index < array.count);
    array.data[index] = array.data[--array.count];
}

template <class T>
struct ListNode { ListNode* next; T value; };

template <class T>
ListNode<T>* NodeAlloc(Arena* arena, ListNode<T>*& freeList, const T& value)
{
    ListNode<T>* node = freeList;
    if (node) freeList = node->next;
    else      node = PushArray<ListNode<T>>(arena, 1);
    node->next = nullptr;
    node->value = value;
    return node;
}

template <class T>
struct Stack { ListNode<T>* top = nullptr; ListNode<T>* freeList = nullptr; size_t count = 0; };

template <class T>
T* StackPush(Arena* arena, Stack<T>& stack, const T& value)
{
    ListNode<T>* node = NodeAlloc(arena, stack.freeList, value);
    node->next = stack.top;
    stack.top = node;
    stack.count++;
    return &node->value;
}

template <class T>
bool StackPop(Stack<T>& stack, T& value)
{
    ListNode<T>* node = stack.top;
    if (!node) return false;
    value = node->value;
    stack.top = node->next;
    node->next = stack.freeList;
    stack.freeList = node;
    stack.count--;
    return true;
}

template <class T>
struct Queue { ListNode<T>* first = nullptr; ListNode<T>* last = nullptr; ListNode<T>* freeList = nullptr; size_t count = 0; };

template <class T>
T* QueuePush(Arena* arena, Queue<T>& queue, const T& value)
{
    ListNode<T>* node = NodeAlloc(arena, queue.freeList, value);
    if (queue.last) queue.last->next = node; else queue.first = node;
    queue.last = node;
    queue.count++;
    return &node->value;
}

template <class T>
bool QueuePop(Queue<T>& queue, T& value)
{
    ListNode<T>* node = queue.first;
    if (!node) return false;
    value = node->value;
    queue.first = node->next;
    if (!queue.first) queue.last = nullptr;
    node->next = queue.freeList;
    queue.freeList = node;
    queue.count--;
    return true;
}

// Keys need hashValue(key) and ==. Keys are copied as they are: a StringView key must outlive its entry.
template <class K, class V>
struct MapNode { MapNode* next; size_t hash; K key; V value; };

template <class K, class V>
struct Map
{
    MapNode<K, V>** slots = nullptr;
    MapNode<K, V>* freeList = nullptr;
    size_t slotCount = 0; // 0 or a power of two
    size_t count = 0;
};

template <class K, class V>
V* MapFind(const Map<K, V>& map, const K& key)
{
    if (!map.slotCount) return nullptr;
    size_t hash = hashValue(key);
    for (MapNode<K, V>* node = map.slots[hash & (map.slotCount - 1)]; node; node = node->next)
        if (node->hash == hash && node->key == key)
            return &node->value;
    return nullptr;
}

// the old slot array stays in the arena; all old ones together are smaller than the new one
template <class K, class V>
void MapReserve(Arena* arena, Map<K, V>& map, size_t wanted)
{
    size_t slotCount = map.slotCount ? map.slotCount : 16;
    while (slotCount < wanted) slotCount *= 2;
    if (slotCount == map.slotCount) return;
    MapNode<K, V>** slots = PushArray<MapNode<K, V>*>(arena, slotCount);
    for (size_t i = 0; i < map.slotCount; i++)
        for (MapNode<K, V>* node = map.slots[i], *next = nullptr; node; node = next)
        {
            next = node->next;
            size_t slot = node->hash & (slotCount - 1);
            node->next = slots[slot];
            slots[slot] = node;
        }
    map.slots = slots;
    map.slotCount = slotCount;
}

// inserts, or overwrites the value of an existing key
template <class K, class V>
V* MapSet(Arena* arena, Map<K, V>& map, const K& key, const V& value)
{
    if (V* found = MapFind(map, key)) { *found = value; return found; }
    MapReserve(arena, map, map.count + 1);
    MapNode<K, V>* node = map.freeList;
    if (node) map.freeList = node->next;
    else      node = PushArray<MapNode<K, V>>(arena, 1);
    node->hash = hashValue(key);
    node->key = key;
    node->value = value;
    size_t slot = node->hash & (map.slotCount - 1);
    node->next = map.slots[slot];
    map.slots[slot] = node;
    map.count++;
    return &node->value;
}

template <class K, class V>
bool MapRemove(Map<K, V>& map, const K& key)
{
    if (!map.slotCount) return false;
    size_t hash = hashValue(key);
    for (MapNode<K, V>** link = &map.slots[hash & (map.slotCount - 1)]; *link; link = &(*link)->next)
    {
        MapNode<K, V>* node = *link;
        if (node->hash == hash && node->key == key)
        {
            *link = node->next;
            node->next = map.freeList;
            map.freeList = node;
            map.count--;
            return true;
        }
    }
    return false;
}

// visits every entry, in no particular order; do not add or remove while visiting
template <class K, class V, class F>
void MapEach(const Map<K, V>& map, F visit)
{
    for (size_t i = 0; i < map.slotCount; i++)
        for (MapNode<K, V>* node = map.slots[i]; node; node = node->next)
            visit(node->key, node->value);
}
```

