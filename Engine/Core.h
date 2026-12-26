#pragma once

#define NOMINMAX
#include "Core/Base.h"
#include <nvrhi/utils.h>
#include <nvrhi/common/core.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <format>
#include <functional>
#include <future>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>
#ifdef ENABLE_JOPES
#include <taskflow/taskflow.hpp>
#endif
// only the image, zip and file dialog APIs still use std::filesystem
#if defined(CORE_ENABLE_IMAGE_API) || defined(CORE_ENABLE_ZIP_API) || defined(CORE_ENABLE_FILE_DIALOG_API)
#include <filesystem>
#endif

using std::uint8_t;
using std::uint16_t;
using std::uint32_t;
using std::uint64_t;
using std::size_t;

namespace Math
{
    constexpr float pi = 3.14159265358979323846f;
    constexpr float two_pi = 6.28318530717958647692f;

    struct float2
    {
        float x = 0.0f;
        float y = 0.0f;

        constexpr float2() = default;
        constexpr float2(float v) : x(v), y(v) {}
        constexpr float2(float x, float y) : x(x), y(y) {}
    };

    struct float3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;

        constexpr float3() = default;
        constexpr float3(float v) : x(v), y(v), z(v) {}
        constexpr float3(float x, float y, float z) : x(x), y(y), z(z) {}
    };

    struct float4
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 0.0f;

        constexpr float4() = default;
        constexpr float4(float v) : x(v), y(v), z(v), w(v) {}
        constexpr float4(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}
    };

    struct int2
    {
        int x = 0;
        int y = 0;

        constexpr int2() = default;
        constexpr int2(int v) : x(v), y(v) {}
        constexpr int2(int x, int y) : x(x), y(y) {}
    };

    struct int3
    {
        int x = 0;
        int y = 0;
        int z = 0;

        constexpr int3() = default;
        constexpr int3(int v) : x(v), y(v), z(v) {}
        constexpr int3(int x, int y, int z) : x(x), y(y), z(z) {}
    };

    struct int4
    {
        int x = 0;
        int y = 0;
        int z = 0;
        int w = 0;

        constexpr int4() = default;
        constexpr int4(int v) : x(v), y(v), z(v), w(v) {}
        constexpr int4(int x, int y, int z, int w) : x(x), y(y), z(z), w(w) {}
    };

    struct bool2
    {
        bool x = false;
        bool y = false;

        constexpr bool2() = default;
        constexpr bool2(bool v) : x(v), y(v) {}
        constexpr bool2(bool x, bool y) : x(x), y(y) {}
    };

    struct bool3
    {
        bool x = false;
        bool y = false;
        bool z = false;

        constexpr bool3() = default;
        constexpr bool3(bool v) : x(v), y(v), z(v) {}
        constexpr bool3(bool x, bool y, bool z) : x(x), y(y), z(z) {}
    };

    struct bool4
    {
        bool x = false;
        bool y = false;
        bool z = false;
        bool w = false;

        constexpr bool4() = default;
        constexpr bool4(bool v) : x(v), y(v), z(v), w(v) {}
        constexpr bool4(bool x, bool y, bool z, bool w) : x(x), y(y), z(z), w(w) {}
    };

    constexpr float2 operator+(float2 a, float2 b) { return { a.x + b.x, a.y + b.y }; }
    constexpr float2 operator-(float2 a, float2 b) { return { a.x - b.x, a.y - b.y }; }
    constexpr float2 operator*(float2 a, float s) { return { a.x * s, a.y * s }; }
    constexpr float2 operator*(float s, float2 a) { return { a.x * s, a.y * s }; }
    constexpr float2 operator/(float2 a, float s) { return { a.x / s, a.y / s }; }
    constexpr float3 operator+(float3 a, float3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    constexpr float3 operator-(float3 a, float3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    constexpr float3 operator*(float3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
    constexpr float3 operator*(float s, float3 a) { return { a.x * s, a.y * s, a.z * s }; }
    constexpr float3 operator/(float3 a, float s) { return { a.x / s, a.y / s, a.z / s }; }
    constexpr float3& operator*=(float3& a, float s) { a.x *= s; a.y *= s; a.z *= s; return a; }
    constexpr float2& operator*=(float2& a, float s) { a.x *= s; a.y *= s; return a; }

    float abs(float v);
    float sin(float v);
    float cos(float v);
    float atan2(float y, float x);

    constexpr float min(float a, float b) { return b < a ? b : a; }
    constexpr float max(float a, float b) { return a < b ? b : a; }
    constexpr uint32_t min(uint32_t a, uint32_t b) { return b < a ? b : a; }
    constexpr uint32_t max(uint32_t a, uint32_t b) { return a < b ? b : a; }
    constexpr float clamp(float v, float lo, float hi) { return v < lo ? lo : (hi < v ? hi : v); }
    constexpr float2 clamp(float2 v, float2 lo, float2 hi) { return { clamp(v.x, lo.x, hi.x), clamp(v.y, lo.y, hi.y) }; }
    constexpr float3 clamp(float3 v, float3 lo, float3 hi) { return { clamp(v.x, lo.x, hi.x), clamp(v.y, lo.y, hi.y), clamp(v.z, lo.z, hi.z) }; }
    constexpr float lerp(float a, float b, float t) { return a + (b - a) * t; }

    constexpr float dot(float2 a, float2 b) { return a.x * b.x + a.y * b.y; }
    constexpr float dot(float3 a, float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    constexpr float3 cross(float3 a, float3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
    float length(float2 v);
    float length(float3 v);
    float2 normalize(float2 v);
    float3 normalize(float3 v);
}

namespace Core {

    //////////////////////////////////////////////////////////////////////////
    // Basic
    //////////////////////////////////////////////////////////////////////////

#if CORE_LOG_LEVEL > 0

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

    CORE_API void ErrorMessage(const char* s);

    template <typename EnumType>
    constexpr bool HasFlags(EnumType value, EnumType group)
    {
        using UnderlyingType = typename std::underlying_type<EnumType>::type;
        return (static_cast<UnderlyingType>(value) & static_cast<UnderlyingType>(group)) != 0;
    }

    template <typename... Args>
    constexpr size_t Hash(const Args&... args)
    {
        size_t seed = 0;
        (..., (seed ^= std::hash<std::decay_t<Args>>{}(args)+0x9e3779b9 + (seed << 6) + (seed >> 2)));
        return seed;
    }

    // Aligns 'size' up to the next multiple of 'alignment' (power of two).
    template<typename T>
    constexpr T AlignUp(T size, T alignment)
    {
        static_assert(std::is_integral<T>::value, "AlignUp() requires an integral type");
        CORE_ASSERT(size >= 0, "'size' must be non-negative");
        CORE_ASSERT(alignment != 0 && (alignment & (alignment - 1)) == 0, "Alignment must be a power of two");

        return (size + alignment - 1) & ~(alignment - 1);
    }

    template<typename T>
    using Scope = std::unique_ptr<T>;
    template<typename T, typename ... Args>
    constexpr Scope<T> CreateScope(Args&& ... args)
    {
        return std::make_unique<T>(std::forward<Args>(args)...);
    }

    template<typename T>
    using Ref = std::shared_ptr<T>;
    template<typename T, typename ... Args>
    constexpr Ref<T> CreateRef(Args&& ... args)
    {
        return std::make_shared<T>(std::forward<Args>(args)...);
    }

    struct Random64
    {
        uint64_t id;
        inline Random64() : id(s_UniformDistribution(s_Engine)) {}
        inline Random64(uint64_t id) : id(id) {}
        Random64(const Random64&) = default;
        inline operator uint64_t() const { return id; }

        inline static std::random_device s_RandomDevice;
        inline static std::mt19937_64 s_Engine{ s_RandomDevice() };
        inline static std::uniform_int_distribution<uint64_t> s_UniformDistribution{};
    };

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
        std::chrono::time_point<std::chrono::high_resolution_clock> start;

        inline Timer() { Reset(); }
        inline void Reset() { start = std::chrono::high_resolution_clock::now(); }
        inline float ElapsedSeconds() const { return std::chrono::duration_cast<std::chrono::duration<float>>(std::chrono::high_resolution_clock::now() - start).count(); }
        inline float ElapsedMilliseconds() const { return std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - start).count(); }
        inline float ElapsedMicroseconds() const { return std::chrono::duration<float, std::micro>(std::chrono::high_resolution_clock::now() - start).count(); }
        inline float ElapsedNanoseconds() const { return std::chrono::duration<float, std::nano>(std::chrono::high_resolution_clock::now() - start).count(); }
    };

    struct Random
    {
        static bool Bool()
        {
            static thread_local std::uniform_int_distribution<int> dist(0, 1);
            return dist(GetGenerator()) == 1;
        }

        static int Int()
        {
            static thread_local std::uniform_int_distribution<int> dist(std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
            return dist(GetGenerator());
        }

        static int Int(int min, int max)
        {
            std::uniform_int_distribution<int> dist(min, max);
            return dist(GetGenerator());
        }

        static uint32_t Uint()
        {
            static thread_local std::uniform_int_distribution<uint32_t> dist(std::numeric_limits<uint32_t>::min(), std::numeric_limits<uint32_t>::max());
            return dist(GetGenerator());
        }

        static uint32_t Uint(uint32_t min, uint32_t max)
        {
            std::uniform_int_distribution<uint32_t> dist(min, max);
            return dist(GetGenerator());
        }

        // Float ranges (0.0f, 1.0)
        static float Float()
        {
            static thread_local std::uniform_real_distribution<float> dist(0.0f, 1.0f);
            return dist(GetGenerator());
        }

        static float Float(float min, float max)
        {
            std::uniform_real_distribution<float> dist(min, max);
            return dist(GetGenerator());
        }

        // Float ranges (0.0f, 1.0)
        static double Double()
        {
            static thread_local std::uniform_real_distribution<double> dist(0.0, 1.0);
            return dist(GetGenerator());
        }

        static double Double(double min, double max)
        {
            std::uniform_real_distribution<double> dist(min, max);
            return dist(GetGenerator());
        }

        CORE_API static std::mt19937& GetGenerator()
        {
            static thread_local std::mt19937 generator = CreateSeededGenerator();
            return generator;
        }

        static std::mt19937 CreateSeededGenerator()
        {
            std::random_device rd;
            std::seed_seq seeds{
                rd(),
                rd(),
                static_cast<unsigned>(std::chrono::system_clock::now().time_since_epoch().count()),
                static_cast<unsigned>(reinterpret_cast<uintptr_t>(&seeds))
            };
            return std::mt19937(seeds);
        }
    };

    // Non-owning raw buffer
    struct Buffer
    {
        uint8_t* data = nullptr;
        uint64_t size = 0;

        Buffer() = default;

        inline Buffer(uint64_t size) { Allocate(size); }
        inline Buffer(const void* data, uint64_t pSize) : data((uint8_t*)data), size(pSize) {}
        Buffer(const Buffer&) = default;

        static Buffer Copy(Buffer other)
        {
            Buffer result(other.size);
            std::memcpy(result.data, other.data, other.size);
            return result;
        }

        inline void Allocate(uint64_t pSize)
        {
            Release();
            data = (uint8_t*)std::malloc(pSize);
            size = pSize;
        }

        inline void Release()
        {
            free(data);
            data = nullptr;
            size = 0;
        }

        template<typename T> T* As() { return (T*)data; }
        operator bool() const { return (bool)data; }
    };

    struct ScopedBuffer
    {
        ScopedBuffer(Buffer buffer) : buffer(buffer) {}
        ScopedBuffer(uint64_t size) : buffer(size) {}
        ~ScopedBuffer() { buffer.Release(); }

        uint8_t* Data() { return buffer.data; }
        uint64_t Size() { return buffer.size; }

        template<typename T> T* As() { return buffer.As<T>(); }
        operator bool() const { return buffer; }
        Buffer buffer;
    };

#ifdef CORE_ENABLE_IMAGE_API

    struct CORE_API Image
    {
        Image(const std::filesystem::path& filename, int desiredChannels = 4, bool flipVertically = false);
        Image(Buffer buffer, int desiredChannels = 4, bool flipVertically = false);
        Image(int width, int height, int channels, uint8_t* data);
        ~Image();

        Image(const Image&) = delete;
        Image& operator=(const Image&) = delete;

        Image(Image&& other) noexcept;
        Image& operator=(Image&& other) noexcept;

        static bool GetImageInfo(const std::filesystem::path& filePath, int& outWidth, int& outWeight, int& outChannels);
        static bool SaveAsPNG(const std::filesystem::path& filePath, int width, int height, int channels, const void* data, int strideInBytes);
        static bool SaveAsJPG(const std::filesystem::path& filePath, int width, int height, int channels, const void* data, int quality = 90);
        static bool SaveAsBMP(const std::filesystem::path& filePath, int width, int height, int channels, const void* data);

        bool isValid() const { return data != nullptr; }
        int GetWidth() const { return width; }
        int GetHeight() const { return height; }
        int GetChannels() const { return channels; }
        unsigned char* GetData() const { return data; }
        void SetData(uint8_t* data);
        uint8_t* ExtractData();

        uint8_t* data = nullptr;
        int width = 0;
        int height = 0;
        int channels = 0;
    };

#endif

    //////////////////////////////////////////////////////////////////////////
    // Event
    //////////////////////////////////////////////////////////////////////////


    using MouseCode = uint16_t;
    namespace MouseKey
    {
        enum Code : MouseCode
        {
            None,
            Button0, Button1, Button2, Button3, Button4, Button5, Button6, Button7,

            Count,

            Left = Button0,
            Right = Button1,
            Middle = Button2
        };

    }

    using JoystickCode = uint16_t;
    namespace Joystick
    {
        enum Code : JoystickCode
        {
            None,
            Joystick0, Joystick1, Joystick2, Joystick3, Joystick4, Joystick5,
            Joystick6, Joystick7, Joystick8, Joystick9, Joystick10, Joystick11,
            Joystick12, Joystick13, Joystick14, Joystick15,

            Count
        };

    }

    using GamepadCode = uint16_t;
    namespace GamepadButton
    {
        enum Code : GamepadCode
        {
            None,
            A, B, X, Y,
            LeftBumper, RightBumper, Back,
            Start, Guide, LeftThumb, RightThumb,
            Up, Right, Down, Left,

            Count,

            Cross = A, Circle = B, Square = X, Triangle = Y
        };

    }

    using GamepadAxisCode = uint16_t;
    namespace GamepadAxis
    {
        enum Code : GamepadAxisCode
        {
            None,
            Left, Right,

            Count
        };

    }

    using KeyCode = uint16_t;
    namespace Key
    {
        enum Code : KeyCode
        {
            None,
            Space, Apostrophe, Comma, Minus, Period, Slash,
            D0, D1, D2, D3, D4, D5, D6, D7, D8, D9,
            Semicolon, Equal,
            A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
            LeftBracket, Backslash, RightBracket, GraveAccent,
            World1, World2,
            Escape, Enter, Tab, Backspace, Insert, Delete, Right, Left, Down, Up, PageUp, PageDown, Home, End, CapsLock, ScrollLock, NumLock, PrintScreen, Pause,
            F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12, F13, F14, F15, F16, F17, F18, F19, F20, F21, F22, F23, F24, F25,
            KP0, KP1, KP2, KP3, KP4, KP5, KP6, KP7, KP8, KP9,
            KPDecimal, KPDivide, KPMultiply, KPSubtract, KPAdd, KPEnter, KPEqual,
            LeftShift, LeftControl, LeftAlt, LeftSuper, RightShift, RightControl, RightAlt, RightSuper, Menu,

            Count
        };

    }

    using ModifierCode = uint8_t;
    namespace Modifier
    {
        enum Code : ModifierCode
        {
            None    = 0,
            Shift   = 1 << 0,
            Control = 1 << 1,
            Alt     = 1 << 2,
            Super   = 1 << 3,
        };

    }

    struct Cursor
    {
        enum class Mode : uint8_t
        {
            Normal,     // the regular arrow cursor
            Hidden,     // the cursor to become hidden when it is over a window but still want it to behave normally,
            Disabled    // unlimited mouse movement,This will hide the cursor and lock it to the specified window
        };

        Mode CursorMode = Mode::Normal;
    };

    enum class EventType
    {
        None,
        KeyPressed, KeyReleased, KeyTyped, KeyHeld,
        MouseButtonPressed, MouseButtonReleased, MouseMoved, MouseScrolled, MouseEnter,
        GamepadButtonPressed, GamepadButtonReleased, GamepadAxisMoved, GamepadConnected,
        WindowClose, WindowResize, WindowFocus, WindowMoved, WindowDrop, WindowContentScale, WindowMaximize, WindowMinimized,
        WindowThemeChange,
    };

    enum class EventCategory
    {
        None,
        Keyboard,
        Mouse,
        Gamepad,
        Window,
    };


#ifdef ENABLE_WINDOW_EVENTS

#define EVENT_CLASS_TYPE(type)  inline static EventType GetStaticType() { return EventType::type; }\
                                inline virtual EventType GetEventType() const override { return GetStaticType(); }\
                                inline virtual const char* GetName() const override { return #type; }

#define EVENT_CLASS_CATEGORY(category) inline virtual EventCategory GetCategory() const override { return EventCategory::category; }

    struct Event
    {
        bool handled = false;

        virtual ~Event() = default;
        virtual EventType GetEventType() const = 0;
        virtual EventCategory GetCategory() const = 0;
        virtual const char* GetName() const = 0;
        virtual String ToString() const { return GetName(); }
    };

    template<typename T, typename F>
    bool DispatchEvent(Event& event, const F& func)
    {
        if (event.GetEventType() == T::GetStaticType())
        {
            event.handled |= func(static_cast<T&>(event));
            return true;
        }
        return false;
    }


    //////////////////////////////////////////////////////////////////////////
    // Application Events
    //////////////////////////////////////////////////////////////////////////

    struct WindowResizeEvent : public Event
    {
        uint32_t width, height;

        WindowResizeEvent(uint32_t pWidth, uint32_t pHeight) : width(pWidth), height(pHeight) {}

        String ToString() const override
        {
            return formatString("WindowResizeEvent: %u, %u", width, height);
        }

        EVENT_CLASS_TYPE(WindowResize)
        EVENT_CLASS_CATEGORY(Window)
    };

    struct WindowCloseEvent : public Event
    {
        WindowCloseEvent() = default;

        EVENT_CLASS_TYPE(WindowClose)
        EVENT_CLASS_CATEGORY(Window)
    };

    struct WindowDropEvent : public Event
    {
        const char** paths;
        int count;

        WindowDropEvent(const char** pPaths, int pPathCount) : paths(pPaths), count(pPathCount) {}

        String ToString() const override
        {
            String text = "WindowDropEvent:\n";
            for (int i = 0; i < count; i++)
            {
                text += paths[i];
                text += "\n";
            }
            return text;
        }

        EVENT_CLASS_TYPE(WindowDrop)
        EVENT_CLASS_CATEGORY(Window)
    };

    struct WindowContentScaleEvent : public Event
    {
        float scaleX, scaleY;

        WindowContentScaleEvent(float sx, float sy) : scaleX(sx), scaleY(sy) {}

        String ToString() const override
        {
            return formatString("WindowContentScaleEvent: %f, %f", scaleX, scaleY);
        }

        EVENT_CLASS_TYPE(WindowContentScale)
        EVENT_CLASS_CATEGORY(Window)
    };

    struct WindowMaximizeEvent : public Event
    {
        bool maximized;

        WindowMaximizeEvent(bool pMaximized) : maximized(pMaximized) {}

        String ToString() const override
        {
            return formatString("WindowMaximizeEvent: %s", maximized ? "maximized" : "restored");
        }

        EVENT_CLASS_TYPE(WindowMaximize)
        EVENT_CLASS_CATEGORY(Window)
    };

    struct WindowMinimizeEvent : public Event
    {
        bool minimized;

        WindowMinimizeEvent(bool minimized) : minimized(minimized) {}

        String ToString() const override
        {
            return formatString("WindowMinimizeEvent: %s", minimized ? "true" : "false");
        }

        EVENT_CLASS_TYPE(WindowMinimized)
        EVENT_CLASS_CATEGORY(Window)
    };

    struct WindowFocusEvent : public Event
    {
        bool focused;

        WindowFocusEvent(bool focused) : focused(focused) {}

        String ToString() const override
        {
            return formatString("WindowFocusEvent: %s", focused ? "true" : "false");
        }

        EVENT_CLASS_TYPE(WindowFocus)
        EVENT_CLASS_CATEGORY(Window)
    };

    struct WindowThemeChangeEvent : public Event
    {
        bool light;
        uint32_t accent;

        WindowThemeChangeEvent(bool light, uint32_t accent)
            : light(light)
            , accent(accent) 
        {
        }

        String ToString() const override
        {
            return formatString("WindowThemeChangeEvent: %s", light ? "light" : "dark");
        }

        EVENT_CLASS_TYPE(WindowThemeChange)
        EVENT_CLASS_CATEGORY(Window)
    };

    //////////////////////////////////////////////////////////////////////////
    // Keybord Events
    //////////////////////////////////////////////////////////////////////////

    struct KeyPressedEvent : public Event
    {
        KeyCode keyCode;
        bool isRepeat;

        KeyPressedEvent(const KeyCode pKeycode, bool pIsRepeat = false) : keyCode(pKeycode), isRepeat(pIsRepeat) {}

        String ToString() const override
        {
            return formatString("KeyPressedEvent: %u (repeat = %s)", keyCode, isRepeat ? "true" : "false");
        }

        EVENT_CLASS_TYPE(KeyPressed)
        EVENT_CLASS_CATEGORY(Keyboard)
    };

    struct KeyReleasedEvent : public Event
    {
        KeyCode keyCode;

        KeyReleasedEvent(const KeyCode pKeyCode) : keyCode(pKeyCode) {}

        String ToString() const override
        {
            return formatString("KeyReleasedEvent: %u", keyCode);
        }

        EVENT_CLASS_CATEGORY(Keyboard)
        EVENT_CLASS_TYPE(KeyReleased)
    };

    struct KeyTypedEvent : public Event
    {
        uint32_t codePoint;

        KeyTypedEvent(const uint32_t pCodePoint) : codePoint(pCodePoint) {}

        String ToString() const override
        {
            return formatString("KeyTypedEvent: %c", (char)codePoint);
        }

        EVENT_CLASS_TYPE(KeyTyped)
        EVENT_CLASS_CATEGORY(Keyboard)
    };

    //////////////////////////////////////////////////////////////////////////
    // Mouse Events
    //////////////////////////////////////////////////////////////////////////	

    struct MouseMovedEvent : public Event
    {
        float x, y;

        MouseMovedEvent(const float pX, const float pY) : x(pX), y(pY) {}

        String ToString() const override
        {
            return formatString("MouseMovedEvent: %f, %f", x, y);
        }

        EVENT_CLASS_TYPE(MouseMoved)
        EVENT_CLASS_CATEGORY(Mouse)
    };

    struct MouseEnterEvent : public Event
    {
        bool entered;

        MouseEnterEvent(const bool pEntered) : entered(pEntered) {}

        String ToString() const override
        {
            return formatString("MouseEnterEvent: %d", entered);
        }

        EVENT_CLASS_TYPE(MouseEnter)
        EVENT_CLASS_CATEGORY(Mouse)
    };

    struct MouseScrolledEvent : public Event
    {
        float xOffset, yOffset;

        MouseScrolledEvent(const float pXOffset, const float pYOffset) : xOffset(pXOffset), yOffset(pYOffset) {}

        String ToString() const override
        {
            return formatString("MouseScrolledEvent: %f, %f", xOffset, yOffset);
        }

        EVENT_CLASS_TYPE(MouseScrolled)
        EVENT_CLASS_CATEGORY(Mouse)
    };

    struct MouseButtonPressedEvent : public Event
    {
        MouseCode button;

        MouseButtonPressedEvent(const MouseCode pButton) : button(pButton) {}

        String ToString() const override
        {
            return formatString("MouseButtonPressedEvent: %u", button);
        }

        EVENT_CLASS_TYPE(MouseButtonPressed)
        EVENT_CLASS_CATEGORY(Mouse)
    };

    struct MouseButtonReleasedEvent : public Event
    {
        MouseCode button;

        MouseButtonReleasedEvent(const MouseCode pButton) : button(pButton) {}

        String ToString() const override
        {
            return formatString("MouseButtonReleasedEvent: %u", button);
        }

        EVENT_CLASS_TYPE(MouseButtonReleased)
        EVENT_CLASS_CATEGORY(Mouse)
    };

    //////////////////////////////////////////////////////////////////////////
    // Gamepad Events
    //////////////////////////////////////////////////////////////////////////

    struct GamepadAxisMovedEvent : public Event
    {
        JoystickCode joystickId = 0;
        GamepadAxisCode axisCode;
        float x, y;

        GamepadAxisMovedEvent(JoystickCode joystickCode, GamepadAxisCode axisCode, const float pX, const float pY) : joystickId(joystickCode), axisCode(axisCode), x(pX), y(pY) {}

        String ToString() const override
        {
            return formatString("GamepadAxisMovedEvent: Joystick : %u, value : %f,%f", joystickId, x, y);
        }

        EVENT_CLASS_TYPE(GamepadAxisMoved)
        EVENT_CLASS_CATEGORY(Gamepad)
    };

    struct GamepadButtonPressedEvent : public Event
    {
        JoystickCode joystickCode;
        GamepadCode button;

        GamepadButtonPressedEvent(JoystickCode pJoystickCode, const GamepadCode pButton) : joystickCode(pJoystickCode), button(pButton) {}

        virtual String ToString() const override
        {
            return formatString("GamepadButtonPressedEvent: Joystick : %u, button : %u", joystickCode, button);
        }

        EVENT_CLASS_TYPE(GamepadButtonPressed)
        EVENT_CLASS_CATEGORY(Gamepad)
    };

    struct GamepadButtonReleasedEvent : public Event
    {
        JoystickCode joystickCode;
        GamepadCode button;

        GamepadButtonReleasedEvent(JoystickCode joystickCode, const GamepadCode button) : joystickCode(joystickCode), button(button) {}

        virtual String ToString() const override
        {
            return formatString("GamepadButtonReleasedEvent: Joystick : %u, button : %u", joystickCode, button);
        }

        EVENT_CLASS_TYPE(GamepadButtonReleased)
        EVENT_CLASS_CATEGORY(Gamepad)
    };

    struct GamepadConnectedEvent : public Event
    {
        JoystickCode joystickCode;
        bool connected;

        GamepadConnectedEvent(JoystickCode joystickCode, bool connected) : joystickCode(joystickCode), connected(connected) {}

        virtual String ToString() const override
        {
            return formatString("GamepadConnectedEvent: Joystick : %u, state : %s", joystickCode, connected ? "Connected" : "Disconnected");
        }

        EVENT_CLASS_TYPE(GamepadConnected)
        EVENT_CLASS_CATEGORY(Gamepad)
    };

    //////////////////////////////////////////////////////////////////////////
    // Input
    //////////////////////////////////////////////////////////////////////////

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

        CORE_API bool IsKeyPressed(KeyCode key);
        CORE_API bool IsKeyReleased(KeyCode key);
        CORE_API bool IsKeyDown(KeyCode key);
        CORE_API bool IsKeyUp(KeyCode key);

        CORE_API bool IsMouseButtonPressed(MouseCode button);
        CORE_API bool IsMouseButtonReleased(MouseCode button);
        CORE_API bool IsMouseButtonDown(MouseCode button);
        CORE_API bool IsMouseButtonUp(MouseCode button);
        CORE_API Pair<float, float> GetMousePosition();
        CORE_API float GetMouseX();
        CORE_API float GetMouseY();

        CORE_API bool IsGamepadButtonPressed(JoystickCode code, GamepadCode key);
        CORE_API bool IsGamepadButtonReleased(JoystickCode code, GamepadCode key);
        CORE_API bool IsGamepadButtonDown(JoystickCode code, GamepadCode key);
        CORE_API bool IsGamepadButtonUp(JoystickCode code, GamepadCode key);
        CORE_API Pair<float, float> GetGamepadLeftAxis(JoystickCode code);
        CORE_API Pair<float, float> GetGamepadRightAxis(JoystickCode code);
        CORE_API void SetDeadZoon(float value);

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
        uint32_t refreshRate = 0;
        uint32_t swapChainBufferCount = 3;
        uint32_t swapChainSampleCount = 1;
        uint32_t swapChainSampleQuality = 0;
        uint32_t maxFramesInFlight = 2;
        uint32_t backBufferWidth = 0;
        uint32_t backBufferHeight = 0;
        bool allowModeSwitch = true;
        bool vsync = true;

#if NVRHI_HAS_D3D11 || NVRHI_HAS_D3D12
        uint32_t swapChainUsage = 0x00000010UL/* DXGI_USAGE_SHADER_INPUT */ | 0x00000020UL /* DXGI_USAGE_RENDER_TARGET_OUTPUT */;
#endif
    };

    struct WindowDesc
    {
        String title = "Hydra Engine";
        String iconFilePath;
        uint32_t width = 0, height = 0;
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

        bool keyDownPrevFrame[Key::Count] = {};
        bool keyUpPrevFrame[Key::Count] = {};

        bool mouseButtonDownPrevFrame[MouseKey::Count] = {};
        bool mouseButtonUpPrevFrame[MouseKey::Count] = {};

        bool gamepadButtonDownPrevFrame[Joystick::Count][GamepadButton::Count] = {};
        bool gamepadButtonUpPrevFrame[Joystick::Count][GamepadButton::Count] = {};

        bool gamepadEventButtonDownPrevFrame[Joystick::Count][GamepadButton::Count] = {};
        bool gamepadEventButtonUpPrevFrame[Joystick::Count][GamepadButton::Count] = {};

        float deadZoon = 0.1f;
    };

    // internal, sticks are in -1..1 with down positive
    struct GamepadState
    {
        bool buttons[GamepadButton::Count] = {};
        Math::float2 leftStick;
        Math::float2 rightStick;
    };

    // implemented by the platform layer, together with Window, Application::GetTime and
    // Input::IsKeyDown, IsMouseButtonDown, GetMousePosition and SetCursorMode
    void PollWindowEvents();
    void GetWindowClientSize(void* windowHandle, int& width, int& height);
    bool GetGamepadState(JoystickCode id, GamepadState& state);

    struct SwapChain
    {
        SwapChainDesc desc;
        void* windowHandle = nullptr;
        Array<nvrhi::FramebufferHandle> swapChainFramebuffers;
        nvrhi::DeviceHandle nvrhiDevice;
        bool isVSync = false;

        virtual ~SwapChain() = default;

        CORE_API nvrhi::Framebuffer* GetCurrentFramebuffer();
        CORE_API nvrhi::Framebuffer* GetFramebuffer(uint32_t index);
        CORE_API void UpdateSize();

        CORE_API void ResetBackBuffers();
        CORE_API void ResizeBackBuffers();

        virtual nvrhi::Texture* GetCurrentBackBuffer() = 0;
        virtual nvrhi::Texture* GetBackBuffer(uint32_t index) = 0;
        virtual uint32_t GetCurrentBackBufferIndex() = 0;
        virtual uint32_t GetBackBufferCount() = 0;
        virtual void ResizeSwapChain(uint32_t width, uint32_t height) = 0;
        virtual bool Present() = 0;
        virtual bool BeginFrame() = 0;
    };


#ifdef ENABLE_WINDOW_EVENTS
    using WindowEventCallback = void (*)(Event& event, void* userData);
#endif // ENABLE_WINDOW_EVENTS

    struct Window
    {
        void* handle = nullptr;
        WindowDesc desc;
#ifdef ENABLE_WINDOW_EVENTS
        WindowEventCallback eventCallback = nullptr;
        void* eventUserData = nullptr;
#endif // ENABLE_WINDOW_EVENTS
        InputState inputData;
        bool isTitleBarHit = false;
        void* platform = nullptr; // owned by the platform layer
        SwapChain* swapChain = nullptr;

        CORE_API void Destroy();
        CORE_API void Init(const WindowDesc& windowDesc);
        CORE_API void* GetNativeHandle();
        CORE_API void SetTitle(StringView title);
        CORE_API void Maximize();
        CORE_API void Minimize();
        CORE_API void Restore();
        CORE_API bool IsMaximize();
        CORE_API bool IsMinimized();
        CORE_API bool IsFullScreen();
        CORE_API bool ToggleScreenState();
        CORE_API void Focus();
        CORE_API bool IsFocused();
        CORE_API void Show();
        CORE_API void Hide();
        CORE_API Pair<float, float> GetWindowContentScale();
        CORE_API void UpdateEvent();
        inline uint32_t GetWidth() const { return desc.width; }
        inline uint32_t GetHeight() const { return desc.height; }
    };

    //////////////////////////////////////////////////////////////////////////
    // RHI
    //////////////////////////////////////////////////////////////////////////

    namespace RHI {

        consteval uint8_t BackendCount()
        {
            uint8_t backendCount = 0;
#if NVRHI_HAS_D3D11
            backendCount++;
#endif
#if NVRHI_HAS_D3D12
            backendCount++;
#endif
#if NVRHI_HAS_VULKAN
            backendCount++;
#endif
            return backendCount;
        }

        struct DeviceInstanceDesc
        {
            bool enableDebugRuntime = false;
            bool enableWarningsAsErrors = false;
            bool enableGPUValidation = false; // DX12 only 
            bool headlessDevice = false;
            bool logBufferLifetime = false;
            bool enableHeapDirectlyIndexed = false; // Allows ResourceDescriptorHeap on DX12

#if NVRHI_HAS_VULKAN
            std::string vulkanLibraryName;
            std::vector<std::string> requiredVulkanInstanceExtensions;
            std::vector<std::string> requiredVulkanLayers;
            std::vector<std::string> optionalVulkanInstanceExtensions;
            std::vector<std::string> optionalVulkanLayers;
#endif
        };

        struct DeviceDesc : public DeviceInstanceDesc
        {
            std::array<nvrhi::GraphicsAPI, BackendCount()> api;

            bool enableNvrhiValidationLayer = false;
            bool enableRayTracingExtensions = false;
            bool enableComputeQueue = false;
            bool enableCopyQueue = false;
            int adapterIndex = -1;

#if NVRHI_HAS_D3D11 || NVRHI_HAS_D3D12
            uint32_t featureLevel = 0xb100 /* D3D_FEATURE_LEVEL_11_1 */;
#endif

#if NVRHI_HAS_VULKAN
            std::vector<std::string> requiredVulkanDeviceExtensions;
            std::vector<std::string> optionalVulkanDeviceExtensions;
            std::vector<size_t> ignoredVulkanValidationMessageLocations;
            void* physicalDeviceFeatures2Extensions = nullptr;
#endif

            inline DeviceDesc() { api.fill(nvrhi::GraphicsAPI(-1)); }
        };

        struct AdapterInfo
        {
            using UUID = std::array<uint8_t, 16>;
            using LUID = std::array<uint8_t, 8>;

            String name;
            uint32_t vendorID = 0;
            uint32_t deviceID = 0;
            uint64_t dedicatedVideoMemory = 0;

            std::optional<UUID> uuid;
            std::optional<LUID> luid;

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
            virtual bool EnumerateAdapters(Array<AdapterInfo>& outAdapters) = 0;
            virtual nvrhi::Device* GetDevice() const = 0;
            virtual StringView GetRendererString() const = 0;
            virtual bool CreateInstanceInternal() = 0;
            virtual bool CreateDevice() = 0;
            virtual void ReportLiveObjects() {}

#if NVRHI_HAS_VULKAN
            virtual bool IsVulkanInstanceExtensionEnabled(const char* extensionName) const { return false; }
            virtual bool IsVulkanDeviceExtensionEnabled(const char* extensionName) const { return false; }
            virtual bool IsVulkanLayerEnabled(const char* layerName) const { return false; }
            virtual void GetEnabledVulkanInstanceExtensions(std::vector<std::string>& extensions) const {}
            virtual void GetEnabledVulkanDeviceExtensions(std::vector<std::string>& extensions) const {}
            virtual void GetEnabledVulkanLayers(std::vector<std::string>& layers) const {}
#endif
        };

        CORE_API DeviceManager* CreateDeviceManager(const DeviceDesc& desc);
        CORE_API DeviceManager* GetDeviceManager(uint32_t index = 0);
        CORE_API nvrhi::DeviceHandle GetDevice(uint32_t index = 0);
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

        CORE_API nvrhi::ShaderHandle CreateStaticShader(nvrhi::Device* device, StaticShader staticShader, const Array<ShaderMacro>* pDefines, const nvrhi::ShaderDesc& desc);
        CORE_API nvrhi::ShaderLibraryHandle CreateShaderLibrary(nvrhi::Device* device, StaticShader staticShader, const Array<ShaderMacro>* pDefines);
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
            SharedLib& operator=(SharedLib&& other) noexcept { if (this != &other) std::swap(handle, other.handle); return *this; }

            explicit SharedLib(StringView filePath, bool decorations = false)
            {
                String finalPath(filePath);
                if (decorations)
                    finalPath += c_SharedLibExtension;

                handle = Open(finalPath.c_str());
                if (!handle)
                {
                    String error = GetError();
                    LOG_ERROR("SharedLib : Could not load library %s : %s", finalPath.c_str(), error.c_str());
                }
            }

            ~SharedLib() { if (handle) Close(handle); }

            bool IsLoaded() { return handle != nullptr; }
            bool HasSymbol(const char* symbol) const noexcept { return handle && symbol && *symbol && GetSymbolAddress(handle, symbol) != nullptr; }
            template<typename T> T& GetVariable(const char* symbolName) const { return *reinterpret_cast<T*>(GetSymbol(symbolName)); }
            void* GetSymbol(const char* symbolName) const
            {
                CORE_ASSERT(handle, "Modules::SharedLib::GetSymbol failed : The dynamic library handle is null");

                auto symbol = GetSymbolAddress(handle, symbolName);

                if (!symbol)
                {
                    String error = GetError();
                    LOG_ERROR("SharedLib::GetSymbol : Could not get symbol %s : %s", symbolName, error.c_str());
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
            static String GetError() noexcept;
        };

        using ModuleHandle = uint64_t;

        struct ModuleData
        {
            String name;
            SharedLib lib;

            uint32_t loadOrder;
            bool shutDown = false;
            inline static uint32_t currentLoadOrder = 0;

            ModuleData() = delete;
            ModuleData(StringView filePath) : name(pathStem(filePath)), lib(filePath), loadOrder(currentLoadOrder++) {}
        };

        CORE_API bool LoadModule(StringView filePath);
        CORE_API bool IsModuleLoaded(ModuleHandle handle);
        CORE_API bool UnloadModule(ModuleHandle handle);
        void ShutdownModule(ModuleData& moduleData); // calls OnModuleShutdown once, keeps the library loaded
        CORE_API Ref<ModuleData> GetModuleData(ModuleHandle handle);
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

        struct GPURecord
        {
            StringView name;
            float lastWrite = 0.0f;
            int depth = 0;
            nvrhi::TimerQueryHandle tq[2];
            int tqIndex = 0;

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

        struct GPUMarker
        {
            nvrhi::Device* device = nullptr;
            nvrhi::CommandList* commandList = nullptr;
            int index = 0;
        };

        struct CPUScope
        {
            StringView name;
            float start;
            int index = 0;

            CORE_API CPUScope(StringView pName);
            CORE_API ~CPUScope();
        };

        struct GPUScope
        {
            nvrhi::Device* device;
            nvrhi::CommandList* commandList;
            StringView name;
            int index = 0;

            CORE_API GPUScope(nvrhi::Device* pDevice, nvrhi::CommandList* pCommandList, StringView pName);
            CORE_API ~GPUScope();
        };

        void BeginFrame();
        void EndFrame();
        CORE_API void CPUBegin(StringView pName);
        CORE_API void CPUEnd();
        CORE_API void GPUBegin(nvrhi::Device* pDevice, nvrhi::CommandList* pCommandList, StringView pName);
        CORE_API void GPUEnd();
    }

    //////////////////////////////////////////////////////////////////////////
    // Layer
    //////////////////////////////////////////////////////////////////////////

    struct FrameInfo
    {
        Timestep ts;
        nvrhi::Framebuffer* fb;
    };

    struct Layer
    {
        virtual ~Layer() = default;

        inline virtual void OnAttach() {}
        inline virtual void OnDetach() {}
#ifdef ENABLE_WINDOW_EVENTS
        inline virtual void OnEvent(Event& event) {}
#endif // ENABLE_WINDOW_EVENTS
        inline virtual void OnBegin(const FrameInfo& info) {}
        inline virtual void OnUpdate(const FrameInfo& info) {}
        inline virtual void OnEnd(const FrameInfo& info) {}
    };

    struct LayerStack
    {
        LayerStack() = default;
        CORE_API void Clear();

        void PushLayer(Layer* layer);
        void PushOverlay(Layer* overlay);

        void PopLayer(Layer* layer);
        void PopOverlay(Layer* overlay);

        Layer** begin() { return layers.begin(); }
        Layer** end() { return layers.end(); }
        Layer* const* begin() const { return layers.begin(); }
        Layer* const* end() const { return layers.end(); }

        Array<Layer*> layers;
        uint32_t layerInsertIndex = 0;
    };

    //////////////////////////////////////////////////////////////////////////
    // Application
    //////////////////////////////////////////////////////////////////////////

    struct ApplicationCommandLineArgs
    {
        char** args = nullptr;
        int count = 0;

        inline const char* operator[](int index) const { CORE_ASSERT(index < count); return args[index]; }
    };

    struct ApplicationDesc
    {
        WindowDesc windowDesc;
        RHI::DeviceDesc deviceDesc;
        ApplicationCommandLineArgs commandLineArgs;
        String workingDirectory;
        bool createDefaultDevice = true;
        bool pauseOnMinimize = true;
        bool pauseOnFocusLoss = false;
        bool allowMultipleWindows = true;
        int frameRateLimit = 0;
        uint32_t workersNumber = std::thread::hardware_concurrency() - 1;
        String logFile = "Core";
    };

    struct Stats
    {
        float CPUMainTime = 0;
        uint32_t FPS = 0;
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
        Array<RHI::DeviceManager*> managers;
        Window mainWindow;
       
        LayerStack layerStack;
        HashMap<Modules::ModuleHandle, Ref<Modules::ModuleData>> modules;

        bool blockingEventsUntilNextFrame = false;

        // threads
#ifdef ENABLE_JOPES
        tf::Executor executor;
#endif // ENABLE_JOPES
        uint32_t mainThreadMaxJobsPerFrame = 1;
        Queue<Jops::MainThreadJob> mainThreadQueue;
        std::mutex mainThreadQueueMutex;

        // profiler
        Array<Profiler::CPURecord> cpuProfilerRecords;
        Stack<Profiler::CPUMarker> cpuProfilerStack;
        int cpuProfilerRecordCount = 0;
        int cpuProfilerDepth = 0;
        int cpuProfilerIndex = 0;

        Array<Profiler::GPURecord> gpuProfilerRecords;
        Stack<Profiler::GPUMarker> gpuProfilerStack;
        int gpuProfilerRecordCount = 0;
        int gpuProfilerDepth = 0;
        int gpuProfilerIndex = 0;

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
        CORE_API void SetMainThreadMaxJobsPerFrame(uint32_t max);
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

        enum class HttpResult
        {
            Ok,
            InvalidArgument,
            ConnectFailed,
            SendFailed,
            BadStatus,
            ReadFailed,
            TooLarge,
            Incomplete,
            Cancelled,
        };

        CORE_API HttpResult HttpGet(
            StringView host, 
            StringView path, 
            StringView headers, 
            String& body, 
            uint64_t maxSize = ~uint64_t(0), 
            const std::atomic<bool>* cancel = nullptr
        );
    }

    //////////////////////////////////////////////////////////////////////////
    // Utils
    //////////////////////////////////////////////////////////////////////////

    namespace FileSystem {

        enum class AppDataType
        {
            Roaming,
            Local
        };

        enum class FileWatcherEvent
        {
            None,
            Added,
            Removed,
            Modified,
            RenamedOldName,
            RenamedNewName,
        };

        struct FileWatcher
        {
            using Callback = void (*)(StringView file, FileWatcherEvent event, void* userData);

            // internals
            String target;
            std::thread thread;
            bool running = false;
            Callback callback = nullptr;
            void* userData = nullptr;
            void* dirHandle = nullptr;
            bool watchSubtree = false;

            CORE_API ~FileWatcher();

            CORE_API void Start(StringView target, bool watchSubtree, Callback callback, void* userData);
            CORE_API void Stop();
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
        CORE_API bool ListDirectory(StringView path, Array<String>& names);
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
        CORE_API String GetAppDataPath(StringView appName, AppDataType type = AppDataType::Roaming);
        CORE_API String ExecutablePath();
        CORE_API bool IsValidExecutable(StringView data);
        CORE_API bool GetExecutableVersion(StringView file, String& version);

        // common
        CORE_API bool CreateDirectories(StringView path);
        CORE_API bool Delete(StringView path);
        CORE_API bool Copy(StringView from, StringView to, CopyMode mode = CopyMode_Fail);
        CORE_API bool ReadBinaryFile(StringView path, Array<uint8>& data);
        CORE_API bool ReadBinaryFile(StringView path, Buffer buffer);
        CORE_API bool ReadTextFile(StringView path, String& text);
        CORE_API bool WriteBinaryFile(StringView path, const void* data, size_t size);
        CORE_API bool ConvertBinaryToHeader(StringView inputPath, StringView outputPath, StringView arrayName);
        CORE_API bool GenerateFileWithReplacements(StringView input, StringView output, std::initializer_list<Pair<StringView, StringView>> replacements);

#ifdef CORE_ENABLE_ZIP_API
        CORE_API bool ExtractZip(const std::filesystem::path& zipPath, const std::filesystem::path& outputDir);
#endif
    }

#ifdef CORE_ENABLE_FILE_DIALOG_API
    namespace FileDialog {

        CORE_API std::filesystem::path OpenFile(std::initializer_list<std::pair<std::string_view, std::string_view>> filters);
        CORE_API std::filesystem::path SaveFile(std::initializer_list<std::pair<std::string_view, std::string_view>> filters);
        CORE_API std::filesystem::path SelectFolder();
    }
#endif

    namespace OS {

        struct FontInfo 
        {
            String filePath;
            uint16_t xHeight = 0;
            uint16_t designUnitsPerEm = 0;
        };

        enum class AccentShade : uint8_t 
        { 
            Light3, 
            Light2, 
            Light1, 
            Base, 
            Dark1, 
            Dark2, 
            Dark3, 
            Count 
        };

        struct AccentPalette
        {
            uint32_t colors[(int)AccentShade::Count];
            uint32_t operator[](AccentShade accentShade) const { return colors[(int)accentShade]; }
        };

        CORE_API void QueryTheme(bool& light, uint32_t& accent);
        CORE_API AccentPalette QueryAccentPalette();

        CORE_API String QuerySystemFontFamilyName();
        CORE_API FontInfo QueryFont(StringView family, int weight, bool italic);
        CORE_API float FontSizeForXHeight(const FontInfo& fontInfo, float targetXHeightPx);

        CORE_API void GetCommandLineUtf8(Array<String>& arguments); // Windows, argv of main is not UTF-8
        CORE_API bool StartDetached(StringView executable); // runs it in its own directory
        CORE_API void SetEnvVar(const char* var, const char* value);
        CORE_API void RemoveEnvVar(const char* var);

        CORE_API void RefreshTimeZone();
        CORE_API std::tm LocalTime(std::time_t t);
    }
}

namespace std
{
    template<>
    struct hash<Core::Random64>
    {
        std::size_t operator()(const Core::Random64& uuid) const noexcept
        {
            return std::hash<uint64_t>{}(uuid.id);
        }
    };
}