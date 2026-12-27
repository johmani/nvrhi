#pragma once

//////////////////////////////////////////////////////////////////////////
// Includes
//////////////////////////////////////////////////////////////////////////

#include <stdarg.h>
#include <initializer_list>

//////////////////////////////////////////////////////////////////////////
// Assert
//////////////////////////////////////////////////////////////////////////

#ifdef NDEBUG
#define CORE_ASSERT(...) ((void)0)
#else
void coreAssertFail(const char* expression, const char* file, int line);
#define CORE_ASSERT(...) ((__VA_ARGS__) ? (void)0 : coreAssertFail(#__VA_ARGS__, __FILE__, __LINE__))
#endif

// For code that cannot be reached
#ifdef _MSC_VER
#define CORE_UNREACHABLE() __assume(0)
#else
#define CORE_UNREACHABLE() __builtin_unreachable()
#endif

//////////////////////////////////////////////////////////////////////////
// Types
//////////////////////////////////////////////////////////////////////////

typedef signed char int8;
typedef unsigned char uint8;
typedef short int16;
typedef unsigned short uint16;
typedef int int32;
typedef unsigned int uint32;
#if defined(_MSC_VER)
typedef long long int64;
typedef unsigned long long uint64;
typedef unsigned long long size_t;
typedef long long ptrdiff_t;
#else
typedef __INT64_TYPE__ int64;
typedef __UINT64_TYPE__ uint64;
typedef __SIZE_TYPE__ size_t;
typedef __PTRDIFF_TYPE__ ptrdiff_t;
#endif
typedef unsigned char byte;
typedef uint64 uintptr;

constexpr uint32 c_MaxUint32 = ~uint32(0);

static_assert(sizeof(int8) == 1 && sizeof(uint8) == 1);
static_assert(sizeof(int16) == 2 && sizeof(uint16) == 2 && sizeof(int32) == 4 && sizeof(uint32) == 4);
static_assert(sizeof(int64) == 8 && sizeof(uint64) == 8 && sizeof(void*) == 8 && sizeof(size_t) == 8);

typedef decltype(nullptr) NullPtr;

//////////////////////////////////////////////////////////////////////////
// Compiler intrinsics and macros
//////////////////////////////////////////////////////////////////////////

#if defined(_MSC_VER)
extern "C"
{
    long _InterlockedIncrement(long volatile*);
    long _InterlockedDecrement(long volatile*);
    long _InterlockedCompareExchange(long volatile*, long, long);
    long _InterlockedExchange(long volatile*, long);
#if defined(_M_X64)
    void _mm_pause(void);
#elif defined(_M_ARM64)
    void __yield(void);
#endif
}
#pragma intrinsic(_InterlockedIncrement, _InterlockedDecrement, _InterlockedCompareExchange, _InterlockedExchange)
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

//////////////////////////////////////////////////////////////////////////
// Threading: atomics, Mutex, Thread
//////////////////////////////////////////////////////////////////////////

inline uint32 atomicIncrement(volatile uint32* ptr)
{
#if defined(_MSC_VER)
    static_assert(sizeof(uint32) == sizeof(long), "expected 32-bit long");
    return (uint32)_InterlockedIncrement(reinterpret_cast<volatile long*>(ptr));
#else
    return __atomic_add_fetch(ptr, 1u, __ATOMIC_SEQ_CST);
#endif
}

inline uint32 atomicDecrement(volatile uint32* ptr)
{
#if defined(_MSC_VER)
    static_assert(sizeof(uint32) == sizeof(long), "expected 32-bit long");
    return (uint32)_InterlockedDecrement(reinterpret_cast<volatile long*>(ptr));
#else
    return __atomic_sub_fetch(ptr, 1u, __ATOMIC_SEQ_CST);
#endif
}

