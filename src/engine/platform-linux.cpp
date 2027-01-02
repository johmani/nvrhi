#include <engine/engine.h>

#include <sys/stat.h>
#include <sys/wait.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <time.h>
#include <sys/random.h>
#include <unistd.h>
#include <dlfcn.h>


//////////////////////////////////////////////////////////////////////////
// OS
//////////////////////////////////////////////////////////////////////////
#pragma region OS

using NativeHandleType = void*;
using NativeSymbolType = void*;

void* Core::Modules::OpenLib(StringView path) noexcept
{
    CORE_PROFILE_FUNCTION();

    ArenaScope scratch(ScratchBegin());
    StringView cPath = PushString(scratch, path);
    return dlopen(cPath.data, RTLD_NOW | RTLD_LOCAL);
}

void* Core::Modules::GetSymbolAddress(void* handle, StringView name) noexcept
{
    ArenaScope scratch(ScratchBegin());
    StringView cName = PushString(scratch, name);
    return dlsym((NativeHandleType)handle, cName.data);
}

void Core::Modules::CloseLib(void* handle) noexcept
{
    CORE_PROFILE_FUNCTION();

    dlclose((NativeHandleType)handle);
}

StringView Core::Modules::GetLibError(Arena* arena) noexcept
{
    CORE_PROFILE_FUNCTION();

    auto description = dlerror();
    return PushString(arena, description == nullptr ? "Unknown error (dlerror failed)" : description);
}

double Core::Application::GetTime()
{
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    static const timespec s_Start = now;

    return double(now.tv_sec - s_Start.tv_sec) + double(now.tv_nsec - s_Start.tv_nsec) * 1e-9;
}

Core::OS::DateTime Core::OS::LocalTime(int64 unixSeconds)
{
    const time_t seconds = (time_t)unixSeconds;
    tm local = {};
    if (!localtime_r(&seconds, &local))
        return {};

    return { local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec, local.tm_wday };
}

void Core::OS::FillRandom(void* data, size_t size)
{
    uint8* bytes = (uint8*)data;
    while (size)
    {
        ssize_t count = getrandom(bytes, size, 0);
        if (count < 0)
        {
            if (errno == EINTR)
                continue;

            ASSERT(false);
            return;
        }

        bytes += count;
        size -= (size_t)count;
    }
}

void Core::OS::Exit(int code) { _exit(code); }

void Core::OS::SleepSeconds(double seconds)
{
    if (seconds <= 0.0)
        return;

    timespec remaining;
    remaining.tv_sec = (time_t)seconds;
    remaining.tv_nsec = (long)((seconds - (double)remaining.tv_sec) * 1e9);

    while (nanosleep(&remaining, &remaining) == -1 && errno == EINTR) {}
}

void Core::OS::SetEnvVar(const char* var, const char* value)
{
    NOT_YET_IMPLEMENTED();
}

void Core::OS::RemoveEnvVar(const char* var)
{
    NOT_YET_IMPLEMENTED();
}

// descriptors are stored off by one so that 0 is not a null handle
static void* ToHandle(int descriptor) { return descriptor < 0 ? nullptr : (void*)(uintptr)(descriptor + 1); }
static int ToDescriptor(void* file) { return (int)(uintptr)file - 1; }

bool Core::FileSystem::Open(StringView path)
{
    CORE_PROFILE_FUNCTION();

    ArenaScope scratch(ScratchBegin());
    const StringView file = PushString(scratch, path);
    const char* args[] { "xdg-open", file.data, nullptr };
    pid_t pid = fork();
    if (pid < 0)
        return false;

    if (!pid)
    {
        execvp(args[0], const_cast<char **>(args));
        _exit(127);
    }
    else
    {
        int status;
        waitpid(pid, &status, 0);
        return WIFEXITED(status) && WEXITSTATUS(status) == 0;
    }
}

Core::FileSystem::PathType Core::FileSystem::GetPathType(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const StringView file = PushString(scratch, path);
    struct stat info;
    if (lstat(file.data, &info) != 0)
        return PathType_None;

    if (S_ISLNK(info.st_mode))
        return PathType_Link;

    return S_ISDIR(info.st_mode) ? PathType_Directory : PathType_File;
}

bool Core::FileSystem::Exists(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const StringView file = PushString(scratch, path);
    struct stat info;
    return stat(file.data, &info) == 0;
}

bool Core::FileSystem::IsDirectory(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const StringView file = PushString(scratch, path);
    struct stat info;
    return stat(file.data, &info) == 0 && S_ISDIR(info.st_mode);
}

bool Core::FileSystem::ListDirectory(Arena* arena, StringView path, Slice<StringView>& names)
{
    names = {};

    ArenaScope scratch(ScratchBegin(arena));
    StringView directory = PushString(scratch, path);
    DIR* stream = opendir(directory.data);
    if (!stream)
        return false;

    ChunkList<StringView> list = {};
    errno = 0;
    while (dirent* entry = readdir(stream))
    {
        StringView name(entry->d_name);
        if (name != "." && name != "..")
            ChunkListPush(scratch, list, PushString(arena, name));
    }

    bool complete = errno == 0;
    closedir(stream);
    names = PushSliceFromList(arena, list);
    return complete;
}

