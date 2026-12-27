#pragma once

#if defined(_WIN32)
#include <windows.h>
#endif

int Core::Main(int argc, char** argv)
{
#if defined(_WIN32) && defined(SINGLE_INSTANCE_ONLY)
    HANDLE hMutex = CreateMutexA(NULL, FALSE, SINGLE_INSTANCE_ONLY);
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        HWND hwnd = FindWindowA(NULL, SINGLE_INSTANCE_ONLY);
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
    Array<String> arguments;
    Core::OS::GetCommandLineUtf8(arguments);

    Array<char*> argumentPointers;
    for (String& argument : arguments)
        argumentPointers.push_back(const_cast<char*>(argument.c_str()));

    if (!argumentPointers.empty())
    {
        argc = (int)argumentPointers.size();
        argumentPointers.push_back(nullptr);
        argv = argumentPointers.data();
    }
#endif

    while (Application::IsApplicationRunning())
    {
        Timer t;

        auto app = Core::CreateApplication({ argv, argc });

        if (app)
        {
            app->appStats.startupTime = t.ElapsedMilliseconds();
            LOG_INFO("[Startup Time] : %f", app->appStats.startupTime);

            app->Run();
            delete app;
            app = nullptr;
        }
        else break;

#if CORE_LOG_LEVEL > 0
        Log::Shutdown();
#endif
    }

#if defined(_WIN32) && defined(SINGLE_INSTANCE_ONLY)
    CloseHandle(hMutex);
#endif

#if defined(_WIN32)
    if (Core::Application::IsProcessRunning())
    {
        String exe = Core::FileSystem::ExecutablePath();
        Core::OS::StartDetached(exe);
    }
#endif

    return 0;
}

#if defined(_WIN32) && (defined(CORE_DIST) || defined(CORE_NO_CRT))
#include <windows.h>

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