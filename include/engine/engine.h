#pragma once

#include <rhi/utils.h>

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

#define CORE_LOG_IMPL(fn, ...) do { ArenaScope logScratch(ScratchBegin()); Core::Log::fn(PushFormat(logScratch, __VA_ARGS__).data); } while (0)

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
#define CORE_MESSAGE_IMPL(fn, ...) do { ArenaScope messageScratch(ScratchBegin()); Core::Message::fn(PushFormat(messageScratch, __VA_ARGS__).data); } while (0)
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
#define STATIC_SHADER(NAME) Core::GPU::StaticShader{ STATIC_SHADER_D3D11(NAME), STATIC_SHADER_D3D12(NAME), STATIC_SHADER_SPIRV(NAME) }


#ifdef ENABLE_JOPES
#include <functional>
#include <future>
#include <taskflow/taskflow.hpp>
#endif

namespace Core {

    //////////////////////////////////////////////////////////////////////////
    // Basic
    //////////////////////////////////////////////////////////////////////////

#if LOG_LEVEL > 0

    namespace Log {

        CORE_API void Init(StringView client);
        CORE_API void Shutdown();

        CORE_API void Trace(const char* s);
        CORE_API void Info(const char* s);
        CORE_API void Warn(const char* s);
        CORE_API void Error(const char* s);
        CORE_API void Critical(const char* s);
    }

#endif

    // message box, waits for the user
    namespace Message {

        CORE_API void Error(const char* s);
        CORE_API void Warn(const char* s);
        CORE_API void Info(const char* s);
    }

    struct Timestep
    {
        float time;

        inline Timestep(float time = 0.0f) : time(time) {}
        inline operator float() const { return time; }
    };

    inline float Seconds(Timestep ts) { return ts.time; }
    inline float Milliseconds(Timestep ts) { return ts.time * 1000.0f; }

    struct Timer
    {
        double start;

        inline Timer();
    };

    CORE_API void Reset(Timer& timer);
    CORE_API float ElapsedSeconds(const Timer& timer);
    CORE_API float ElapsedMilliseconds(const Timer& timer);
    CORE_API float ElapsedMicroseconds(const Timer& timer);
    CORE_API float ElapsedNanoseconds(const Timer& timer);

    inline Timer::Timer() { Reset(*this); }

    namespace Random {

        CORE_API bool Bool();
        CORE_API int Int();
        CORE_API int Int(int min, int max);
        CORE_API uint32 Uint();
        CORE_API uint32 Uint(uint32 min, uint32 max);
        CORE_API uint64 Uint64();

        CORE_API float Float(); // Float ranges (0.0f, 1.0)
        CORE_API float Float(float min, float max);

        CORE_API double Double(); // Float ranges (0.0f, 1.0)
        CORE_API double Double(double min, double max);

        CORE_API PCG32& GetGenerator();
    }

    struct Random64
    {
        uint64 id = 0;

        CORE_API Random64();
        inline Random64(uint64 id) : id(id) {}
        Random64(const Random64&) = default;
        inline operator uint64() const { return id; }

        friend size_t HashValue(const Random64& v) { return HashValue(v.id); }
    };

    // Non-owning raw buffer
    struct Buffer
    {
        uint8* data = nullptr;
        uint64 size = 0;

        Buffer() = default;
        inline Buffer(uint64 size);
        inline Buffer(const void* data, uint64 pSize) : data((uint8*)data), size(pSize) {}
        Buffer(const Buffer&) = default;

        operator bool() const { return (bool)data; }
    };

    inline void ReleaseBuffer(Buffer& buffer)
    {
        MemFree(buffer.data);
        buffer.data = nullptr;
        buffer.size = 0;
    }

    inline void AllocateBuffer(Buffer& buffer, uint64 size)
    {
        ReleaseBuffer(buffer);
        buffer.data = (uint8*)MemAlloc(size);
        buffer.size = size;
    }

    inline Buffer::Buffer(uint64 size) { AllocateBuffer(*this, size); }

    inline Buffer CopyBuffer(Buffer other)
    {
        Buffer result(other.size);
        memcpy(result.data, other.data, other.size);
        return result;
    }

    template <typename T>
    inline T* BufferAs(Buffer buffer) { return (T*)buffer.data; }

#ifdef ENABLE_IMAGE_API

    struct CORE_API Image
    {
        Image(StringView filename, int desiredChannels = 4, bool flipVertically = false);
        Image(Buffer buffer, int desiredChannels = 4, bool flipVertically = false);
        Image(int width, int height, int channels, uint8* data);
        ~Image();

        Image(const Image&) = delete;
        Image& operator=(const Image&) = delete;

        Image(Image&& other) noexcept;
        Image& operator=(Image&& other) noexcept;

        uint8* data = nullptr;
        int width = 0;
        int height = 0;
        int channels = 0;
    };

    CORE_API bool GetImageInfo(StringView filePath, int& outWidth, int& outHeight, int& outChannels);
    CORE_API bool SaveAsPNG(StringView filePath, int width, int height, int channels, const void* data, int strideInBytes);
    CORE_API bool SaveAsJPG(StringView filePath, int width, int height, int channels, const void* data, int quality = 90);
    CORE_API bool SaveAsBMP(StringView filePath, int width, int height, int channels, const void* data);

    CORE_API bool IsValidImage(const Image& image);
    CORE_API void SetImageData(Image& image, uint8* data);
    CORE_API uint8* ExtractImageData(Image& image);

#endif

