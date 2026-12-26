#include "Core/Core.h"

#include <sys/wait.h>
#include <unistd.h>
#include <dlfcn.h>


//////////////////////////////////////////////////////////////////////////
// OS
//////////////////////////////////////////////////////////////////////////
#pragma region OS

using NativeHandleType = void*;
using NativeSymbolType = void*;

void* Core::Modules::SharedLib::Open(const char* path) noexcept
{
    CORE_PROFILE_FUNCTION();

    return dlopen(path, RTLD_NOW | RTLD_LOCAL);
}

void* Core::Modules::SharedLib::GetSymbolAddress(void* handle, const char* name) noexcept
{
    return dlsym((NativeHandleType)handle, name);
}

void Core::Modules::SharedLib::Close(void* handle) noexcept
{
    CORE_PROFILE_FUNCTION();

    dlclose((NativeHandleType)handle);
}

std::string Core::Modules::SharedLib::GetError() noexcept
{
    CORE_PROFILE_FUNCTION();

    auto description = dlerror();
    return (description == nullptr) ? "Unknown error (dlerror failed)" : description;
}

void Core::OS::SetEnvVar(const char* var, const char* value)
{
    NOT_YET_IMPLEMENTED();
}

void Core::OS::RemoveEnvVar(const char* var)
{
    NOT_YET_IMPLEMENTED();
}

bool Core::FileSystem::Open(const std::filesystem::path& path)
{
    CORE_PROFILE_FUNCTION();

    const char* args[] { "xdg-open", path.c_str(), NULL };
    pid_t pid = fork();
    if (pid < 0)
        return false;

    if (!pid)
    {
        execvp(args[0], const_cast<char **>(args));
        exit(-1);
    }
    else
    {
        int status;
        waitpid(pid, &status, 0);
        return WEXITSTATUS(status) == 0;
    }
}

std::filesystem::path Core::FileSystem::GetAppDataPath(const std::string& appName, AppDataType type)
{
    NOT_YET_IMPLEMENTED();
    return {};
}

Core::FileSystem::FileWatcher::~FileWatcher()
{
    NOT_YET_IMPLEMENTED();
}

void Core::FileSystem::FileWatcher::Start(const std::filesystem::path& pTarget, bool pWatchSubtree, Callback pCallback)
{
    NOT_YET_IMPLEMENTED();
}

void Core::FileSystem::FileWatcher::Stop()
{
    NOT_YET_IMPLEMENTED();
}

#pragma endregion
