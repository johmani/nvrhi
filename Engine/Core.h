#pragma once

#define NOMINMAX
#include "Core/Base.h"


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
        inline float Seconds() const { return time; }
        inline float Milliseconds() const { return time * 1000.0f; }
    };

    struct Timer
    {
        double start;

        inline Timer() { Reset(); }
        CORE_API void Reset();
        CORE_API float ElapsedSeconds() const;
        CORE_API float ElapsedMilliseconds() const;
        CORE_API float ElapsedMicroseconds() const;
        CORE_API float ElapsedNanoseconds() const;
    };

    struct Random
    {
        CORE_API static bool Bool();
        CORE_API static int Int();
        CORE_API static int Int(int min, int max);
        CORE_API static uint32 Uint();
        CORE_API static uint32 Uint(uint32 min, uint32 max);
        CORE_API static uint64 Uint64();

        // Float ranges (0.0f, 1.0)
        CORE_API static float Float();
        CORE_API static float Float(float min, float max);

        // Float ranges (0.0f, 1.0)
        CORE_API static double Double();
        CORE_API static double Double(double min, double max);

        CORE_API static PCG32& GetGenerator();
    };

    struct Random64
    {
        uint64 id = 0;

        CORE_API Random64();
        inline Random64(uint64 id) : id(id) {}
        Random64(const Random64&) = default;
        inline operator uint64() const { return id; }

        friend size_t hashValue(const Random64& v) { return hashValue(v.id); }
    };

    // Non-owning raw buffer
    struct Buffer
    {
        uint8* data = nullptr;
        uint64 size = 0;

        Buffer() = default;

        inline Buffer(uint64 size) { Allocate(size); }
        inline Buffer(const void* data, uint64 pSize) : data((uint8*)data), size(pSize) {}
        Buffer(const Buffer&) = default;

        static Buffer Copy(Buffer other)
        {
            Buffer result(other.size);
            memcpy(result.data, other.data, other.size);
            return result;
        }

        inline void Allocate(uint64 pSize)
        {
            Release();
            data = (uint8*)memAlloc(pSize);
            size = pSize;
        }

        inline void Release()
        {
            memFree(data);
            data = nullptr;
            size = 0;
        }

        template<typename T> T* As() { return (T*)data; }
        operator bool() const { return (bool)data; }
    };

    struct ScopedBuffer
    {
        ScopedBuffer(Buffer buffer) : buffer(buffer) {}
        ScopedBuffer(uint64 size) : buffer(size) {}
        ~ScopedBuffer() { buffer.Release(); }

        uint8* Data() { return buffer.data; }
        uint64 Size() { return buffer.size; }

        template<typename T> T* As() { return buffer.As<T>(); }
        operator bool() const { return buffer; }
        Buffer buffer;
    };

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

        static bool GetImageInfo(StringView filePath, int& outWidth, int& outHeight, int& outChannels);
        static bool SaveAsPNG(StringView filePath, int width, int height, int channels, const void* data, int strideInBytes);
        static bool SaveAsJPG(StringView filePath, int width, int height, int channels, const void* data, int quality = 90);
        static bool SaveAsBMP(StringView filePath, int width, int height, int channels, const void* data);

        bool IsValid() const { return data != nullptr; }
        int GetWidth() const { return width; }
        int GetHeight() const { return height; }
        int GetChannels() const { return channels; }
        unsigned char* GetData() const { return data; }
        void SetData(uint8* data);
        uint8* ExtractData();

        uint8* data = nullptr;
        int width = 0;
        int height = 0;
        int channels = 0;
    };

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

    // Only the member named like the type is valid, WindowClose has none
    struct Event
    {
        EventType type;

        union
        {
            struct { uint32 width, height; } windowResize;
            struct { const char** paths; int count; } windowDrop; // only valid during OnEvent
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

    struct String64
    {
        char data[64];
        inline operator StringView() const
        {
            size_t length = 0;
            while (length < sizeof(data) && data[length])
                length++;
            return StringView(data, length);
        }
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
        nvrhi::Format swapChainFormat = nvrhi::Format::RGBA8_UNORM;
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
        float sizeRatio = 0.7f;				    // Percentage of screen size to use when width/height is 0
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

    // internal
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

    // implemented by the platform layer, together with Window, Application::GetTime and
    // Input::IsKeyDown, IsMouseButtonDown, GetMousePosition and SetCursorMode
    void PollWindowEvents();
    void GetWindowClientSize(void* windowHandle, int& width, int& height);
    bool GetGamepadState(Joystick id, GamepadState& state);

    constexpr uint32 c_MaxBackBuffers = 16; // DXGI_MAX_SWAP_CHAIN_BUFFERS

    struct SwapChain
    {
        SwapChainDesc desc;
        void* windowHandle = nullptr;
        StaticArray<nvrhi::FramebufferHandle, c_MaxBackBuffers> swapChainFramebuffers;
        nvrhi::DeviceHandle nvrhiDevice;
        bool isVSync = false;

        virtual ~SwapChain() = default;

        CORE_API nvrhi::Framebuffer* GetCurrentFramebuffer();
        CORE_API nvrhi::Framebuffer* GetFramebuffer(uint32 index);
        CORE_API void UpdateSize();

        CORE_API void ResetBackBuffers();
        CORE_API void ResizeBackBuffers();

        virtual nvrhi::Texture* GetCurrentBackBuffer() = 0;
        virtual nvrhi::Texture* GetBackBuffer(uint32 index) = 0;
        virtual uint32 GetCurrentBackBufferIndex() = 0;
        virtual uint32 GetBackBufferCount() = 0;
        virtual void ResizeSwapChain(uint32 width, uint32 height) = 0;
        virtual bool Present() = 0;
        virtual bool BeginFrame() = 0;
    };


#ifdef ENABLE_WINDOW_EVENTS
    using WindowEventCallback = void (*)(const Event& event, void* userData);
#endif // ENABLE_WINDOW_EVENTS

    struct Window
    {
        bool isTitleBarHit = false; // set by the app while the mouse is over its custom title bar

        // Owned by the engine. Reading is fine, don't write. A window the app creates sets its own event callback
        void* handle = nullptr;
        WindowDesc desc;
        nvrhi::Framebuffer* framebuffer = nullptr; // back buffer of the frame, only set while the layers run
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

    //////////////////////////////////////////////////////////////////////////
    // RHI
    //////////////////////////////////////////////////////////////////////////

    namespace RHI {

        constexpr uint32 c_MaxDeviceManagers = 8;

        struct DeviceInstanceDesc
        {
            bool enableDebugRuntime = false;
            bool enableWarningsAsErrors = false;
            bool enableGPUValidation = false; // DX12 only 
            bool headlessDevice = false;
            bool logBufferLifetime = false;
            bool enableHeapDirectlyIndexed = false; // Allows ResourceDescriptorHeap on DX12

            nvrhi::MessageCallback messageCallback; // D3D11 only. Without a function the engine logs the messages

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
            nvrhi::GraphicsAPI api = nvrhi::GraphicsAPI::D3D11;
#elif NVRHI_HAS_D3D12
            nvrhi::GraphicsAPI api = nvrhi::GraphicsAPI::D3D12;
#else
            nvrhi::GraphicsAPI api = nvrhi::GraphicsAPI::VULKAN;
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

        CORE_API void LogDeviceMessage(nvrhi::MessageSeverity severity, const char* messageText, void* userData);

        struct DeviceManager
        {
            DeviceDesc desc;
            bool isNvidia = false;
            bool instanceCreated = false;

            CORE_API virtual ~DeviceManager() = default;
            CORE_API bool CreateDevice(const DeviceDesc& desc);
            CORE_API bool CreateInstance(const DeviceInstanceDesc& desc);
            virtual SwapChain* CreateSwapChain(const SwapChainDesc& swapChainDesc, void* windowHandle) = 0;
            virtual bool EnumerateAdapters(Arena* arena, Slice<AdapterInfo>& outAdapters) = 0; // the adapters and names go in arena
            virtual nvrhi::Device* GetDevice() const = 0;
            virtual StringView GetRendererString() const = 0;
            virtual bool CreateInstanceInternal() = 0;
            virtual bool CreateDevice() = 0;
            virtual void ReportLiveObjects() {}

#if NVRHI_HAS_VULKAN
            virtual bool IsVulkanInstanceExtensionEnabled(const char* extensionName) const { return false; }
            virtual bool IsVulkanDeviceExtensionEnabled(const char* extensionName) const { return false; }
            virtual bool IsVulkanLayerEnabled(const char* layerName) const { return false; }
            virtual void GetEnabledVulkanInstanceExtensions(Array<String>& extensions) const {}
            virtual void GetEnabledVulkanDeviceExtensions(Array<String>& extensions) const {}
            virtual void GetEnabledVulkanLayers(Array<String>& layers) const {}
#endif
        };

        CORE_API DeviceManager* CreateDeviceManager(const DeviceDesc& desc);
        CORE_API DeviceManager* GetDeviceManager(uint32 index = 0);
        CORE_API nvrhi::DeviceHandle GetDevice(uint32 index = 0);
        CORE_API void TryCreateDefaultDevice();

#if NVRHI_HAS_D3D11
        CORE_API DeviceManager* CreateD3D11();
#endif
#if NVRHI_HAS_D3D12
        CORE_API DeviceManager* CreateD3D12();
#endif
#if NVRHI_HAS_VULKAN

        CORE_API DeviceManager* CreateVULKAN();
#endif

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

        CORE_API nvrhi::ShaderHandle CreateStaticShader(nvrhi::Device* device, StaticShader staticShader, Slice<ShaderMacro> defines, const nvrhi::ShaderDesc& desc);
        CORE_API nvrhi::ShaderLibraryHandle CreateShaderLibrary(nvrhi::Device* device, StaticShader staticShader, Slice<ShaderMacro> defines);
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
            void* handle{ nullptr };

            SharedLib(const SharedLib&) = delete;
            SharedLib& operator=(const SharedLib&) = delete;

            SharedLib(SharedLib&& other) noexcept : handle(other.handle) { other.handle = nullptr; }
            SharedLib& operator=(SharedLib&& other) noexcept { if (this != &other) ::swap(handle, other.handle); return *this; }

            explicit SharedLib(StringView filePath, bool decorations = false)
            {
                ArenaScope scratch(ScratchBegin());
                const char* extension = decorations ? c_SharedLibExtension : "";
                StringView finalPath = PushFormat(scratch, "%.*s%s", (int)filePath.size(), filePath.data(), extension);

                handle = Open(finalPath.data());
                if (!handle)
                {
                    StringView error = GetError(scratch);
                    LOG_ERROR("SharedLib : Could not load library %s : %s", finalPath.data(), error.data());
                }
            }

            ~SharedLib() { if (handle) Close(handle); }

            bool IsLoaded() { return handle != nullptr; }
            bool HasSymbol(const char* symbol) const noexcept { return handle && symbol && *symbol && GetSymbolAddress(handle, symbol) != nullptr; }
            template<typename T> T& GetVariable(const char* symbolName) const { return *reinterpret_cast<T*>(GetSymbol(symbolName)); }
            void* GetSymbol(const char* symbolName) const
            {
                ASSERT(handle, "Modules::SharedLib::GetSymbol failed : The dynamic library handle is null");

                auto symbol = GetSymbolAddress(handle, symbolName);

                if (!symbol)
                {
                    ArenaScope scratch(ScratchBegin());
                    StringView error = GetError(scratch);
                    LOG_ERROR("SharedLib::GetSymbol : Could not get symbol %s : %s", symbolName, error.data());
                }

                return symbol;
            }

            template<typename T>
            T* GetFunction(const char* symbolName) const
            {
#           if (defined(__GNUC__) && __GNUC__ >= 8)
#               pragma GCC diagnostic push
#               pragma GCC diagnostic ignored "-Wcast-function-type"
#           endif
                return reinterpret_cast<T*>(GetSymbol(symbolName));
#           if (defined(__GNUC__) && __GNUC__ >= 8)
#               pragma GCC diagnostic pop
#           endif
            }

            static void* Open(const char* path) noexcept;
            static void* GetSymbolAddress(void* handle, const char* name) noexcept;
            static void Close(void* handle) noexcept;
            static StringView GetError(Arena* arena) noexcept;
        };

        using ModuleHandle = uint64;

        struct ModuleData
        {
            Arena* arena; // lives as long as the module
            StringView name;
            SharedLib lib;

            uint32 loadOrder;
            bool shutDown = false;
            bool shuttingDown = false;
            inline static uint32 currentLoadOrder = 0;

            ModuleData() = delete;
            ModuleData(StringView filePath)
                : arena(ArenaAlloc({ .name = "module" })), name(PushString(arena, pathStem(filePath))), lib(filePath), loadOrder(currentLoadOrder++) {}
            ModuleData(const ModuleData&) = delete;
            ModuleData& operator=(const ModuleData&) = delete;
            ~ModuleData() { ArenaRelease(arena); }
        };

        CORE_API bool LoadModule(StringView filePath);
        CORE_API bool IsModuleLoaded(ModuleHandle handle);
        CORE_API bool UnloadModule(ModuleHandle handle);
        void ShutdownModule(ModuleData& moduleData); // calls OnModuleShutdown once, keeps the library loaded
        // the pointer is valid until the module is unloaded
        CORE_API ModuleData* GetModuleData(ModuleHandle handle);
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

#ifdef ENABLE_GPU_PROFILER
        struct GPURecord
        {
            StringView name;
            float lastWrite = 0.0f;
            int depth = 0;
            nvrhi::TimerQuery* tq[2] = {}; // one reference each
            int tqIndex = 0;

            float delta = 0.0f;
            float time = 0.0f;
            float timeSum = 0.0;
        };
#endif // ENABLE_GPU_PROFILER

        // an open scope, kept by CPUBegin / GPUBegin until the matching end
        struct CPUMarker
        {
            int index = 0;
            float start = 0.0f;
        };

#ifdef ENABLE_GPU_PROFILER
        struct GPUMarker
        {
            nvrhi::Device* device = nullptr;
            nvrhi::CommandList* commandList = nullptr;
            int index = 0;
        };
#endif // ENABLE_GPU_PROFILER

        struct CPUScope
        {
            StringView name;
            float start;
            int index = 0;

            CORE_API CPUScope(StringView pName);
            CORE_API ~CPUScope();
        };

#ifdef ENABLE_GPU_PROFILER
        struct GPUScope
        {
            nvrhi::Device* device;
            nvrhi::CommandList* commandList;
            StringView name;
            int index = 0;

            CORE_API GPUScope(nvrhi::Device* pDevice, nvrhi::CommandList* pCommandList, StringView pName);
            CORE_API ~GPUScope();
        };
#endif // ENABLE_GPU_PROFILER

        void BeginFrame();
        void EndFrame();
        CORE_API void CPUBegin(StringView pName);
        CORE_API void CPUEnd();
#ifdef ENABLE_GPU_PROFILER
        CORE_API void GPUBegin(nvrhi::Device* pDevice, nvrhi::CommandList* pCommandList, StringView pName);
        CORE_API void GPUEnd();
#endif // ENABLE_GPU_PROFILER
    }

    //////////////////////////////////////////////////////////////////////////
    // Layer
    //////////////////////////////////////////////////////////////////////////

    struct Layer
    {
        virtual ~Layer() = default;

        inline virtual void OnAttach() {}
        inline virtual void OnDetach() {}
#ifdef ENABLE_WINDOW_EVENTS
        inline virtual bool OnEvent(const Event& event) { return false; } // true stops the layers below
#endif // ENABLE_WINDOW_EVENTS
        inline virtual void OnBegin(Timestep ts) {}
        inline virtual void OnUpdate(Timestep ts) {}
        inline virtual void OnEnd(Timestep ts) {}
    };

    // Layers come first, then overlays. The stack deletes what is still on it in Clear
    struct LayerStack
    {
        LayerStack() = default;
        CORE_API void Clear();

        void PushLayer(Layer* layer);
        void PushOverlay(Layer* overlay);

        void PopLayer(Layer* layer);
        void PopOverlay(Layer* overlay);

        void Remove(Layer* layer); // without OnDetach

        ArenaArray<Layer*> layers; // loop by index, a layer may push or pop from its callbacks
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
        RHI::DeviceDesc deviceDesc;
        ApplicationCommandLineArgs commandLineArgs;
        StringView workingDirectory = ""; // the application copies the strings of its desc
        bool createDefaultDevice = true;
        bool pauseOnMinimize = true;
        bool pauseOnFocusLoss = false;
        bool allowMultipleWindows = true;
        int frameRateLimit = 0;
        uint32 workersNumber = hardwareThreadCount() - 1;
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
        StaticArray<RHI::DeviceManager*, RHI::c_MaxDeviceManagers> managers;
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
        CORE_API void Run();
    };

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

#endif // ENABLE_JOPES
#ifdef ENABLE_JOPES
        CORE_API std::future<void> SubmitTask(const std::function<void()>& function);
        CORE_API Future RunTaskflow(Taskflow& taskflow);
        CORE_API void WaitForAll();
#endif // ENABLE_JOPES
        CORE_API void SetMainThreadMaxJobsPerFrame(uint32 max);
        // userData must stay valid until the job runs. Jobs still queued at shutdown are dropped without running
        CORE_API void SubmitToMainThread(JobFunction function, void* userData);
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
            const volatile int32* cancel = nullptr // set with atomicStore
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

            CORE_API void Start(StringView target, bool watchSubtree, Callback callback, void* userData);
            CORE_API void Stop();
            void Watch(); // thread body
        };

        enum PathType
        {
            PathType_None,
            PathType_File,
            PathType_Directory,
            PathType_Link,
        };

        // what Copy does with a file that already exists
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