    //////////////////////////////////////////////////////////////////////////
    // Event
    //////////////////////////////////////////////////////////////////////////

    enum MouseKey : uint16
    {
        MouseKey_None,
        MouseKey_Button0, MouseKey_Button1, MouseKey_Button2, MouseKey_Button3, MouseKey_Button4, MouseKey_Button5, MouseKey_Button6, MouseKey_Button7,

        MouseKey_Count,

        MouseKey_Left = MouseKey_Button0,
        MouseKey_Right = MouseKey_Button1,
        MouseKey_Middle = MouseKey_Button2
    };

    enum Joystick : uint16
    {
        Joystick_None,
        Joystick_0, Joystick_1, Joystick_2, Joystick_3, Joystick_4, Joystick_5,
        Joystick_6, Joystick_7, Joystick_8, Joystick_9, Joystick_10, Joystick_11,
        Joystick_12, Joystick_13, Joystick_14, Joystick_15,

        Joystick_Count
    };

    enum GamepadButton : uint16
    {
        GamepadButton_None,
        GamepadButton_A, GamepadButton_B, GamepadButton_X, GamepadButton_Y,
        GamepadButton_LeftBumper, GamepadButton_RightBumper, GamepadButton_Back,
        GamepadButton_Start, GamepadButton_Guide, GamepadButton_LeftThumb, GamepadButton_RightThumb,
        GamepadButton_Up, GamepadButton_Right, GamepadButton_Down, GamepadButton_Left,

        GamepadButton_Count,

        GamepadButton_Cross = GamepadButton_A, GamepadButton_Circle = GamepadButton_B, GamepadButton_Square = GamepadButton_X, GamepadButton_Triangle = GamepadButton_Y
    };

    enum GamepadAxis : uint16
    {
        GamepadAxis_None,
        GamepadAxis_Left, GamepadAxis_Right,

        GamepadAxis_Count
    };

    enum Key : uint16
    {
        Key_None,
        Key_Space, Key_Apostrophe, Key_Comma, Key_Minus, Key_Period, Key_Slash,
        Key_D0, Key_D1, Key_D2, Key_D3, Key_D4, Key_D5, Key_D6, Key_D7, Key_D8, Key_D9,
        Key_Semicolon, Key_Equal,
        Key_A, Key_B, Key_C, Key_D, Key_E, Key_F, Key_G, Key_H, Key_I, Key_J, Key_K, Key_L, Key_M, Key_N, Key_O, Key_P, Key_Q, Key_R, Key_S, Key_T, Key_U, Key_V, Key_W, Key_X, Key_Y, Key_Z,
        Key_LeftBracket, Key_Backslash, Key_RightBracket, Key_GraveAccent,
        Key_World1, Key_World2,
        Key_Escape, Key_Enter, Key_Tab, Key_Backspace, Key_Insert, Key_Delete, Key_Right, Key_Left, Key_Down, Key_Up, Key_PageUp, Key_PageDown, Key_Home, Key_End, Key_CapsLock, Key_ScrollLock, Key_NumLock, Key_PrintScreen, Key_Pause,
        Key_F1, Key_F2, Key_F3, Key_F4, Key_F5, Key_F6, Key_F7, Key_F8, Key_F9, Key_F10, Key_F11, Key_F12, Key_F13, Key_F14, Key_F15, Key_F16, Key_F17, Key_F18, Key_F19, Key_F20, Key_F21, Key_F22, Key_F23, Key_F24, Key_F25,
        Key_KP0, Key_KP1, Key_KP2, Key_KP3, Key_KP4, Key_KP5, Key_KP6, Key_KP7, Key_KP8, Key_KP9,
        Key_KPDecimal, Key_KPDivide, Key_KPMultiply, Key_KPSubtract, Key_KPAdd, Key_KPEnter, Key_KPEqual,
        Key_LeftShift, Key_LeftControl, Key_LeftAlt, Key_LeftSuper, Key_RightShift, Key_RightControl, Key_RightAlt, Key_RightSuper, Key_Menu,

        Key_Count
    };

    struct Cursor
    {
        enum Mode : uint8
        {
            Mode_Normal,     // the regular arrow cursor
            Mode_Hidden,     // the cursor to become hidden when it is over a window but still want it to behave normally,
            Mode_Disabled    // unlimited mouse movement,This will hide the cursor and lock it to the specified window
        };

        Mode mode = Mode_Normal;
    };

    enum EventType
    {
        EventType_None,
        EventType_WindowClose, EventType_WindowResize, EventType_WindowDrop, EventType_WindowContentScale,
        EventType_WindowMaximize, EventType_WindowMinimized, EventType_WindowFocus, EventType_WindowThemeChange,
        EventType_KeyPressed, EventType_KeyReleased, EventType_KeyTyped,
        EventType_MouseMoved, EventType_MouseEnter, EventType_MouseScrolled,
        EventType_MouseButtonPressed, EventType_MouseButtonReleased,
        EventType_GamepadButtonPressed, EventType_GamepadButtonReleased, EventType_GamepadAxisMoved, EventType_GamepadConnected,
    };

#ifdef ENABLE_WINDOW_EVENTS

    struct Event
    {
        EventType type;

