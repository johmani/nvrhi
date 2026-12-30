#pragma once

#include <nvrhi/utils.h>

//////////////////////////////////////////////////////////////////////////
// PlatformDetection
//////////////////////////////////////////////////////////////////////////

#if defined(_WIN32)
    #if defined(_WIN64)
        #define PLATFORM_WINDOWS
        constexpr const char* c_SharedLibExtension = ".dll";
        constexpr const char* c_System = "Windows";
        constexpr const char* c_Architecture = "x86_64";
        constexpr const char* c_ExecutableExtension = ".exe";
    #else
        #error "x86 Builds are not supported!"
    #endif
#elif defined(__linux__)
    #define PLATFORM_LINUX
    constexpr const char* c_SharedLibExtension = ".so";
    constexpr const char* c_System = "Linux";
    constexpr const char* c_Architecture = "x86_64";
    constexpr const char* c_ExecutableExtension = "";
#else
    #error "Unknown platform!"
#endif


//////////////////////////////////////////////////////////////////////////
// Macros
//////////////////////////////////////////////////////////////////////////

#if defined(CORE_AS_SHAREDLIB) 
#   if defined(CORE_BUILD) 
#       if defined(_MSC_VER)
#           define CORE_API __declspec(dllexport)
#       elif defined(__GNUC__)
#           define CORE_API __attribute__((visibility("default")))
#       else
#           define CORE_API
#       endif
#   else 
#       if defined(_MSC_VER)
#           define CORE_API __declspec(dllimport)
#       else
#           define CORE_API
#       endif
#   endif
#else
#  define CORE_API
#endif

#ifdef _MSC_VER
#	define EXPORT extern "C" __declspec(dllexport)
#elif defined(__GNUC__)
#	define EXPORT extern "C" __attribute__((visibility("default")))
#else
#	define EXPORT extern "C"
#endif

#if defined(BUILD_DEBUG)
    constexpr const char* c_BuildConfig = "Debug";
#	define LOG_LEVEL 5
#elif defined(BUILD_RELEASE)
    constexpr const char* c_BuildConfig = "Release";
#	define LOG_LEVEL 5
#elif defined(BUILD_PROFILE)
    constexpr const char* c_BuildConfig = "Profile";
#	define LOG_LEVEL 5
#else
    constexpr const char* c_BuildConfig = "Dist";
#	define LOG_LEVEL 4
#endif

#define CORE_EXPAND_MACRO(x) x
#define CORE_STRINGIFY_MACRO(x) #x


#define NOT_YET_IMPLEMENTED() do { LOG_ERROR("%s, %d, %s not implemented yet\n", __FILE__, __LINE__, __func__); ASSERT(false); } while (0)

//////////////////////////////////////////////////////////////////////////
// Log
//////////////////////////////////////////////////////////////////////////

#define CORE_LOG_IMPL(fn, ...) do { ArenaScope logScratch(ScratchBegin()); Core::Log::fn(PushFormat(logScratch, __VA_ARGS__).data()); } while (0)

#if LOG_LEVEL >= 5
#define LOG_TRACE(...)      CORE_LOG_IMPL(Trace, __VA_ARGS__)
#else
#define LOG_TRACE(...)
#endif

#if LOG_LEVEL >= 4
#define LOG_INFO(...)      CORE_LOG_IMPL(Info, __VA_ARGS__)
#else
#define LOG_INFO(...)
#endif

#if LOG_LEVEL >= 3
#define LOG_WARN(...)      CORE_LOG_IMPL(Warn, __VA_ARGS__)
#else
#define LOG_WARN(...)
#endif

#if LOG_LEVEL >= 2
#define LOG_ERROR(...)      CORE_LOG_IMPL(Error, __VA_ARGS__)
#else
#define LOG_ERROR(...)
#endif

#if LOG_LEVEL >= 1
#define LOG_CRITICAL(...)      CORE_LOG_IMPL(Critical, __VA_ARGS__)
#else
#define LOG_CRITICAL(...)
#endif

//////////////////////////////////////////////////////////////////////////
// Message
//////////////////////////////////////////////////////////////////////////

// define ENABLE_MESSAGE to compile the message boxes in
#ifdef ENABLE_MESSAGE
#define CORE_MESSAGE_IMPL(fn, ...) do { ArenaScope messageScratch(ScratchBegin()); Core::Message::fn(PushFormat(messageScratch, __VA_ARGS__).data()); } while (0)
#else
#define CORE_MESSAGE_IMPL(fn, ...)
#endif

#define MESSAGE_ERROR(...)   CORE_MESSAGE_IMPL(Error, __VA_ARGS__)
#define MESSAGE_WARN(...)    CORE_MESSAGE_IMPL(Warn, __VA_ARGS__)
#define MESSAGE_INFO(...)    CORE_MESSAGE_IMPL(Info, __VA_ARGS__)

//////////////////////////////////////////////////////////////////////////
// Profiler
//////////////////////////////////////////////////////////////////////////