bool Core::FileSystem::MakeDirectory(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const StringView directory = PushString(scratch, path);
    if (mkdir(directory.data, 0777) == 0)
        return true;

    return errno == EEXIST && IsDirectory(path);
}

bool Core::FileSystem::RemovePath(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const StringView file = PushString(scratch, path);
    return remove(file.data) == 0;
}

bool Core::FileSystem::CopySingleFile(StringView from, StringView to, bool overwrite)
{
    ArenaScope scratch(ScratchBegin());
    const StringView source = PushString(scratch, from);
    const StringView destination = PushString(scratch, to);

    int input = open(source.data, O_RDONLY | O_CLOEXEC);
    if (input < 0)
        return false;

    struct stat sourceInfo, destinationInfo;
    bool result = fstat(input, &sourceInfo) == 0;

    // truncating the destination would destroy the source if both are the same file
    if (result && stat(destination.data, &destinationInfo) == 0)
    {
        if (sourceInfo.st_dev == destinationInfo.st_dev && sourceInfo.st_ino == destinationInfo.st_ino)
        {
            errno = EINVAL;
            result = false;
        }
    }

    int output = -1;
    if (result)
    {
        int flags = O_WRONLY | O_CREAT | O_CLOEXEC | (overwrite ? O_TRUNC : O_EXCL);
        output = open(destination.data, flags, sourceInfo.st_mode & 0777);
        result = output >= 0;
    }

    char buffer[16384];
    while (result)
    {
        ssize_t count = read(input, buffer, sizeof(buffer));
        if (count == 0)
            break;
        result = count > 0 && WriteToFile(ToHandle(output), buffer, (size_t)count);
    }

    close(input);
    if (output >= 0)
        close(output);
    return result;
}

bool Core::FileSystem::Rename(StringView oldPath, StringView newPath)
{
    ArenaScope scratch(ScratchBegin());
    const StringView from = PushString(scratch, oldPath);
    const StringView to = PushString(scratch, newPath);
    if (rename(from.data, to.data) == 0)
        return true;

    LOG_ERROR("Failed to rename %s to %s, error %u", from.data, to.data, LastError());
    return false;
}

bool Core::FileSystem::SetWorkingDirectory(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const StringView directory = PushString(scratch, path);
    if (chdir(directory.data) == 0)
        return true;

    LOG_ERROR("Failed to set working directory %s, error %u", directory.data, LastError());
    return false;
}

void* Core::FileSystem::OpenForRead(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const StringView file = PushString(scratch, path);
    return ToHandle(open(file.data, O_RDONLY | O_CLOEXEC));
}

void* Core::FileSystem::OpenForWrite(StringView path)
{
    ArenaScope scratch(ScratchBegin());
    const StringView file = PushString(scratch, path);
    return ToHandle(open(file.data, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666));
}

void* Core::FileSystem::StandardOutput()
{
    return ToHandle(STDOUT_FILENO);
}

bool Core::FileSystem::GetOpenFileSize(void* file, uint64& size)
{
    struct stat info;
    if (fstat(ToDescriptor(file), &info) != 0 || !S_ISREG(info.st_mode))
        return false;

    size = (uint64)info.st_size;
    return true;
}

bool Core::FileSystem::ReadFromFile(void* file, void* data, size_t size)
{
    char* bytes = (char*)data;
    while (size)
    {
        ssize_t done = read(ToDescriptor(file), bytes, size);
        if (done <= 0)
            return false;
        bytes += done;
        size -= (size_t)done;
    }
    return true;
}

bool Core::FileSystem::WriteToFile(void* file, const void* data, size_t size)
{
    const char* bytes = (const char*)data;
    while (size)
    {
        ssize_t done = write(ToDescriptor(file), bytes, size);
        if (done <= 0)
            return false;
        bytes += done;
        size -= (size_t)done;
    }
    return true;
}

void Core::FileSystem::CloseFile(void* file)
{
    close(ToDescriptor(file));
}

uint32 Core::FileSystem::LastError()
{
    return (uint32)errno;
}

StringView Core::FileSystem::GetAppDataPath(Arena* arena, StringView appName, AppDataType type)
{
    NOT_YET_IMPLEMENTED();
    return {};
}

StringView Core::FileSystem::ExecutablePath(Arena* arena)
{
    char path[4096];
    ssize_t length = readlink("/proc/self/exe", path, sizeof(path));
    return PushString(arena, StringView(path, length > 0 ? (size_t)length : 0));
}

Core::FileSystem::FileWatcher::~FileWatcher()
{
    NOT_YET_IMPLEMENTED();
}

void Core::FileSystem::StartWatcher(FileWatcher& watcher, StringView pTarget, bool pWatchSubtree, FileWatcher::Callback pCallback, void* pUserData)
{
    NOT_YET_IMPLEMENTED();
}

void Core::FileSystem::StopWatcher(FileWatcher& watcher)
{
    NOT_YET_IMPLEMENTED();
}

#pragma endregion