        union
        {
            struct { uint32 width, height; } windowResize;
            struct { const char** paths; int count; } windowDrop;
            struct { float x, y; } windowContentScale;
            struct { bool maximized; } windowMaximize;
            struct { bool minimized; } windowMinimized;
            struct { bool focused; } windowFocus;
            struct { bool light; uint32 accent; } windowThemeChange;
            struct { Key code; bool repeat; } keyPressed, keyReleased;
            struct { uint32 codePoint; } keyTyped;
            struct { float x, y; } mouseMoved;
            struct { bool entered; } mouseEnter;
            struct { float x, y; } mouseScrolled;
            struct { MouseKey button; } mouseButtonPressed, mouseButtonReleased;
            struct { Joystick id; GamepadButton button; } gamepadButtonPressed, gamepadButtonReleased;
            struct { Joystick id; GamepadAxis axis; float x, y; } gamepadAxisMoved;
            struct { Joystick id; bool connected; } gamepadConnected;
        };
    };

#endif // ENABLE_WINDOW_EVENTS


    namespace Input {

        CORE_API bool IsKeyPressed(Key key);
        CORE_API bool IsKeyReleased(Key key);
        CORE_API bool IsKeyDown(Key key);
        CORE_API bool IsKeyUp(Key key);

        CORE_API bool IsMouseButtonPressed(MouseKey button);
        CORE_API bool IsMouseButtonReleased(MouseKey button);
        CORE_API bool IsMouseButtonDown(MouseKey button);
        CORE_API bool IsMouseButtonUp(MouseKey button);
        CORE_API Math::float2 GetMousePosition();
        CORE_API float GetMouseX();
        CORE_API float GetMouseY();

        CORE_API bool IsGamepadButtonPressed(Joystick id, GamepadButton button);
        CORE_API bool IsGamepadButtonReleased(Joystick id, GamepadButton button);
        CORE_API bool IsGamepadButtonDown(Joystick id, GamepadButton button);
        CORE_API bool IsGamepadButtonUp(Joystick id, GamepadButton button);
        CORE_API Math::float2 GetGamepadLeftAxis(Joystick id);
        CORE_API Math::float2 GetGamepadRightAxis(Joystick id);
        CORE_API void SetDeadZone(float value);

        CORE_API void SetCursorMode(Cursor::Mode mode);
        CORE_API Cursor::Mode GetCursorMode();

        CORE_API void BlockEventsUntilNextFrame();
        CORE_API bool IsEventsBlocked();
    }

    //////////////////////////////////////////////////////////////////////////
    // Window
    //////////////////////////////////////////////////////////////////////////

    struct SwapChainDesc
    {
        RHI::Format swapChainFormat = RHI::Format_RGBA8_UNORM;
        uint32 refreshRate = 0;
        uint32 swapChainBufferCount = 3;
        uint32 swapChainSampleCount = 1;
        uint32 swapChainSampleQuality = 0;
        uint32 maxFramesInFlight = 2;
        uint32 backBufferWidth = 0;
        uint32 backBufferHeight = 0;
        bool allowModeSwitch = true;
        bool vsync = true;

#if NVRHI_HAS_D3D11 || NVRHI_HAS_D3D12
        uint32 swapChainUsage = 0x00000010UL/* DXGI_USAGE_SHADER_INPUT */ | 0x00000020UL /* DXGI_USAGE_RENDER_TARGET_OUTPUT */;
#endif
    };

    struct WindowDesc
    {
        StringView title = "Hydra Engine"; // read by InitWindow, window.desc does not keep it
        uint32 width = 0, height = 0;
        int minWidth = -1, minHeight = -1;
        int maxWidth = -1, maxHeight = -1;
        float sizeRatio = 0.7f;			   // Percentage of screen size to use when width/height is 0
        bool resizeable = true;
        bool customTitlebar = false;
        bool decorated = true;
        bool centered = true;
        bool fullScreen = false;
        bool maximized = false;
        bool perMonitorDPIAware = true;
        bool scaleToMonitor = true;
        bool startVisible = true;
        bool setCallbacks = true;
        bool setJoystickCallback = false;

        SwapChainDesc swapChainDesc;
    };

    struct InputState
    {
        InputState()
        {
            for (bool& state : keyDownPrevFrame) state = true;
            for (bool& state : keyUpPrevFrame) state = true;
            for (bool& state : mouseButtonDownPrevFrame) state = true;
            for (bool& state : mouseButtonUpPrevFrame) state = true;

            for (auto& gamepad : gamepadButtonDownPrevFrame)
                for (bool& state : gamepad) state = true;
            for (auto& gamepad : gamepadButtonUpPrevFrame)
                for (bool& state : gamepad) state = true;
        }

        Cursor cursor;

        bool keyDownPrevFrame[Key_Count] = {};
        bool keyUpPrevFrame[Key_Count] = {};

        bool mouseButtonDownPrevFrame[MouseKey_Count] = {};
        bool mouseButtonUpPrevFrame[MouseKey_Count] = {};

        bool gamepadButtonDownPrevFrame[Joystick_Count][GamepadButton_Count] = {};
        bool gamepadButtonUpPrevFrame[Joystick_Count][GamepadButton_Count] = {};

        bool gamepadEventButtonDownPrevFrame[Joystick_Count][GamepadButton_Count] = {};
        bool gamepadEventButtonUpPrevFrame[Joystick_Count][GamepadButton_Count] = {};

        float deadZone = 0.1f;
    };

    // internal, sticks are in -1..1 with down positive
    struct GamepadState
    {
        bool buttons[GamepadButton_Count] = {};
        Math::float2 leftStick;
        Math::float2 rightStick;
    };

    constexpr uint32 c_MaxBackBuffers = 16;

