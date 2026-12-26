#pragma once

#if defined(_WIN32)
#include <Windows.h>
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
        const std::filesystem::path exe = Core::FileSystem::ExecutablePath();
        const std::filesystem::path dir = exe.parent_path();
        std::wstring command = std::format(L"\"{}\"", exe.native());

        STARTUPINFOW startup = { sizeof(startup) };
        PROCESS_INFORMATION process = {};
        if (CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, dir.c_str(), &startup, &process))
        {
            // Without this Windows treats the new process as a background one and only flashes its taskbar button instead of showing the window
            AllowSetForegroundWindow(process.dwProcessId);

            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
    }
#endif

    return 0;
}

#if defined(_WIN64) && defined(CORE_DIST)
#include <Windows.h>

int WINAPI WinMain(HINSTANCE, HINSTANCE, PSTR, int)
{
    return Core::Main(__argc, __argv);
}

#else

int main(int argc, char** argv)
{
    return Core::Main(argc, argv);
}

#endif