#define BUILTIN_PROFILE_CPU_BEGIN(name) Core::Profiler::CPUBegin(name)
#define BUILTIN_PROFILE_CPU_END() Core::Profiler::CPUEnd()

// define ENABLE_GPU_PROFILER before including the engine to measure GPU scopes
#ifdef ENABLE_GPU_PROFILER
#define BUILTIN_PROFILE_GPU_BEGIN(device, commandList, name) Core::Profiler::GPUBegin(device, commandList, name)
#define BUILTIN_PROFILE_GPU_END() Core::Profiler::GPUEnd()
#else
#define BUILTIN_PROFILE_GPU_BEGIN(device, commandList, name)
#define BUILTIN_PROFILE_GPU_END()
#endif // ENABLE_GPU_PROFILER

#define BUILTIN_PROFILE_BEGIN(device, commandList, name)\
            BUILTIN_PROFILE_CPU_BEGIN(name);\
            BUILTIN_PROFILE_GPU_BEGIN(device, commandList, name)

#define BUILTIN_PROFILE_END()\
            BUILTIN_PROFILE_CPU_END();\
            BUILTIN_PROFILE_GPU_END()

#define PROFILER_CONCAT_IMPL(a, b) a##b
#define PROFILER_CONCAT(a, b) PROFILER_CONCAT_IMPL(a, b)
#define PROFILER_UNIQUE_NAME(prefix) PROFILER_CONCAT(prefix, __LINE__)

#define BUILTIN_PROFILE_CPU(name) \
    Core::Profiler::CPUScope PROFILER_UNIQUE_NAME(profilerCpuScope)(name)

#ifdef ENABLE_GPU_PROFILER
#define BUILTIN_PROFILE_GPU(device, commandList, name) \
    Core::Profiler::GPUScope PROFILER_UNIQUE_NAME(profilerGpuScope)(device, commandList, name)
#else
#define BUILTIN_PROFILE_GPU(device, commandList, name)
#endif // ENABLE_GPU_PROFILER

#define BUILTIN_PROFILE(device, commandList, name) \
    BUILTIN_PROFILE_CPU(name); \
    BUILTIN_PROFILE_GPU(device, commandList, name)

#ifdef TRACY_ENABLE
#   include "tracy/Tracy.hpp"
#   define CORE_PROFILE_SCOPE(name) ZoneScopedN(name)
#   define CORE_PROFILE_SCOPE_COLOR(color) ZoneScopedC(color)
#   define CORE_PROFILE_SCOPE_NC(name,color) ZoneScopedNC(name, color)
#   define CORE_PROFILE_FUNCTION() ZoneScoped
#   define CORE_PROFILE_FRAME() FrameMark 
#   define CORE_PROFILE_TAG(y, x) ZoneText(x, strlen(x))
#   define CORE_PROFILE_LOG(text, size) TracyMessage(text, size)
#   define CORE_PROFILE_VALUE(text, value) TracyPlot(text, value)
#   define CORE_PROFILE_ALLOC(ptr, size) TracyAlloc(ptr, size)
#   define CORE_PROFILE_FREE(ptr) TracyFree(ptr)
#else
#   define CORE_PROFILE_SCOPE(name)
#   define CORE_PROFILE_SCOPE_COLOR(color)
#   define CORE_PROFILE_SCOPE_NC(name, color)
#   define CORE_PROFILE_FUNCTION()
#   define CORE_PROFILE_FRAME()
#   define CORE_PROFILE_TAG(y, x)
#   define CORE_PROFILE_LOG(text, size)
#   define CORE_PROFILE_VALUE(text, value)
#   define CORE_PROFILE_ALLOC(ptr, size)
#   define CORE_PROFILE_FREE(ptr)
#endif

//////////////////////////////////////////////////////////////////////////
// Shader
//////////////////////////////////////////////////////////////////////////

#ifdef NVRHI_HAS_D3D11
#   define STATIC_SHADER_D3D11(NAME) Core::Buffer{g_##NAME##_dxbc, sizeof(g_##NAME##_dxbc)}
#else
#   define STATIC_SHADER_D3D11(NAME) Core::Buffer()
#endif
#ifdef NVRHI_HAS_D3D12
#   define STATIC_SHADER_D3D12(NAME) Core::Buffer{ g_##NAME##_dxil, sizeof(g_##NAME##_dxil) }
#else
#   define STATIC_SHADER_D3D12(NAME) Core::Buffer()
#endif
#ifdef NVRHI_HAS_VULKAN
#   define STATIC_SHADER_SPIRV(NAME) Core::Buffer{ g_##NAME##_spirv, sizeof(g_##NAME##_spirv) }
#else
#   define STATIC_SHADER_SPIRV(NAME) Core::Buffer()
#endif
#define STATIC_SHADER(NAME) Core::RHI::StaticShader{ STATIC_SHADER_D3D11(NAME), STATIC_SHADER_D3D12(NAME), STATIC_SHADER_SPIRV(NAME) }