    struct SwapChain
    {
        SwapChainDesc desc;
        void* windowHandle = nullptr;
        StaticArray<RHI::FramebufferHandle, c_MaxBackBuffers> swapChainFramebuffers;
        RHI::DeviceHandle nvrhiDevice;
        void* backend = nullptr; // owned by the graphics backend
        bool isVSync = false;
    };

    CORE_API RHI::Framebuffer* GetCurrentFramebuffer(const SwapChain& sc);
    CORE_API RHI::Framebuffer* GetFramebuffer(const SwapChain& sc, uint32 index);
    CORE_API void UpdateSwapChainSize(SwapChain& sc);

    CORE_API void ReleaseSwapChainFramebuffers(SwapChain& sc);
    CORE_API void CreateSwapChainFramebuffers(SwapChain& sc);

    // implemented by the active graphics backend
    CORE_API void DestroySwapChain(SwapChain* sc);
    CORE_API RHI::Texture* GetCurrentBackBuffer(const SwapChain& sc);
    CORE_API RHI::Texture* GetBackBuffer(const SwapChain& sc, uint32 index);
    CORE_API uint32 GetCurrentBackBufferIndex(const SwapChain& sc);
    CORE_API uint32 GetBackBufferCount(const SwapChain& sc);
    CORE_API void ResizeSwapChain(SwapChain& sc, uint32 width, uint32 height);
    CORE_API bool Present(SwapChain& sc);
    CORE_API bool BeginFrame(SwapChain& sc);


#ifdef ENABLE_WINDOW_EVENTS
    using WindowEventCallback = void (*)(const Event& event, void* userData);
#endif // ENABLE_WINDOW_EVENTS

    struct Window
    {
        bool isTitleBarHit = false; // set by the app while the mouse is over its custom title bar

        // Owned by the engine. Reading is fine, don't write. A window the app creates sets its own event callback
        void* handle = nullptr;
        WindowDesc desc;
        RHI::Framebuffer* framebuffer = nullptr; // back buffer of the frame, only set while the layers run
        SwapChain* swapChain = nullptr;
        void* platform = nullptr; // owned by the platform layer
        InputState inputData;
        bool closeRequested = false; // the user asked to close it, the app destroys its own windows
#ifdef ENABLE_WINDOW_EVENTS
        WindowEventCallback eventCallback = nullptr;
        void* eventUserData = nullptr;
#endif // ENABLE_WINDOW_EVENTS

        // the engine and Win32 keep the address of an open window
        Window() {}
        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        ~Window() { ASSERT(!handle); }
    };

    // don't open or close windows from an event callback
    CORE_API void InitWindow(Window& window, const WindowDesc& windowDesc);
    CORE_API void DestroyWindow(Window& window);
    CORE_API void SetWindowTitle(Window& window, StringView title);
    CORE_API void MaximizeWindow(Window& window);
    CORE_API void MinimizeWindow(Window& window);
    CORE_API void RestoreWindow(Window& window);
    CORE_API void ShowWindow(Window& window);
    CORE_API void HideWindow(Window& window);
    CORE_API void FocusWindow(Window& window);
    CORE_API void ToggleWindowFullScreen(Window& window);
    CORE_API bool IsWindowMaximized(const Window& window);
    CORE_API bool IsWindowMinimized(const Window& window);
    CORE_API bool IsWindowFocused(const Window& window);
    CORE_API Math::float2 GetWindowContentScale(const Window& window);
    CORE_API void UpdateWindowEvents(Window& window);

    void PollWindowEvents();
    void GetWindowClientSize(void* windowHandle, int& width, int& height);
    bool GetGamepadState(Joystick id, GamepadState& state);

    //////////////////////////////////////////////////////////////////////////
    // RHI
    //////////////////////////////////////////////////////////////////////////

    namespace GPU {

        constexpr uint32 c_MaxDeviceManagers = 8;

        struct DeviceInstanceDesc
        {
            bool enableDebugRuntime = false;
            bool enableWarningsAsErrors = false;
            bool enableGPUValidation = false; // DX12 only 
            bool headlessDevice = false;
            bool logBufferLifetime = false;
            bool enableHeapDirectlyIndexed = false; // Allows ResourceDescriptorHeap on DX12

            RHI::MessageCallback messageCallback; // D3D11 only. Without a function the engine logs the messages

#if NVRHI_HAS_VULKAN
            String vulkanLibraryName;
            Array<String> requiredVulkanInstanceExtensions;
            Array<String> requiredVulkanLayers;
            Array<String> optionalVulkanInstanceExtensions;
            Array<String> optionalVulkanLayers;
#endif
        };

        struct DeviceDesc : public DeviceInstanceDesc
        {
#if NVRHI_HAS_D3D11
            RHI::GraphicsAPI api = RHI::GraphicsAPI_D3D11;
#elif NVRHI_HAS_D3D12
            RHI::GraphicsAPI api = RHI::GraphicsAPI_D3D12;
#else
            RHI::GraphicsAPI api = RHI::GraphicsAPI_VULKAN;
#endif

            bool enableNvrhiValidationLayer = false;
            bool enableRayTracingExtensions = false;
            bool enableComputeQueue = false;
            bool enableCopyQueue = false;
            int adapterIndex = -1;

#if NVRHI_HAS_D3D11 || NVRHI_HAS_D3D12
            uint32 featureLevel = 0xb100 /* D3D_FEATURE_LEVEL_11_1 */;
#endif

#if NVRHI_HAS_VULKAN
            Array<String> requiredVulkanDeviceExtensions;
            Array<String> optionalVulkanDeviceExtensions;
            Array<size_t> ignoredVulkanValidationMessageLocations;
            void* physicalDeviceFeatures2Extensions = nullptr;
#endif
        };