inline bool atomicCompareExchange(volatile int32* ptr, int32 expected, int32 desired)
{
#if defined(_MSC_VER)
    static_assert(sizeof(int32) == sizeof(long), "expected 32-bit long");
    return (int32)_InterlockedCompareExchange(reinterpret_cast<volatile long*>(ptr), (long)desired, (long)expected) == expected;
#else
    return __atomic_compare_exchange_n(ptr, &expected, desired, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
#endif
}

inline void atomicStore(volatile int32* ptr, int32 value)
{
#if defined(_MSC_VER)
    static_assert(sizeof(int32) == sizeof(long), "expected 32-bit long");
    _InterlockedExchange(reinterpret_cast<volatile long*>(ptr), (long)value);
#else
    __atomic_store_n(ptr, value, __ATOMIC_SEQ_CST);
#endif
}

inline int32 atomicLoad(const volatile int32* ptr)
{
#if defined(_MSC_VER)
    return *ptr;
#else
    return __atomic_load_n(ptr, __ATOMIC_SEQ_CST);
#endif
}

inline void cpuPause()
{
#if defined(_MSC_VER)
#if defined(_M_X64) || defined(_M_IX86)
    _mm_pause();
#elif defined(_M_ARM64)
    __yield();
#endif
#elif defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#elif defined(__aarch64__)
    __asm__ __volatile__("yield");
#endif
}

struct Mutex
{
    volatile int32 state = 0;

    Mutex() {}
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;

    void lock() { while (!atomicCompareExchange(&state, 0, 1)) cpuPause(); }
    void unlock() { atomicStore(&state, 0); }
};

struct LockGuard
{
    Mutex* mutex;
    LockGuard(Mutex& m) : mutex(&m) { mutex->lock(); }
    ~LockGuard() { mutex->unlock(); }
    LockGuard(const LockGuard&) = delete;
    LockGuard& operator=(const LockGuard&) = delete;
};

// must not move while running
struct Thread
{
    void* handle = nullptr;
    void (*function)(void*) = nullptr;
    void* userData = nullptr;

    Thread() {}
    Thread(const Thread&) = delete;
    Thread& operator=(const Thread&) = delete;
    ~Thread() { CORE_ASSERT(!handle); }

    void start(void (*inFunction)(void*), void* inUserData);
    void join(); // does nothing if not started
};

uint32 hardwareThreadCount();

//////////////////////////////////////////////////////////////////////////
// Memory
//////////////////////////////////////////////////////////////////////////

#ifdef CORE_NO_CRT
extern "C"
{
    void* memcpy(void*, const void*, size_t);
    void* memmove(void*, const void*, size_t);
    void* memset(void*, int, size_t);
    int memcmp(const void*, const void*, size_t);
    size_t strlen(const char*);
    int strcmp(const char*, const char*);
    float sqrtf(float);
    float sinf(float);
    float cosf(float);
    float atan2f(float, float);
    float fabsf(float);
}
#else
#include <math.h>
#include <string.h>
#endif

struct PlacementTag {};
inline void* operator new(size_t, PlacementTag, void* ptr) noexcept { return ptr; }
inline void operator delete(void*, PlacementTag, void*) noexcept {}

void* memAlloc(size_t size);
void memFree(void* ptr);

//////////////////////////////////////////////////////////////////////////
// Utilities
//////////////////////////////////////////////////////////////////////////

template <class T> struct RemoveRef      { typedef T type; };
template <class T> struct RemoveRef<T&>  { typedef T type; };
template <class T> struct RemoveRef<T&&> { typedef T type; };

template <class A, class B> struct IsSame { static constexpr bool value = false; };
template <class A> struct IsSame<A, A> { static constexpr bool value = true; };

template <class T> constexpr typename RemoveRef<T>::type&& move(T&& t) noexcept { return static_cast<typename RemoveRef<T>::type&&>(t); }
template <class T> constexpr T&& forward(typename RemoveRef<T>::type& t) noexcept { return static_cast<T&&>(t); }
template <class T> constexpr void swap(T& a, T& b) { T t = ::move(a); a = ::move(b); b = ::move(t); }
inline int floorToInt(float v) { int i = (int)v; return i - (v < (float)i ? 1 : 0); }
inline int ceilToInt(float v) { int i = (int)v; return i + (v > (float)i ? 1 : 0); }

template <class T> constexpr const T& min(const T& a, const T& b) { return b < a ? b : a; }
template <class T> constexpr const T& max(const T& a, const T& b) { return a < b ? b : a; }

//////////////////////////////////////////////////////////////////////////
// Containers: Pair, Array, StaticArray
//////////////////////////////////////////////////////////////////////////

template <class A, class B>
struct Pair
{
    A first;
    B second;

    Pair() : first(), second() {}
    Pair(const A& a, const B& b) : first(a), second(b) {}
};

template <class T>
struct Array
{
    T* m_data = nullptr;
    size_t m_size = 0;
    size_t m_capacity = 0;

    Array() {}

    explicit Array(size_t n) { resize(n); }

    Array(size_t n, const T& v) { resize(n, v); }

    Array(const Array& o)
    {
        reserve(o.m_size);
        for (size_t i = 0; i < o.m_size; i++)
            new (PlacementTag{}, m_data + i) T(o.m_data[i]);
        m_size = o.m_size;
    }

    Array(Array&& o) noexcept : m_data(o.m_data), m_size(o.m_size), m_capacity(o.m_capacity)
    {
        o.m_data = nullptr;
        o.m_size = 0;
        o.m_capacity = 0;
    }

    Array(std::initializer_list<T> il)
    {
        reserve(il.size());
        for (const T& v : il)
            new (PlacementTag{}, m_data + m_size++) T(v);
    }

    ~Array()
    {
        clear();
        memFree(m_data);
    }

    Array& operator=(const Array& o)
    {
        if (this != &o)
        {
            clear();
            reserve(o.m_size);
            for (size_t i = 0; i < o.m_size; i++)
                new (PlacementTag{}, m_data + i) T(o.m_data[i]);
            m_size = o.m_size;
        }
        return *this;
    }

    Array& operator=(Array&& o) noexcept
    {
        if (this != &o)
        {
            clear();
            memFree(m_data);
            m_data = o.m_data;
            m_size = o.m_size;
            m_capacity = o.m_capacity;
            o.m_data = nullptr;
            o.m_size = 0;
            o.m_capacity = 0;
        }
        return *this;
    }

    bool operator==(const Array& o) const
    {
        if (m_size != o.m_size)
            return false;
        for (size_t i = 0; i < m_size; i++)
            if (!(m_data[i] == o.m_data[i]))
                return false;
        return true;
    }

    bool operator!=(const Array& o) const { return !(*this == o); }

    size_t size() const { return m_size; }
    size_t capacity() const { return m_capacity; }
    bool empty() const { return m_size == 0; }
    T* data() { return m_data; }
    const T* data() const { return m_data; }
    T* begin() { return m_data; }
    T* end() { return m_data + m_size; }
    const T* begin() const { return m_data; }
    const T* end() const { return m_data + m_size; }
    T& front() { CORE_ASSERT(m_size > 0); return m_data[0]; }
    const T& front() const { CORE_ASSERT(m_size > 0); return m_data[0]; }
    T& back() { CORE_ASSERT(m_size > 0); return m_data[m_size - 1]; }
    const T& back() const { CORE_ASSERT(m_size > 0); return m_data[m_size - 1]; }
    T& operator[](size_t i) { CORE_ASSERT(i < m_size); return m_data[i]; }
    const T& operator[](size_t i) const { CORE_ASSERT(i < m_size); return m_data[i]; }

    void reserve(size_t n)
    {
        static_assert(alignof(T) <= 16, "Array: over-aligned types are not supported");
        if (n <= m_capacity)
            return;
        CORE_ASSERT(n <= (size_t)-1 / sizeof(T));
        T* p = (T*)memAlloc(n * sizeof(T));
        for (size_t i = 0; i < m_size; i++)
        {
            new (PlacementTag{}, p + i) T(::move(m_data[i]));
            m_data[i].~T();
        }
        memFree(m_data);
        m_data = p;
        m_capacity = n;
    }

    void push_back(const T& v)
    {
        if (m_size == m_capacity)
        {
            T copy(v);
            reserve(m_capacity ? m_capacity * 2 : 4);
            new (PlacementTag{}, m_data + m_size++) T(::move(copy));
            return;
        }
        new (PlacementTag{}, m_data + m_size++) T(v);
    }

    void push_back(T&& v)
    {
        if (m_size == m_capacity)
        {
            T moved(::move(v));
            reserve(m_capacity ? m_capacity * 2 : 4);
            new (PlacementTag{}, m_data + m_size++) T(::move(moved));
            return;
        }
        new (PlacementTag{}, m_data + m_size++) T(::move(v));
    }

    T& emplace_back()
    {
        if (m_size == m_capacity)
            reserve(m_capacity ? m_capacity * 2 : 4);
        new (PlacementTag{}, m_data + m_size) T();
        return m_data[m_size++];
    }

    void pop_back()
    {
        CORE_ASSERT(m_size > 0);
        m_data[--m_size].~T();
    }

    // value is taken by copy, so it may refer to an element of this array
    void insert(size_t index, T value)
    {
        CORE_ASSERT(index <= m_size);
        push_back(::move(value));
        for (size_t i = m_size - 1; i > index; i--)
            ::swap(m_data[i], m_data[i - 1]);
    }

    void erase(size_t index)
    {
        CORE_ASSERT(index < m_size);
        for (size_t i = index + 1; i < m_size; i++)
            m_data[i - 1] = ::move(m_data[i]);
        pop_back();
    }

    void clear()
    {
        for (size_t i = 0; i < m_size; i++)
            m_data[i].~T();
        m_size = 0;
    }

    void resize(size_t n)
    {
        if (n < m_size)
        {
            for (size_t i = n; i < m_size; i++)
                m_data[i].~T();
        }
        else
        {
            reserve(n);
            for (size_t i = m_size; i < n; i++)
                new (PlacementTag{}, m_data + i) T();
        }
        m_size = n;
    }

    void resize(size_t n, const T& v)
    {
        if (n < m_size)
        {
            for (size_t i = n; i < m_size; i++)
                m_data[i].~T();
        }
        else
        {
            T copy(v);
            reserve(n);
            for (size_t i = m_size; i < n; i++)
                new (PlacementTag{}, m_data + i) T(copy);
        }
        m_size = n;
    }
};

//////////////////////////////////////////////////////////////////////////
// Stack
//////////////////////////////////////////////////////////////////////////

// last in, first out
template <typename T>
struct Stack
{
    Array<T> m_items;

    size_t size() const { return m_items.size(); }
    bool empty() const { return m_items.empty(); }
    T& top() { return m_items.back(); }
    const T& top() const { return m_items.back(); }
    void push(const T& v) { m_items.push_back(v); }
    void push(T&& v) { m_items.push_back(::move(v)); }
    void pop() { m_items.pop_back(); }
    void clear() { m_items.clear(); }
};

//////////////////////////////////////////////////////////////////////////
// Queue
//////////////////////////////////////////////////////////////////////////

// first in, first out. A ring buffer, so push and pop do not shift the other elements
template <typename T>
struct Queue
{
    T* m_data = nullptr;
    size_t m_capacity = 0;
    size_t m_head = 0;
    size_t m_size = 0;

    Queue() {}
    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    Queue(Queue&& o) noexcept { swap(o); }
    Queue& operator=(Queue&& o) noexcept
    {
        swap(o);
        return *this;
    }

    ~Queue()
    {
        clear();
        memFree(m_data);
    }

    size_t size() const { return m_size; }
    size_t capacity() const { return m_capacity; }
    bool empty() const { return m_size == 0; }
    T& front() { CORE_ASSERT(m_size > 0); return m_data[m_head]; }
    const T& front() const { CORE_ASSERT(m_size > 0); return m_data[m_head]; }
    T& back() { CORE_ASSERT(m_size > 0); return m_data[slot(m_size - 1)]; }
    const T& back() const { CORE_ASSERT(m_size > 0); return m_data[slot(m_size - 1)]; }

    // v is copied before growing, so it may refer to an element of this queue
    void push(const T& v)
    {
        T copy(v);
        push(::move(copy));
    }

    void push(T&& v)
    {
        if (m_size == m_capacity)
        {
            T moved(::move(v));
            grow();
            new (PlacementTag{}, m_data + slot(m_size)) T(::move(moved));
        }
        else
        {
            new (PlacementTag{}, m_data + slot(m_size)) T(::move(v));
        }
        m_size++;
    }

    void pop()
    {
        CORE_ASSERT(m_size > 0);
        // destroyed on return, when the queue is consistent again
        T removed(::move(m_data[m_head]));
        m_data[m_head].~T();
        m_head = slot(1);
        m_size--;
    }

    void clear()
    {
        while (m_size)
            pop();
    }

    void swap(Queue& o) noexcept
    {
        ::swap(m_data, o.m_data);
        ::swap(m_capacity, o.m_capacity);
        ::swap(m_head, o.m_head);
        ::swap(m_size, o.m_size);
    }

private:
    // the capacity is a power of two
    size_t slot(size_t offset) const { return (m_head + offset) & (m_capacity - 1); }

    void grow()
    {
        static_assert(alignof(T) <= 16, "Queue: over-aligned types are not supported");
        const size_t newCapacity = m_capacity ? m_capacity * 2 : 4;
        T* p = (T*)memAlloc(newCapacity * sizeof(T));
        for (size_t i = 0; i < m_size; i++)
        {
            const size_t from = slot(i);
            new (PlacementTag{}, p + i) T(::move(m_data[from]));
            m_data[from].~T();
        }
        memFree(m_data);
        m_data = p;
        m_capacity = newCapacity;
        m_head = 0;
    }
};

template <typename T, uint32 N>
struct StaticArray
{
    enum { max_elements = N };

    typedef T value_type;
    typedef size_t size_type;
    typedef T& reference;
    typedef const T& const_reference;
    typedef T* pointer;
    typedef const T* const_pointer;
    typedef T* iterator;
    typedef const T* const_iterator;

    StaticArray()
        : current_size(0)
    { }

    StaticArray(size_t size)
        : current_size(size)
    {
        CORE_ASSERT(size <= max_elements);
    }

    StaticArray(std::initializer_list<T> il)
        : current_size(0)
    {
        for(auto i : il)
            push_back(i);
    }

    reference operator[] (size_type pos)
    {
        CORE_ASSERT(pos < current_size);
        return m_data[pos];
    }

    const_reference operator[] (size_type pos) const
    {
        CORE_ASSERT(pos < current_size);
        return m_data[pos];
    }

    reference front() noexcept                  { return m_data[0]; }
    const_reference front() const noexcept      { return m_data[0]; }
    reference back() noexcept                   { return m_data[current_size - 1]; }
    const_reference back() const noexcept       { return m_data[current_size - 1]; }

    pointer data() noexcept                     { return m_data; }
    const_pointer data() const noexcept         { return m_data; }
    iterator begin() noexcept                   { return m_data; }
    const_iterator begin() const noexcept       { return m_data; }
    const_iterator cbegin() const noexcept      { return m_data; }
    iterator end() noexcept                     { return m_data + current_size; }
    const_iterator end() const noexcept         { return m_data + current_size; }
    const_iterator cend() const noexcept        { return m_data + current_size; }

    bool empty() const noexcept                 { return current_size == 0; }
    size_t size() const noexcept                { return current_size; }
    constexpr size_t max_size() const noexcept  { return max_elements; }

    void fill(const T& value) noexcept
    {
        for (size_type i = 0; i < max_elements; i++)
            m_data[i] = value;
        current_size = max_elements;
    }

    void swap(StaticArray& other) noexcept
    {
        for (size_type i = 0; i < max_elements; i++)
            ::swap(m_data[i], other.m_data[i]);
        ::swap(current_size, other.current_size);
    }

    void push_back(const T& value) noexcept
    {
        CORE_ASSERT(current_size < max_elements);
        *(data() + current_size) = value;
        current_size++;
    }

    void push_back(T&& value) noexcept
    {
        CORE_ASSERT(current_size < max_elements);
        *(data() + current_size) = ::move(value);
        current_size++;
    }

    void pop_back() noexcept
    {
        CORE_ASSERT(current_size > 0);
        current_size--;
    }

    void resize(size_type new_size) noexcept
    {
        CORE_ASSERT(new_size <= max_elements);

        if (current_size > new_size)
        {
            for (size_type i = new_size; i < current_size; i++)
                *(data() + i) = T{};
        }
        else
        {
            for (size_type i = current_size; i < new_size; i++)
                *(data() + i) = T{};
        }

        current_size = new_size;
    }

    reference emplace_back() noexcept
    {
        CORE_ASSERT(current_size < max_elements);
        ++current_size;
        back() = T{};
        return back();
    }

private:
    T m_data[N] = {};
    size_type current_size = 0;
};

//////////////////////////////////////////////////////////////////////////
// Math
//////////////////////////////////////////////////////////////////////////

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

    using ::min;
    using ::max;

    constexpr float clamp(float v, float lo, float hi) { return v < lo ? lo : (hi < v ? hi : v); }
    constexpr float2 clamp(float2 v, float2 lo, float2 hi) { return { clamp(v.x, lo.x, hi.x), clamp(v.y, lo.y, hi.y) }; }
    constexpr float3 clamp(float3 v, float3 lo, float3 hi) { return { clamp(v.x, lo.x, hi.x), clamp(v.y, lo.y, hi.y), clamp(v.z, lo.z, hi.z) }; }
    constexpr float lerp(float a, float b, float t) { return a + (b - a) * t; }

    constexpr float dot(float2 a, float2 b) { return a.x * b.x + a.y * b.y; }
    constexpr float dot(float3 a, float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    constexpr float3 cross(float3 a, float3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
    inline float abs(float v) { return fabsf(v); }
    inline float sin(float v) { return sinf(v); }
    inline float cos(float v) { return cosf(v); }
    inline float atan2(float y, float x) { return atan2f(y, x); }

    inline float length(float2 v) { return sqrtf(v.x * v.x + v.y * v.y); }

    inline float length(float3 v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }

    inline float2 normalize(float2 v)
    {
        float len = length(v);
        return len > 0.0f ? float2{ v.x / len, v.y / len } : float2{};
    }

    inline float3 normalize(float3 v)
    {
        float len = length(v);
        return len > 0.0f ? float3{ v.x / len, v.y / len, v.z / len } : float3{};
    }
}

//////////////////////////////////////////////////////////////////////////
// Random
//////////////////////////////////////////////////////////////////////////

// Not cryptographically secure
// https://github.com/imneme/pcg-c-basic/blob/master/pcg_basic.c
struct PCG32
{
    uint64 state = 0x853c49e6748fea9bull;
    uint64 increment = 0xda3e39cb94b95bdbull;

    PCG32() {}
    PCG32(uint64 seed, uint64 sequence) : state(0), increment((sequence << 1) | 1)
    {
        Next();
        state += seed;
        Next();
    }

    uint32 Next()
    {
        uint64 old = state;
        state = old * 6364136223846793005ull + increment;
        uint32 xorShifted = (uint32)(((old >> 18) ^ old) >> 27);
        uint32 rotation = (uint32)(old >> 59);
        return (xorShifted >> rotation) | (xorShifted << ((32 - rotation) & 31));
    }

    // [0, bound), bound must not be 0
    uint32 Next(uint32 bound)
    {
        uint32 threshold = (0u - bound) % bound;
        for (;;)
        {
            uint32 r = Next();
            if (r >= threshold)
                return r % bound;
        }
    }
};

//////////////////////////////////////////////////////////////////////////
// String and formatting
//////////////////////////////////////////////////////////////////////////

// Non-owning, not null-terminated. Print with "%.*s", (int)v.size(), v.data()
// wcslen / wcsnlen without the C runtime
inline size_t wideLength(const wchar_t* s, size_t maxLength = size_t(-1))
{
    size_t length = 0;
    while (length < maxLength && s[length])
        length++;
    return length;
}

struct StringView
{
    static constexpr size_t npos = (size_t)-1;

    const char* m_data = nullptr;
    size_t m_size = 0;

    StringView() {}
    StringView(const char* s) : m_data(s), m_size(s ? strlen(s) : 0) {}
    StringView(const char* s, size_t n) : m_data(s), m_size(n) { CORE_ASSERT(s || n == 0); }

    const char* data() const { return m_data; }
    size_t size() const { return m_size; }
    bool empty() const { return m_size == 0; }
    const char* begin() const { return m_data; }
    const char* end() const { return m_data + m_size; }
    char front() const { CORE_ASSERT(m_size > 0); return m_data[0]; }
    char back() const { CORE_ASSERT(m_size > 0); return m_data[m_size - 1]; }
    char operator[](size_t i) const { CORE_ASSERT(i < m_size); return m_data[i]; }

    // pos and n are clamped to the view
    StringView substr(size_t pos, size_t n = npos) const
    {
        if (pos > m_size)
            pos = m_size;
        size_t rest = m_size - pos;
        return StringView(m_data ? m_data + pos : nullptr, n < rest ? n : rest);
    }

    size_t find(char c, size_t pos = 0) const
    {
        for (size_t i = pos; i < m_size; i++)
            if (m_data[i] == c)
                return i;
        return npos;
    }

    size_t find(StringView v, size_t pos = 0) const
    {
        if (pos > m_size || v.m_size > m_size - pos)
            return npos;
        if (!v.m_size)
            return pos;
        for (size_t i = pos; i <= m_size - v.m_size; i++)
            if (memcmp(m_data + i, v.m_data, v.m_size) == 0)
                return i;
        return npos;
    }

    size_t rfind(char c) const
    {
        for (size_t i = m_size; i > 0; i--)
            if (m_data[i - 1] == c)
                return i - 1;
        return npos;
    }

    bool starts_with(StringView v) const { return substr(0, v.m_size) == v; }
    bool ends_with(StringView v) const { return v.m_size <= m_size && substr(m_size - v.m_size) == v; }

    friend bool operator==(StringView a, StringView b) { return a.m_size == b.m_size && (a.m_size == 0 || memcmp(a.m_data, b.m_data, a.m_size) == 0); }
    friend bool operator!=(StringView a, StringView b) { return !(a == b); }
};

struct String
{
    char* m_data = nullptr;
    size_t m_size = 0;

    String() {}

    String(const char* s)
    {
        if (s)
            assign(s, strlen(s));
    }

    String(const char* s, size_t n)
    {
        CORE_ASSERT(s || n == 0);
        assign(s, n);
    }

    explicit String(StringView v) { assign(v.data(), v.size()); }

    String(const String& o)
    {
        if (o.m_size)
            assign(o.m_data, o.m_size);
    }

    String(String&& o) noexcept : m_data(o.m_data), m_size(o.m_size)
    {
        o.m_data = nullptr;
        o.m_size = 0;
    }

    ~String() { memFree(m_data); }

    String& operator=(const String& o)
    {
        if (this != &o)
            assign(o.m_data, o.m_size);
        return *this;
    }

    String& operator=(String&& o) noexcept
    {
        if (this != &o)
        {
            memFree(m_data);
            m_data = o.m_data;
            m_size = o.m_size;
            o.m_data = nullptr;
            o.m_size = 0;
        }
        return *this;
    }

    String& operator=(const char* s)
    {
        assign(s, s ? strlen(s) : 0);
        return *this;
    }

    const char* c_str() const { return m_data ? m_data : ""; }
    size_t size() const { return m_size; }
    bool empty() const { return m_size == 0; }
    operator StringView() const { return StringView(c_str(), m_size); }

    String& operator+=(const String& o)
    {
        append(o.m_data, o.m_size);
        return *this;
    }

    String& operator+=(const char* s)
    {
        if (s)
            append(s, strlen(s));
        return *this;
    }

    String& operator+=(StringView v)
    {
        append(v.data(), v.size());
        return *this;
    }

    friend String operator+(const String& a, const String& b) { String r(a); r += b; return r; }
    friend String operator+(const String& a, const char* b) { String r(a); r += b; return r; }
    friend String operator+(const char* a, const String& b) { String r(a); r += b; return r; }

    bool operator==(const String& o) const { return m_size == o.m_size && (m_size == 0 || memcmp(m_data, o.m_data, m_size) == 0); }
    bool operator!=(const String& o) const { return !(*this == o); }
    bool operator==(const char* s) const { return strcmp(c_str(), s ? s : "") == 0; }
    bool operator!=(const char* s) const { return !(*this == s); }

private:
    void assign(const char* s, size_t n)
    {
        if (s == m_data && n == m_size)
            return;
        char* p = nullptr;
        if (n)
        {
            p = (char*)memAlloc(n + 1);
            memcpy(p, s, n);
            p[n] = 0;
        }
        memFree(m_data);
        m_data = p;
        m_size = n;
    }

    void append(const char* s, size_t n)
    {
        if (!n)
            return;
        char* p = (char*)memAlloc(m_size + n + 1);
        if (m_size)
            memcpy(p, m_data, m_size);
        memcpy(p + m_size, s, n);
        p[m_size + n] = 0;
        memFree(m_data);
        m_data = p;
        m_size += n;
    }
};

struct FormatOut
{
    char* buf;
    size_t cap;
    size_t len;

    void put(char c)
    {
        if (len + 1 < cap)
            buf[len] = c;
        len++;
    }

    void fill(char c, size_t count)
    {
        while (count--)
            put(c);
    }

    void write(const char* s, size_t n)
    {
        for (size_t i = 0; i < n; i++)
            put(s[i]);
    }
};

// Writes |value| in "%.*f" form from its exact binary value, rounding half to even.
// text needs c_MaxFloatText chars, prec is at most c_MaxFloatPrec. Returns the length
constexpr int c_MaxFloatPrec = 64;
constexpr size_t c_MaxFloatText = 310 + 1 + c_MaxFloatPrec;

inline size_t formatFloatDigits(char* text, double value, int prec)
{
    uint64 bits;
    memcpy(&bits, &value, sizeof(bits));
    uint64 mantissa = bits & 0x000FFFFFFFFFFFFFull;
    int exponent = (int)((bits >> 52) & 0x7FF);

    if (exponent == 0x7FF)
    {
        memcpy(text, mantissa ? "nan" : "inf", 3);
        return 3;
    }

    if (exponent)
        mantissa |= 1ull << 52;
    else
        exponent = 1;
    exponent -= 1075; // value = mantissa * 2^exponent

    // fixed point number: the low fractionBits bits are the fraction
    uint32 big[36] = {};
    int fractionBits = exponent < 0 ? -exponent : 0;
    int shift = exponent > 0 ? exponent : 0;
    for (int i = 0; i < 53; i++)
    {
        if (mantissa & (1ull << i))
            big[(i + shift) / 32] |= 1u << ((i + shift) % 32);
    }

    // split off the integer part, big keeps the fraction
    uint32 integer[36] = {};
    int wordShift = fractionBits / 32;
    int bitShift = fractionBits % 32;
    for (int i = 0; i + wordShift < 36; i++)
    {
        uint64 pair = big[i + wordShift];
        if (i + wordShift + 1 < 36)
            pair |= (uint64)big[i + wordShift + 1] << 32;
        integer[i] = (uint32)(pair >> bitShift);
    }
    if (wordShift < 36)
        big[wordShift] &= (1u << bitShift) - 1;
    for (int i = wordShift + 1; i < 36; i++)
        big[i] = 0;

    // integer digits, written backwards then reversed
    size_t length = 0;
    bool more = true;
    while (more)
    {
        uint64 rest = 0;
        more = false;
        for (int i = 35; i >= 0; i--)
        {
            uint64 current = (rest << 32) | integer[i];
            integer[i] = (uint32)(current / 10);
            rest = current % 10;
            more |= integer[i] != 0;
        }
        text[length++] = (char)('0' + rest);
    }
    for (size_t i = 0; i < length / 2; i++)
        ::swap(text[i], text[length - 1 - i]);

    if (prec > 0)
        text[length++] = '.';

    // fraction digits: every multiplication by 10 moves the next digit above the binary point
    auto NextDigit = [&]() -> uint32
    {
        uint64 carry = 0;
        for (int i = 0; i < 36; i++)
        {
            uint64 current = (uint64)big[i] * 10 + carry;
            big[i] = (uint32)current;
            carry = current >> 32;
        }
        uint32 digit = 0;
        for (int i = 0; i < 4; i++)
        {
            int bit = fractionBits + i;
            if (bit < 36 * 32 && (big[bit / 32] & (1u << (bit % 32))))
            {
                digit |= 1u << i;
                big[bit / 32] &= ~(1u << (bit % 32));
            }
        }
        return digit;
    };

    for (int i = 0; i < prec; i++)
    {
        uint32 digit = NextDigit();
        text[length++] = (char)('0' + digit);
    }

    // round using the next digit and whatever is left after it
    uint32 next = NextDigit();
    bool rest = false;
    for (int i = 0; i < 36; i++)
        rest |= big[i] != 0;

    bool odd = (text[length - 1] - '0') & 1;
    if (next > 5 || (next == 5 && (rest || odd)))
    {
        size_t i = length;
        for (; i > 0; i--)
        {
            if (text[i - 1] == '.')
                continue;
            if (text[i - 1] != '9')
            {
                text[i - 1]++;
                break;
            }
            text[i - 1] = '0';
        }
        if (i == 0)
        {
            memmove(text + 1, text, length);
            text[0] = '1';
            length++;
        }
    }

    return length;
}

inline size_t formatBuffer(char* buf, size_t cap, const char* fmt, va_list args)
{
    FormatOut out = { buf, cap, 0 };

    for (const char* p = fmt; *p; p++)
    {
        if (*p != '%')
        {
            out.put(*p);
            continue;
        }

        p++;

        bool left = false;
        bool zero = false;
        for (;; p++)
        {
            if (*p == '-')
                left = true;
            else if (*p == '0')
                zero = true;
            else
                break;
        }

        int width = 0;
        if (*p == '*')
        {
            width = va_arg(args, int);
            if (width < 0)
            {
                left = true;
                width = -width;
            }
            p++;
        }
        else
        {
            while (*p >= '0' && *p <= '9')
                width = width * 10 + (*p++ - '0');
        }

        int prec = -1;
        if (*p == '.')
        {
            p++;
            prec = 0;
            if (*p == '*')
            {
                prec = va_arg(args, int);
                p++;
            }
            else
            {
                while (*p >= '0' && *p <= '9')
                    prec = prec * 10 + (*p++ - '0');
            }
        }

        int size = 0;
        if (*p == 'l')
        {
            p++;
            size = 1;
            if (*p == 'l')
            {
                p++;
                size = 2;
            }
        }
        else if (*p == 'z')
        {
            p++;
            size = 3;
        }
        else if (*p == 'h')
        {
            p++;
            size = -1;
            if (*p == 'h')
            {
                p++;
                size = -2;
            }
        }

        char spec = *p;
        if (!spec)
        {
            out.put('%');
            break;
        }

        if (spec == 'd' || spec == 'i' || spec == 'u' || spec == 'x' || spec == 'X')
        {
            unsigned long long v;
            bool neg = false;

            if (spec == 'd' || spec == 'i')
            {
                long long sv;
                if (size == 2) sv = va_arg(args, long long);
                else if (size == 1) sv = va_arg(args, long);
                else if (size == 3) sv = va_arg(args, ptrdiff_t);
                else if (size == -1) sv = (short)va_arg(args, int);
                else if (size == -2) sv = (signed char)va_arg(args, int);
                else sv = va_arg(args, int);

                neg = sv < 0;
                v = neg ? 0ull - (unsigned long long)sv : (unsigned long long)sv;
            }
            else
            {
                if (size == 2) v = va_arg(args, unsigned long long);
                else if (size == 1) v = va_arg(args, unsigned long);
                else if (size == 3) v = va_arg(args, size_t);
                else if (size == -1) v = (unsigned short)va_arg(args, unsigned int);
                else if (size == -2) v = (unsigned char)va_arg(args, unsigned int);
                else v = va_arg(args, unsigned int);
            }

            const unsigned long long base = (spec == 'x' || spec == 'X') ? 16 : 10;
            const char* digits = spec == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";

            char tmp[24];
            size_t i = sizeof(tmp);
            do
            {
                tmp[--i] = digits[v % base];
                v /= base;
            } while (v);

            size_t n = sizeof(tmp) - i;
            if (prec == 0 && n == 1 && tmp[i] == '0')
                n = 0;

            size_t zeros = (prec >= 0 && (size_t)prec > n) ? (size_t)prec - n : 0;
            size_t total = n + zeros + (neg ? 1 : 0);
            if (zero && !left && prec < 0 && width > 0 && (size_t)width > total)
                zeros += (size_t)width - total;

            total = n + zeros + (neg ? 1 : 0);
            size_t spaces = (width > 0 && (size_t)width > total) ? (size_t)width - total : 0;

            if (!left)
                out.fill(' ', spaces);
            if (neg)
                out.put('-');
            out.fill('0', zeros);
            out.write(tmp + i, n);
            if (left)
                out.fill(' ', spaces);
        }
        else if (spec == 's' || spec == 'c')
        {
            char ch;
            const char* str;
            size_t n = 0;

            if (spec == 'c')
            {
                ch = (char)va_arg(args, int);
                str = &ch;
                n = 1;
            }
            else
            {
                str = va_arg(args, const char*);
                if (!str)
                    str = "(null)";
                while (str[n] && (prec < 0 || n < (size_t)prec))
                    n++;
            }

            size_t spaces = (width > 0 && (size_t)width > n) ? (size_t)width - n : 0;
            if (!left)
                out.fill(' ', spaces);
            out.write(str, n);
            if (left)
                out.fill(' ', spaces);
        }
        else if (spec == 'f')
        {
            double value = va_arg(args, double);
            int digits = prec < 0 ? 6 : (prec < c_MaxFloatPrec ? prec : c_MaxFloatPrec);

            uint64 bits;
            memcpy(&bits, &value, sizeof(bits));
            bool neg = (bits >> 63) != 0;
            bool finite = ((bits >> 52) & 0x7FF) != 0x7FF;

            char text[c_MaxFloatText];
            size_t n = formatFloatDigits(text, value, digits);

            size_t total = n + (neg ? 1 : 0);
            size_t pad = (width > 0 && (size_t)width > total) ? (size_t)width - total : 0;
            bool zeros = zero && !left && finite;

            if (!left && !zeros)
                out.fill(' ', pad);
            if (neg)
                out.put('-');
            if (zeros)
                out.fill('0', pad);
            out.write(text, n);
            if (left)
                out.fill(' ', pad);
        }
        else if (spec == '%')
        {
            out.put('%');
        }
        else
        {
            CORE_ASSERT(!"formatString: unsupported conversion");
            out.put('%');
            out.put(spec);
        }
    }

    if (cap)
        buf[out.len < cap ? out.len : cap - 1] = 0;

    return out.len;
}

#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 1, 2)))
#endif
inline String formatString(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    va_list copy;
    va_copy(copy, args);
    size_t len = formatBuffer(nullptr, 0, fmt, copy);
    va_end(copy);

    String result;
    if (len)
    {
        char* p = (char*)memAlloc(len + 1);
        formatBuffer(p, len + 1, fmt, args);
        result = String(p, len);
        memFree(p);
    }
    va_end(args);
    return result;
}

//////////////////////////////////////////////////////////////////////////
// Paths: UTF-8 strings. '/' separates, on Windows '\\' too
//////////////////////////////////////////////////////////////////////////

inline bool isPathSeparator(char c)
{
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

// Length of "/" or "C:/" or "C:" at the start of the path
inline size_t pathRootLength(StringView path)
{
#ifdef _WIN32
    if (path.size() >= 2 && path[1] == ':')
        return path.size() > 2 && isPathSeparator(path[2]) ? 3 : 2;
#endif
    return !path.empty() && isPathSeparator(path[0]) ? 1 : 0;
}

// "a/b.txt" -> "b.txt", "a/" -> ""
inline StringView pathFileName(StringView path)
{
    size_t start = path.size();
    size_t root = pathRootLength(path);
    while (start > root && !isPathSeparator(path[start - 1]))
        start--;
    return path.substr(start);
}

// "a/b.txt" -> ".txt", ".hidden" -> ""
inline StringView pathExtension(StringView path)
{
    StringView name = pathFileName(path);
    size_t dot = name.rfind('.');
    if (dot == StringView::npos || dot == 0 || name == "..")
        return name.substr(name.size());
    return name.substr(dot);
}

// "a/b.txt" -> "b"
inline StringView pathStem(StringView path)
{
    StringView name = pathFileName(path);
    StringView extension = pathExtension(path);
    return name.substr(0, name.size() - extension.size());
}

// "a/b.txt" -> "a", "a/" -> "a", "/a" -> "/", "a" -> ""
inline StringView pathParent(StringView path)
{
    size_t root = pathRootLength(path);
    size_t end = path.size();
    while (end > root && !isPathSeparator(path[end - 1]))
        end--;
    while (end > root && isPathSeparator(path[end - 1]))
        end--;
    return path.substr(0, end);
}

// An absolute or rooted child replaces the parent
inline String pathJoin(StringView parent, StringView child)
{
    if (parent.empty() || pathRootLength(child))
        return String(child);

    String result(parent);
    bool drive = pathRootLength(parent) == 2 && parent.size() == 2;
    if (!drive && !isPathSeparator(parent.back()))
        result += "/";
    result += child;
    return result;
}

//////////////////////////////////////////////////////////////////////////
// Hashing
//////////////////////////////////////////////////////////////////////////

inline size_t hashMix(uint64 x)
{
    x ^= x >> 32;
    x *= 0x9E3779B97F4A7C15ull;
    x ^= x >> 29;
    return (size_t)x;
}

template <class T> inline size_t hashValue(const T& v)
{
    static_assert(!__is_class(T) && !__is_union(T) && sizeof(T) <= 8, "hashValue: add an overload for this type");
    uint64 x = 0;
    memcpy(&x, &v, sizeof(T));
    return hashMix(x);
}

// FNV-1a. String and StringView hash the same
inline size_t hashValue(StringView v)
{
    uint64 h = 0xCBF29CE484222325ull;
    for (char c : v)
    {
        h ^= (uint8)c;
        h *= 0x100000001B3ull;
    }
    return hashMix(h);
}

inline size_t hashValue(const String& s) { return hashValue(StringView(s)); }

template <class T> inline void hash_combine(size_t& seed, const T& v)
{
    seed ^= hashValue(v) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
}

//////////////////////////////////////////////////////////////////////////
// HashMap
//////////////////////////////////////////////////////////////////////////

template <class K, class V>
struct HashMap
{
    typedef Pair<K, V> Entry;

    Array<Entry> m_entries;
    uint32* m_table = nullptr;
    size_t m_tableSize = 0;

    HashMap() {}
    HashMap(const HashMap&) = delete;
    HashMap& operator=(const HashMap&) = delete;
    ~HashMap() { memFree(m_table); }

    size_t size() const { return m_entries.size(); }
    bool empty() const { return m_entries.empty(); }
    Entry* begin() { return m_entries.begin(); }
    Entry* end() { return m_entries.end(); }
    const Entry* begin() const { return m_entries.begin(); }
    const Entry* end() const { return m_entries.end(); }

    void clear()
    {
        m_entries.clear();
        if (m_table)
            memset(m_table, 0, m_tableSize * sizeof(uint32));
    }

    Entry* find(const K& key)
    {
        if (!m_tableSize)
            return end();
        size_t mask = m_tableSize - 1;
        for (size_t i = hashValue(key) & mask; ; i = (i + 1) & mask)
        {
            uint32 slot = m_table[i];
            if (!slot)
                return end();
            if (m_entries[slot - 1].first == key)
                return &m_entries[slot - 1];
        }
    }

    const Entry* find(const K& key) const { return const_cast<HashMap*>(this)->find(key); }

    const V& at(const K& key) const
    {
        const Entry* e = find(key);
        CORE_ASSERT(e != end());
        return e->second;
    }

    V& operator[](const K& key)
    {
        size_t h = hashValue(key);
        if (m_tableSize)
        {
            size_t mask = m_tableSize - 1;
            for (size_t i = h & mask; m_table[i]; i = (i + 1) & mask)
            {
                if (m_entries[m_table[i] - 1].first == key)
                    return m_entries[m_table[i] - 1].second;
            }
        }

        if ((m_entries.size() + 1) * 2 > m_tableSize)
            rehash(m_tableSize ? m_tableSize * 2 : 16);

        m_entries.push_back(Entry(key, V()));

        size_t mask = m_tableSize - 1;
        size_t i = h & mask;
        while (m_table[i])
            i = (i + 1) & mask;
        m_table[i] = (uint32)m_entries.size();
        return m_entries.back().second;
    }

    // keeps the insertion order of the remaining entries, O(n)
    bool erase(const K& key)
    {
        Entry* e = find(key);
        if (e == end())
            return false;
        m_entries.erase((size_t)(e - begin()));
        rehash(m_tableSize);
        return true;
    }

    bool insert(const K& key, const V& value)
    {
        if (find(key) != end())
            return false;
        (*this)[key] = value;
        return true;
    }

private:
    void rehash(size_t newSize)
    {
        memFree(m_table);
        m_table = (uint32*)memAlloc(newSize * sizeof(uint32));
        memset(m_table, 0, newSize * sizeof(uint32));
        m_tableSize = newSize;

        size_t mask = newSize - 1;
        for (size_t index = 0; index < m_entries.size(); index++)
        {
            size_t i = hashValue(m_entries[index].first) & mask;
            while (m_table[i])
                i = (i + 1) & mask;
            m_table[i] = (uint32)(index + 1);
        }
    }
};
