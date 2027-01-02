#pragma once

#if defined(_WIN32)
#include <windows.h>
#endif

int Core::Main(int argc, char** argv)
{
#if defined(_WIN32) && defined(SINGLE_INSTANCE_ONLY)
    HANDLE hMutex = CreateMutexA(nullptr, FALSE, SINGLE_INSTANCE_ONLY);
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        HWND hwnd = FindWindowA(nullptr, SINGLE_INSTANCE_ONLY);
        if (hwnd)
        {
            ShowWindow(hwnd, IsIconic(hwnd) ? SW_RESTORE : SW_SHOW);
            SetForegroundWindow(hwnd);
        }
        CloseHandle(hMutex);
        return 0;
    }
#endif

#if defined(_WIN32)
    // the engine expects UTF-8
    Arena* argumentArena = ArenaAlloc({ .name = "arguments" });
    Slice<StringView> arguments = Core::OS::GetCommandLineUtf8(argumentArena);
    if (arguments.count)
    {
        Slice<char*> pointers = PushSlice<char*>(argumentArena, arguments.count + 1);
        for (size_t i = 0; i < arguments.count; i++)
            pointers[i] = const_cast<char*>(arguments[i].data);

        argc = (int)arguments.count;
        argv = pointers.data;
    }
#endif

    while (Application::IsApplicationRunning())
    {
        Timer t;

        auto app = Core::CreateApplication({ argv, argc });

        if (app)
        {
            app->appStats.startupTime = ElapsedMilliseconds(t);
            LOG_INFO("[Startup Time] : %f", app->appStats.startupTime);

            RunApplication(*app);
            delete app;
            app = nullptr;
        }
        else break;

#if LOG_LEVEL > 0
        Log::Shutdown();
#endif
    }

#if defined(_WIN32) && defined(SINGLE_INSTANCE_ONLY)
    CloseHandle(hMutex);
#endif

#if defined(_WIN32)
    if (Core::Application::IsProcessRunning())
    {
        StringView exe = Core::FileSystem::ExecutablePath(argumentArena);
        Core::OS::StartDetached(exe);
    }

    ArenaRelease(argumentArena);
#endif

    return 0;
}

#if defined(_WIN32) && (defined(BUILD_DIST) || defined(NO_CRT))
int WINAPI WinMain(HINSTANCE, HINSTANCE, PSTR, int)
{
    return Core::Main(0, nullptr); // Main reads the command line itself
}

#else

int main(int argc, char** argv)
{
    return Core::Main(argc, argv);
}

#endif