        struct AdapterInfo
        {
            struct UUID { uint8 bytes[16]; };
            struct LUID { uint8 bytes[8]; };

            StringView name = ""; // in the arena given to EnumerateAdapters
            uint32 vendorID = 0;
            uint32 deviceID = 0;
            uint64 dedicatedVideoMemory = 0;

            UUID uuid = {};
            LUID luid = {};
            bool uuidValid = false;
            bool luidValid = false;

            //void* adapter = nullptr;
        };

        CORE_API void LogDeviceMessage(RHI::MessageSeverity severity, const char* messageText, void* userData);

        struct DeviceManager
        {
            DeviceDesc desc;
            void* backend = nullptr; // owned by the graphics backend
            bool isNvidia = false;
        };

        // implemented by the active graphics backend
        CORE_API bool CreateDevice(DeviceManager& dm); // reads dm.desc
        CORE_API void DestroyDevice(DeviceManager& dm); // also after a failed CreateDevice
        CORE_API SwapChain* CreateSwapChain(DeviceManager& dm, const SwapChainDesc& swapChainDesc, void* windowHandle);
        CORE_API bool EnumerateAdapters(Arena* arena, const DeviceInstanceDesc& desc, Slice<AdapterInfo>& outAdapters); // the adapters and names go in arena
        CORE_API RHI::Device* GetDevice(const DeviceManager& dm);
        CORE_API StringView GetRendererString(const DeviceManager& dm);

#if NVRHI_HAS_VULKAN
        CORE_API bool IsVulkanInstanceExtensionEnabled(const DeviceManager& dm, const char* extensionName);
        CORE_API bool IsVulkanDeviceExtensionEnabled(const DeviceManager& dm, const char* extensionName);
        CORE_API bool IsVulkanLayerEnabled(const DeviceManager& dm, const char* layerName);
        CORE_API void GetEnabledVulkanInstanceExtensions(const DeviceManager& dm, Array<String>& extensions);
        CORE_API void GetEnabledVulkanDeviceExtensions(const DeviceManager& dm, Array<String>& extensions);
        CORE_API void GetEnabledVulkanLayers(const DeviceManager& dm, Array<String>& layers);
#endif

        CORE_API DeviceManager* CreateDeviceManager(const DeviceDesc& desc);
        CORE_API DeviceManager* GetDeviceManager(uint32 index = 0);
        CORE_API RHI::DeviceHandle GetDevice(uint32 index = 0);
        CORE_API void TryCreateDefaultDevice();

        struct StaticShader
        {
            Buffer dxbc;
            Buffer dxil;
            Buffer spirv;
        };

        struct ShaderMacro
        {
            const char* name;
            const char* definition;
        };

        CORE_API RHI::ShaderHandle CreateStaticShader(RHI::Device* device, StaticShader staticShader, Slice<ShaderMacro> defines, const RHI::ShaderDesc& desc);
        CORE_API RHI::ShaderLibraryHandle CreateShaderLibrary(RHI::Device* device, StaticShader staticShader, Slice<ShaderMacro> defines);
    }


    //////////////////////////////////////////////////////////////////////////
    // Modules
    //////////////////////////////////////////////////////////////////////////

    // Use these callbacks in your module:
    // EXPORT void OnModuleLoaded() {}
    // EXPORT void OnModuleShutdown() {}

    namespace Modules {

        struct SharedLib
        {
            void* handle = nullptr;
        };

        void* OpenLib(StringView path) noexcept;
        void* GetSymbolAddress(void* handle, StringView name) noexcept;
        void CloseLib(void* handle) noexcept;
        StringView GetLibError(Arena* arena) noexcept;

        CORE_API SharedLib LoadLib(StringView filePath, bool decorations = false);
        CORE_API void UnloadLib(SharedLib& lib);
        CORE_API bool IsLibLoaded(const SharedLib& lib);
        CORE_API bool HasSymbol(const SharedLib& lib, StringView symbol) noexcept;
        CORE_API void* GetSymbol(const SharedLib& lib, StringView symbolName);

        template <typename T>
        inline T& GetVariable(const SharedLib& lib, StringView symbolName) { return *reinterpret_cast<T*>(GetSymbol(lib, symbolName)); }

        template <typename T>
        inline T* GetFunction(const SharedLib& lib, StringView symbolName)
        {
#       if (defined(__GNUC__) && __GNUC__ >= 8)
#           pragma GCC diagnostic push
#           pragma GCC diagnostic ignored "-Wcast-function-type"
#       endif
            return reinterpret_cast<T*>(GetSymbol(lib, symbolName));
#       if (defined(__GNUC__) && __GNUC__ >= 8)
#           pragma GCC diagnostic pop
#       endif
        }

        using ModuleHandle = uint64;

        struct ModuleData
        {
            Arena* arena; // lives as long as the module
            StringView name;
            SharedLib lib;

            uint32 loadOrder;
            bool shutDown = false;
            bool shuttingDown = false;
            inline static uint32 s_CurrentLoadOrder = 0;

