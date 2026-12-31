// Windows-specific runtime code: threads, plus heap, entry point and compiler hooks for NO_CRT builds
#include <nvrhi/common/core.h>

#if defined(_WIN32)

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

//////////////////////////////////////////////////////////////////////////
// Threads
//////////////////////////////////////////////////////////////////////////

static DWORD WINAPI threadEntry(void* parameter)
{
    Thread* thread = (Thread*)parameter;
    thread->function(thread->userData);
    return 0;
}

void ThreadStart(Thread* thread, void (*inFunction)(void*), void* inUserData)
{
    ASSERT(!thread->handle);
    thread->function = inFunction;
    thread->userData = inUserData;
    thread->handle = CreateThread(nullptr, 0, threadEntry, thread, 0, nullptr);
    ASSERT(thread->handle);
}

void ThreadJoin(Thread* thread)
{
    if (!thread->handle)
        return;

    WaitForSingleObject(thread->handle, INFINITE);
    CloseHandle(thread->handle);
    thread->handle = nullptr;
}

uint32 HardwareThreadCount() { return GetActiveProcessorCount(ALL_PROCESSOR_GROUPS); }

//////////////////////////////////////////////////////////////////////////
// Arena: virtual memory, per fiber scratch slots, fatal error
//////////////////////////////////////////////////////////////////////////

void* ReserveMemory(size_t size) { return VirtualAlloc(nullptr, size, MEM_RESERVE, PAGE_READWRITE); }
bool CommitMemory(void* memory, size_t size) { return VirtualAlloc(memory, size, MEM_COMMIT, PAGE_READWRITE) != nullptr; }
void ReleaseMemory(void* memory, size_t) { VirtualFree(memory, 0, MEM_RELEASE); }

// runs when a thread or fiber ends
static void WINAPI ReleaseScratch(void* data)
{
    Arena** slots = (Arena**)data;
    for (int i = 0; i < 2; i++)
        if (slots[i])
            ArenaRelease(slots[i]);
    MemFree(slots);
}

// not a function local static: the build uses /Zc:threadSafeInit-
static DWORD g_ScratchIndex = FlsAlloc(ReleaseScratch);

Arena** ScratchSlots()
{
    // FlsGetValue clears the last error, and logging takes scratch before it reads its arguments
    DWORD lastError = GetLastError();
    Arena** slots = (Arena**)FlsGetValue(g_ScratchIndex);
    if (!slots)
    {
        slots = (Arena**)MemAlloc(2 * sizeof(Arena*));
        slots[0] = nullptr;
        slots[1] = nullptr;
        BOOL stored = FlsSetValue(g_ScratchIndex, slots);
        if (!stored)
            ArenaFatal("scratch slots", 0, __FILE__, __LINE__);
    }
    SetLastError(lastError);
    return slots;
}

// digits must hold 21 bytes, returns the first digit
static const char* WriteDecimal(char* digits, size_t value)
{
    char* at = digits + 20;
    *at = 0;
    do
    {
        *--at = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    return at;
}

// no formatString here: this must work when memory has run out
void ArenaFatal(const char* name, size_t size, const char* file, int line)
{
    char lineDigits[21];
    char sizeDigits[21];
    const char* lineText = WriteDecimal(lineDigits, (size_t)line);
    const char* sizeText = WriteDecimal(sizeDigits, size);
    const char* parts[] = { file, "(", lineText, "): arena '", name ? name : "", "' failed to get ", sizeText, " bytes\n" };
    for (const char* part : parts)
        OutputDebugStringA(part);

    DEBUGBREAK();
    ExitProcess(3);
}

#ifdef NO_CRT

#pragma comment(lib, "kernel32.lib")

#if defined(_MSC_VER)
#define CORE_TRAP() __fastfail(7)
#else
#define CORE_TRAP() __builtin_trap()
#endif

//////////////////////////////////////////////////////////////////////////
// Compiler hooks
//////////////////////////////////////////////////////////////////////////

extern "C"
{
#if defined(_MSC_VER)
    int _fltused = 0;

    int __cdecl _purecall()
    {
        CORE_TRAP();
        return 0;
    }
#else
    void __cxa_pure_virtual() { CORE_TRAP(); }
#endif
}

//////////////////////////////////////////////////////////////////////////
// Memory: heap
//////////////////////////////////////////////////////////////////////////

void* MemAlloc(size_t size)
{
    void* ptr = HeapAlloc(GetProcessHeap(), 0, size);
    if (!ptr)
        CORE_TRAP();
    return ptr;
}

void MemFree(void* ptr)
{
    if (ptr)
        HeapFree(GetProcessHeap(), 0, ptr);
}

//////////////////////////////////////////////////////////////////////////
// Assert
//////////////////////////////////////////////////////////////////////////

#ifdef ENABLE_ASSERTS

// no formatString here: it can assert itself
void CoreAssertFail(const char* expression, const char* file, int line, const char* message)
{
    char number[12];
    char* digits = number + sizeof(number) - 1;
    *digits = 0;
    unsigned value = (unsigned)line;
    do
    {
        *--digits = (char)('0' + value % 10);
        value /= 10;
    } while (value);

    const char* parts[] = { file, "(", digits, "): assertion failed: ", expression, " ", message ? message : "", "\n" };
    for (const char* part : parts)
        OutputDebugStringA(part);

    // execution continues when the debugger resumes, without a debugger the break ends the program
    DEBUGBREAK();
}

#endif

//////////////////////////////////////////////////////////////////////////
// Entry point
//////////////////////////////////////////////////////////////////////////

#ifndef CORE_NO_ENTRY

#if defined(_MSC_VER)
#pragma section(".CRT$XCA", long, read)
#pragma section(".CRT$XCZ", long, read)
extern "C"
{
    __declspec(allocate(".CRT$XCA")) void (__cdecl* core_init_begin[])(void) = { nullptr };
    __declspec(allocate(".CRT$XCZ")) void (__cdecl* core_init_end[])(void) = { nullptr };
}
#endif

extern "C" void WinMainCRTStartup()
{
#if defined(_MSC_VER)
    for (void (__cdecl** f)(void) = core_init_begin + 1; f < core_init_end; f++)
    {
        if (*f)
            (*f)();
    }
#endif
    ExitProcess((UINT)WinMain(GetModuleHandleA(nullptr), nullptr, GetCommandLineA(), SW_SHOWDEFAULT));
}

#endif

#endif

#endif
