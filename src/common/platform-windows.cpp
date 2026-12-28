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

void Thread::start(void (*inFunction)(void*), void* inUserData)
{
    ASSERT(!handle);
    function = inFunction;
    userData = inUserData;
    handle = CreateThread(nullptr, 0, threadEntry, this, 0, nullptr);
    ASSERT(handle);
}

void Thread::join()
{
    if (!handle)
        return;

    WaitForSingleObject(handle, INFINITE);
    CloseHandle(handle);
    handle = nullptr;
}

uint32 hardwareThreadCount() { return GetActiveProcessorCount(ALL_PROCESSOR_GROUPS); }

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

void* memAlloc(size_t size)
{
    void* ptr = HeapAlloc(GetProcessHeap(), 0, size);
    if (!ptr)
        CORE_TRAP();
    return ptr;
}

void memFree(void* ptr)
{
    if (ptr)
        HeapFree(GetProcessHeap(), 0, ptr);
}

//////////////////////////////////////////////////////////////////////////
// Assert
//////////////////////////////////////////////////////////////////////////

#ifdef ENABLE_ASSERTS

// no formatString here: it can assert itself
void coreAssertFail(const char* expression, const char* file, int line, const char* message)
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