            ModuleData() = delete;
            ModuleData(StringView filePath)
                : arena(ArenaAlloc({ .name = "module" })), name(PushString(arena, PathStem(filePath))), lib(LoadLib(filePath)), loadOrder(s_CurrentLoadOrder++) {}
            ModuleData(const ModuleData&) = delete;
            ModuleData& operator=(const ModuleData&) = delete;
            ~ModuleData() { UnloadLib(lib); ArenaRelease(arena); }
        };

        CORE_API bool LoadModule(StringView filePath);
        CORE_API bool IsModuleLoaded(ModuleHandle handle);
        CORE_API bool UnloadModule(ModuleHandle handle);
        CORE_API ModuleData* GetModuleData(ModuleHandle handle); // the pointer is valid until the module is unloaded
        void ShutdownModule(ModuleData& moduleData); // calls OnModuleShutdown once, keeps the library loaded
    }

    //////////////////////////////////////////////////////////////////////////
    // Profiler
    //////////////////////////////////////////////////////////////////////////
   
    namespace Profiler {

        struct CPURecord
        {
            StringView name;
            float lastWrite = 0.0f;
            int depth = 0;
            float delta = 0.0f;
            float time = 0.0f;
            float timeSum = 0.0;
        };


        // an open scope, kept by CPUBegin / GPUBegin until the matching end
        struct CPUMarker
        {
            int index = 0;
            float start = 0.0f;
        };

        struct CPUScope
        {
            StringView name;
            float start;
            int index = 0;

            CORE_API CPUScope(StringView pName);
            CORE_API ~CPUScope();
        };

#ifdef ENABLE_GPU_PROFILER
        struct GPURecord
        {
            StringView name;
            float lastWrite = 0.0f;
            int depth = 0;
            RHI::TimerQuery* tq[2] = {}; // one reference each
            int tqIndex = 0;

            float delta = 0.0f;
            float time = 0.0f;
            float timeSum = 0.0;
        };

        struct GPUMarker
        {
            RHI::Device* device = nullptr;
            RHI::CommandList* commandList = nullptr;
            int index = 0;
        };

        struct GPUScope
        {
            RHI::Device* device;
            RHI::CommandList* commandList;
            StringView name;
            int index = 0;

            CORE_API GPUScope(RHI::Device* pDevice, RHI::CommandList* pCommandList, StringView pName);
            CORE_API ~GPUScope();
        };

        CORE_API void GPUBegin(RHI::Device* pDevice, RHI::CommandList* pCommandList, StringView pName);
        CORE_API void GPUEnd();

#endif // ENABLE_GPU_PROFILER

        void BeginFrame();
        void EndFrame();
        CORE_API void CPUBegin(StringView pName);
        CORE_API void CPUEnd();
    }

    //////////////////////////////////////////////////////////////////////////
    // Layer
    //////////////////////////////////////////////////////////////////////////

    struct Layer
    {
        virtual ~Layer() = default;

        inline virtual void OnAttach() {}
        inline virtual void OnDetach() {}
        inline virtual void OnBegin(Timestep ts) {}
        inline virtual void OnUpdate(Timestep ts) {}
        inline virtual void OnEnd(Timestep ts) {}

#ifdef ENABLE_WINDOW_EVENTS
        inline virtual bool OnEvent(const Event& event) { return false; } // true stops the layers below
#endif // ENABLE_WINDOW_EVENTS
    };

    struct LayerStack
    {
        LayerStack() = default;

        ArenaArray<Layer*> layers;
        uint32 layerInsertIndex = 0;
    };

    //////////////////////////////////////////////////////////////////////////
    // Application
    //////////////////////////////////////////////////////////////////////////

    struct ApplicationCommandLineArgs
    {
        char** args = nullptr;
        int count = 0;

        inline const char* operator[](int index) const { ASSERT(index < count); return args[index]; }
    };

    struct ApplicationDesc
    {
        WindowDesc windowDesc;
        GPU::DeviceDesc deviceDesc;
        ApplicationCommandLineArgs commandLineArgs;
        StringView workingDirectory = ""; // the application copies the strings of its desc
        bool createDefaultDevice = true;
        bool pauseOnMinimize = true;
        bool pauseOnFocusLoss = false;
        bool allowMultipleWindows = true;
        int frameRateLimit = 0;
        uint32 workersNumber = HardwareThreadCount() - 1;
        StringView logFile = "Log.txt";
    };

    struct Stats
    {
        float CPUMainTime = 0;
        uint32 FPS = 0;
        float startupTime = 0;
    };

    namespace Jops {

        using JobFunction = void (*)(void* userData);

        struct MainThreadJob
        {
            JobFunction function = nullptr;
            void* userData = nullptr;
        };
    }

    struct ApplicationContext
    {
        ApplicationDesc applicationDesc;
        Arena* permanentArena = nullptr; // lives as long as the application
        Arena* jobArena = nullptr;       // main thread queue, only touched with mainThreadQueueMutex held
        Arena* frameArena = nullptr;     // cleared at the start of each frame, main thread only
        StaticArray<GPU::DeviceManager*, GPU::c_MaxDeviceManagers> managers;
        Window mainWindow;
        ArenaArray<Window*> windows; // every open window, not owned
        Window* inputWindow = &mainWindow; // last focused window, read by Input
       
        LayerStack layerStack;
        Map<Modules::ModuleHandle, Modules::ModuleData*> modules; // owned, nodes in permanentArena

        bool blockingEventsUntilNextFrame = false;

        // threads
#ifdef ENABLE_JOPES
        tf::Executor executor;
#endif // ENABLE_JOPES
        uint32 mainThreadMaxJobsPerFrame = 1;
        Queue<Jops::MainThreadJob> mainThreadQueue;
        Mutex mainThreadQueueMutex;

        // profiler
        ArenaArray<Profiler::CPURecord> cpuProfilerRecords; // only appended to, so the records never move
        Stack<Profiler::CPUMarker> cpuProfilerStack;
        int cpuProfilerRecordCount = 0;
        int cpuProfilerDepth = 0;
        int cpuProfilerIndex = 0;

#ifdef ENABLE_GPU_PROFILER
        ArenaArray<Profiler::GPURecord> gpuProfilerRecords; // only appended to, so the records never move
        Stack<Profiler::GPUMarker> gpuProfilerStack;
        int gpuProfilerRecordCount = 0;
        int gpuProfilerDepth = 0;
        int gpuProfilerIndex = 0;
#endif // ENABLE_GPU_PROFILER

        Stats appStats;
        bool running = true;
        float lastFrameTime = 0.0f;
        float frameTimestamp = 0.0f;
        float averageFrameTime = 0.0f;
        float averageTimeUpdateInterval = 0.5f;
        float frameTimeSum = 0.0f;
        double sleepBias = 0.0f;
        int numberOfAccumulatedFrames = 0;

        inline static bool s_ApplicationRunning = true;
        inline static bool s_IsProcessRunning = true;
        inline static ApplicationContext* s_Instance = nullptr;

        CORE_API ApplicationContext(const ApplicationDesc& desc);
        CORE_API ~ApplicationContext();
    };

    CORE_API void RunApplication(ApplicationContext& context);
    CORE_API ApplicationContext& GetAppContext();

    namespace Application {

        CORE_API void Restart();
        CORE_API void RestartProcess();
        CORE_API void Shutdown();
        CORE_API bool IsApplicationRunning();
        CORE_API bool IsProcessRunning();
        CORE_API void PushLayer(Layer* overlay);
        CORE_API void PushOverlay(Layer* layer);
        CORE_API void PopLayer(Layer* layer);
        CORE_API void PopOverlay(Layer* overlay);
        CORE_API double GetTime();
        CORE_API const Stats& GetStats();
        CORE_API const ApplicationDesc& GetApplicationDesc();
        CORE_API float GetAverageFrameTimeSeconds();
        CORE_API float GetLastFrameTime();
        CORE_API float GetTimestamp();
        CORE_API void SetFrameTimeUpdateInterval(float seconds);
        CORE_API void SetFrameRateLimit(int hz);
        CORE_API Window& GetWindow();
    }

    ApplicationContext* CreateApplication(ApplicationCommandLineArgs args);
    int Main(int argc, char** argv);

    //////////////////////////////////////////////////////////////////////////
    // Jops
    //////////////////////////////////////////////////////////////////////////

    namespace Jops {

#ifdef ENABLE_JOPES

        using Taskflow = tf::Taskflow;
        using Task = tf::Task;
        using Executor = tf::Executor;
        using Future = tf::Future<void>;

        CORE_API std::future<void> SubmitTask(const std::function<void()>& function);
        CORE_API Future RunTaskflow(Taskflow& taskflow);
        CORE_API void WaitForAll();

#endif // ENABLE_JOPES

        CORE_API void SetMainThreadMaxJobsPerFrame(uint32 max);
        CORE_API void SubmitToMainThread(JobFunction function, void* userData);  // userData must stay valid until the job runs. Jobs still queued at shutdown are dropped without running
    }

    //////////////////////////////////////////////////////////////////////////
    // Audio
    //////////////////////////////////////////////////////////////////////////

    namespace Audio {

        using DeviceCallback = void (*)(void* userData);
        bool RegisterDeviceCallback(DeviceCallback onDefaultDeviceChanged, void* userData);
        void UnregisterDeviceCallback();
    }

    namespace Http {

        enum HttpResult
        {
            HttpResult_Ok,
            HttpResult_InvalidArgument,
            HttpResult_ConnectFailed,
            HttpResult_SendFailed,
            HttpResult_BadStatus,
            HttpResult_ReadFailed,
            HttpResult_TooLarge,
            HttpResult_Incomplete,
            HttpResult_Cancelled,
        };

        CORE_API HttpResult HttpGet(
            Arena* arena,
            StringView host, 
            StringView path, 
            StringView headers, 
            StringView& body, 
            uint64 maxSize = ~uint64(0), 
            const volatile int32* cancel = nullptr // set with AtomicStore
        );
    }

    //////////////////////////////////////////////////////////////////////////
    // Utils
    //////////////////////////////////////////////////////////////////////////

    namespace FileSystem {

        enum AppDataType
        {
            AppDataType_Roaming,
            AppDataType_Local
        };

        enum FileWatcherEvent
        {
            FileWatcherEvent_None,
            FileWatcherEvent_Added,
            FileWatcherEvent_Removed,
            FileWatcherEvent_Modified,
            FileWatcherEvent_RenamedOldName,
            FileWatcherEvent_RenamedNewName,
            FileWatcherEvent_Overflow, // changes were lost, file is the watched target: rescan it
        };

        struct FileWatcher
        {
            using Callback = void (*)(StringView file, FileWatcherEvent event, void* userData);

            static constexpr size_t c_TargetCapacity = 4096; // Start fails for longer paths

            // internals
            char targetBuffer[c_TargetCapacity] = {};
            StringView target = ""; // in targetBuffer
            Thread thread;
            volatile int32 running = 0; // cleared by the thread when it exits
            Callback callback = nullptr;
            void* userData = nullptr;
            void* dirHandle = nullptr;
            void* stopEvent = nullptr;
            bool watchSubtree = false;

            // the thread keeps the address of a running watcher
            FileWatcher() {}
            FileWatcher(const FileWatcher&) = delete;
            FileWatcher& operator=(const FileWatcher&) = delete;
            CORE_API ~FileWatcher();
        };

        CORE_API void StartWatcher(FileWatcher& watcher, StringView target, bool watchSubtree, FileWatcher::Callback callback, void* userData);
        CORE_API void StopWatcher(FileWatcher& watcher);
        void WatchLoop(FileWatcher& watcher); // thread body

        enum PathType
        {
            PathType_None,
            PathType_File,
            PathType_Directory,
            PathType_Link,
        };

        enum CopyMode
        {
            CopyMode_Fail,
            CopyMode_Overwrite,
            CopyMode_Skip,
        };

        // platform. Paths are UTF-8, handles are null on failure
        CORE_API PathType GetPathType(StringView path);
        CORE_API bool Exists(StringView path);
        CORE_API bool IsDirectory(StringView path);
        CORE_API bool ListDirectory(Arena* arena, StringView path, Slice<StringView>& names);
        CORE_API bool MakeDirectory(StringView path);
        CORE_API bool RemovePath(StringView path); // a file, a link or an empty directory
        CORE_API bool CopySingleFile(StringView from, StringView to, bool overwrite);
        CORE_API bool Rename(StringView oldPath, StringView newPath);
        CORE_API bool SetWorkingDirectory(StringView path);
        CORE_API bool Open(StringView path);
        CORE_API void* OpenForRead(StringView path);
        CORE_API void* OpenForWrite(StringView path);
        CORE_API void* StandardOutput();
        CORE_API bool GetOpenFileSize(void* file, uint64& size);
        CORE_API bool ReadFromFile(void* file, void* data, size_t size);
        CORE_API bool WriteToFile(void* file, const void* data, size_t size);
        CORE_API void CloseFile(void* file);
        CORE_API uint32 LastError();
        CORE_API StringView GetAppDataPath(Arena* arena, StringView appName, AppDataType type = AppDataType_Roaming);
        CORE_API StringView ExecutablePath(Arena* arena);
        CORE_API bool IsValidExecutable(StringView data);
        CORE_API bool GetExecutableVersion(Arena* arena, StringView file, StringView& version);

        // common
        CORE_API bool CreateDirectories(StringView path);
        CORE_API bool Delete(StringView path);
        CORE_API bool Copy(StringView from, StringView to, CopyMode mode = CopyMode_Fail);
        CORE_API bool ReadBinaryFile(Arena* arena, StringView path, Slice<uint8>& data);
        CORE_API bool ReadBinaryFile(StringView path, Buffer buffer);
        CORE_API bool ReadTextFile(Arena* arena, StringView path, StringView& text);
        CORE_API bool WriteBinaryFile(StringView path, const void* data, size_t size);
        CORE_API bool ConvertBinaryToHeader(StringView inputPath, StringView outputPath, StringView arrayName);
        CORE_API bool GenerateFileWithReplacements(StringView input, StringView output, std::initializer_list<Pair<StringView, StringView>> replacements);
    }

    namespace FileDialog {

        // false on cancel or error. Filters are { name, "png,jpg" }
        CORE_API bool OpenFile(Arena* arena, std::initializer_list<Pair<StringView, StringView>> filters, StringView& path);
        CORE_API bool SaveFile(Arena* arena, std::initializer_list<Pair<StringView, StringView>> filters, StringView& path);
        CORE_API bool SelectFolder(Arena* arena, StringView& path);
    }

    namespace OS {

        struct FontInfo 
        {
            StringView filePath = "";
            uint16 xHeight = 0;
            uint16 designUnitsPerEm = 0;
        };

        enum AccentShade : uint8 
        { 
            AccentShade_Light3, 
            AccentShade_Light2, 
            AccentShade_Light1, 
            AccentShade_Base, 
            AccentShade_Dark1, 
            AccentShade_Dark2, 
            AccentShade_Dark3, 
            AccentShade_Count 
        };

        struct AccentPalette
        {
            uint32 colors[AccentShade_Count];
            uint32 operator[](AccentShade accentShade) const { return colors[accentShade]; }
        };

        CORE_API void QueryTheme(bool& light, uint32& accent);
        CORE_API AccentPalette QueryAccentPalette();

        CORE_API StringView QuerySystemFontFamilyName(Arena* arena);
        CORE_API FontInfo QueryFont(Arena* arena, StringView family, int weight, bool italic);
        CORE_API float FontSizeForXHeight(const FontInfo& fontInfo, float targetXHeightPx);

        CORE_API Slice<StringView> GetCommandLineUtf8(Arena* arena); // Windows, argv of main is not UTF-8
        CORE_API bool StartDetached(StringView executable); // runs it in its own directory
        CORE_API void SetEnvVar(const char* var, const char* value);
        CORE_API void RemoveEnvVar(const char* var);

        struct DateTime
        {
            int year, month, day;       // month and day start at 1
            int hour, minute, second;
            int weekDay;                // 0 is Sunday
        };

        CORE_API DateTime LocalTime(int64 unixSeconds);
        CORE_API void SleepSeconds(double seconds);
        CORE_API void Exit(int code);
        CORE_API void FillRandom(void* data, size_t size);
    }
}
