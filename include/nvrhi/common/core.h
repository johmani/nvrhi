#pragma once

//////////////////////////////////////////////////////////////////////////
// Includes
//////////////////////////////////////////////////////////////////////////

#include <stdarg.h>
#include <initializer_list>

//////////////////////////////////////////////////////////////////////////
// Assert
//////////////////////////////////////////////////////////////////////////

#if defined(_MSC_VER)
extern "C" void __debugbreak(void);
#define DEBUGBREAK() __debugbreak()
#elif defined(__MINGW32__)
#include <intrin.h>
#define DEBUGBREAK() __debugbreak()
#else
#include <signal.h>
#define DEBUGBREAK() raise(SIGTRAP)
#endif

// Off in Dist only
#ifndef BUILD_DIST
#define ENABLE_ASSERTS
#endif

// ASSERT(expression) or ASSERT(expression, "message")
#ifdef ENABLE_ASSERTS
void coreAssertFail(const char* expression, const char* file, int line, const char* message = nullptr);
#define ASSERT(expression, ...) ((expression) ? (void)0 : coreAssertFail(#expression, __FILE__, __LINE__, ##__VA_ARGS__))
#else
#define ASSERT(...) ((void)0)
#endif

// For code that cannot be reached
#ifdef _MSC_VER
#define UNREACHABLE() __assume(0)
#else
#define UNREACHABLE() __builtin_unreachable()
#endif

#ifndef offsetof
#if defined(_MSC_VER)
#define offsetof(s, m) ((size_t)&reinterpret_cast<char const volatile&>((((s*)0)->m)))
#else
#define offsetof(s, m) __builtin_offsetof(s, m)
#endif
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
    ~Thread() { ASSERT(!handle); }

    void start(void (*inFunction)(void*), void* inUserData);
    void join(); // does nothing if not started
};

uint32 hardwareThreadCount();

//////////////////////////////////////////////////////////////////////////
// Memory
//////////////////////////////////////////////////////////////////////////

#ifdef NO_CRT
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
    float expf(float);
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
// Arena
//////////////////////////////////////////////////////////////////////////

constexpr size_t c_ArenaHeaderSize = 128;
#if defined(__EMSCRIPTEN__)
constexpr size_t c_ArenaReserveSize = 256 * 1024;
#else
constexpr size_t c_ArenaReserveSize = 64 * 1024 * 1024;
#endif
constexpr size_t c_ArenaCommitSize = 64 * 1024;

enum ArenaFlags { ArenaFlag_None = 0, ArenaFlag_NoChain = 1 << 0, ArenaFlag_Backing = 1 << 1 };

struct ArenaDesc
{
    size_t reserveSize = c_ArenaReserveSize;
    size_t commitSize = c_ArenaCommitSize;
    uint32 flags = ArenaFlag_None;
    const char* name = nullptr;
    void* backingBuffer = nullptr; // caller memory of reserveSize bytes; the arena never chains or frees it
};

struct Arena
{
    Arena* prev;        // previous block in the chain
    Arena* current;     // block being pushed to (valid on the first block)
#if ARENA_FREE_LIST
    Arena* freeLast;    // popped blocks kept for reuse (valid on the first block)
#endif
    uint32 flags;
    size_t commitSize;
    size_t reserveSize;
    size_t basePos;
    size_t pos;
    size_t committed;
    size_t reserved;
    const char* name;
    const char* file;   // where the arena was created
    int line;
};
static_assert(sizeof(Arena) <= c_ArenaHeaderSize, "arena header is too big");

struct ArenaTemp { Arena* arena; size_t pos; };

Arena* ArenaAlloc(const ArenaDesc& desc = {}, const char* file = __builtin_FILE(), int line = __builtin_LINE());
void   ArenaRelease(Arena* arena);
void*  ArenaPush(Arena* arena, size_t size, size_t align, bool zero = true);
size_t ArenaPos(Arena* arena);
void   ArenaPopTo(Arena* arena, size_t pos);
void   ArenaPop(Arena* arena, size_t amount);
void   ArenaClear(Arena* arena);
ArenaTemp   ArenaTempBegin(Arena* arena);
void   ArenaTempEnd(ArenaTemp temp);
ArenaTemp   ScratchBegin(Arena* const* conflicts = nullptr, size_t count = 0);
inline ArenaTemp ScratchBegin(Arena* conflict) { return ScratchBegin(&conflict, 1); }

// GCC before 14 has no __is_trivially_destructible
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ < 14
#define IS_TRIVIALLY_DESTRUCTIBLE(T) __has_trivial_destructor(T)
#else
#define IS_TRIVIALLY_DESTRUCTIBLE(T) __is_trivially_destructible(T)
#endif

template <class T>
T* PushArray(Arena* arena, size_t count)
{
    static_assert(IS_TRIVIALLY_DESTRUCTIBLE(T), "arenas never run destructors");
    size_t align = alignof(T) > 8 ? alignof(T) : 8;
    size_t size = count <= (size_t)-1 / sizeof(T) ? count * sizeof(T) : (size_t)-1;
    return (T*)ArenaPush(arena, size, align);
}

struct ArenaScope
{
    ArenaTemp temp;
    explicit ArenaScope(ArenaTemp t) : temp(t) {}
    ~ArenaScope() { ArenaTempEnd(temp); }
    ArenaScope(const ArenaScope&) = delete;
    ArenaScope& operator=(const ArenaScope&) = delete;
    operator Arena*() const { return temp.arena; }
};

template <class T>
struct Slice
{
    T* data = nullptr;
    size_t count = 0;

    Slice() = default;
    Slice(T* d, size_t n) : data(d), count(n) {}
    template <size_t N>
    Slice(T (&array)[N]) : data(array), count(N) {}

    T* begin() const { return data; }
    T* end() const { return data + count; }
    T& operator[](size_t i) const { ASSERT(i < count); return data[i]; }
};

template <class T>
Slice<T> PushSlice(Arena* arena, size_t count)
{
    return Slice<T>(PushArray<T>(arena, count), count);
}

// growing list of unknown length, a "chunk list" as in https://github.com/EpicGamesExt/raddebugger/tree/d33d0a4/src/base
template <class T>
struct Chunk { Chunk* next; T* data; size_t count; size_t capacity; };
template <class T>
struct ChunkList { Chunk<T>* first; Chunk<T>* last; size_t count; };

template <class T>
T* ChunkListPush(Arena* arena, ChunkList<T>& list, const T& value, size_t chunkCapacity = 64)
{
    Chunk<T>* chunk = list.last;
    if (!chunk || chunk->count == chunk->capacity)
    {
        chunk = PushArray<Chunk<T>>(arena, 1);
        chunk->data = PushArray<T>(arena, chunkCapacity);
        chunk->capacity = chunkCapacity;
        if (list.last) list.last->next = chunk; else list.first = chunk;
        list.last = chunk;
    }
    T* slot = chunk->data + chunk->count++;
    *slot = value;
    list.count++;
    return slot;
}

template <class T>
Slice<T> PushSliceFromList(Arena* arena, const ChunkList<T>& list)
{
    Slice<T> result = PushSlice<T>(arena, list.count);
    size_t at = 0;
    for (Chunk<T>* chunk = list.first; chunk; chunk = chunk->next)
        for (size_t i = 0; i < chunk->count; i++)
            result.data[at++] = chunk->data[i];
    return result;
}

// Contiguous array that grows inside its own NoChain arena, so it never relocates. Nothing else may be pushed there.
// Insert and remove shift the elements after the index. Indices and pointers stay valid only while appending.
template <class T>
struct ArenaArray
{
    Arena* arena = nullptr;
    T* data = nullptr;
    size_t count = 0;

    T* begin() const { return data; }
    T* end() const { return data + count; }
    T& operator[](size_t i) const { ASSERT(i < count); return data[i]; }
};

template <class T>
void ArenaArrayInit(ArenaArray<T>& array, const char* name, size_t reserveSize = c_ArenaReserveSize, size_t commitSize = c_ArenaCommitSize, const char* file = __builtin_FILE(), int line = __builtin_LINE())
{
    static_assert(IS_TRIVIALLY_DESTRUCTIBLE(T), "arenas never run destructors");
    static_assert(__is_trivially_copyable(T), "insert and remove move elements with memmove");

    ArenaDesc desc = { .reserveSize = reserveSize, .commitSize = commitSize, .flags = ArenaFlag_NoChain, .name = name };
    array.arena = ArenaAlloc(desc, file, line);
    array.data = (T*)ArenaPush(array.arena, 0, alignof(T));
    array.count = 0;
}

template <class T>
void ArenaArrayInsert(ArenaArray<T>& array, size_t index, T value) // index == count appends
{
    ASSERT(index <= array.count);

    // not PushArray, its minimum alignment would leave gaps between small elements
    ArenaPush(array.arena, sizeof(T), alignof(T), false);

    size_t tail = array.count - index;
    memmove(array.data + index + 1, array.data + index, tail * sizeof(T));
    memcpy(array.data + index, &value, sizeof(T));
    array.count++;
}

template <class T>
void ArenaArrayRemove(ArenaArray<T>& array, size_t index)
{
    ASSERT(index < array.count);

    size_t tail = array.count - index - 1;
    memmove(array.data + index, array.data + index + 1, tail * sizeof(T));
    ArenaPop(array.arena, sizeof(T));
    array.count--;
}

template <class T>
void ArenaArrayRelease(ArenaArray<T>& array)
{
    ArenaRelease(array.arena);
    array = {};
}

// implemented in the platform file
void*  ReserveMemory(size_t size);
bool   CommitMemory(void* memory, size_t size);
void   ReleaseMemory(void* memory, size_t size);
Arena** ScratchSlots(); // two pointers, per fiber on Windows
[[noreturn]] void ArenaFatal(const char* name, size_t size, const char* file, int line);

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
    T& front() { ASSERT(m_size > 0); return m_data[0]; }
    const T& front() const { ASSERT(m_size > 0); return m_data[0]; }
    T& back() { ASSERT(m_size > 0); return m_data[m_size - 1]; }
    const T& back() const { ASSERT(m_size > 0); return m_data[m_size - 1]; }
    T& operator[](size_t i) { ASSERT(i < m_size); return m_data[i]; }
    const T& operator[](size_t i) const { ASSERT(i < m_size); return m_data[i]; }

    void reserve(size_t n)
    {
        static_assert(alignof(T) <= 16, "Array: over-aligned types are not supported");
        if (n <= m_capacity)
            return;
        ASSERT(n <= (size_t)-1 / sizeof(T));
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
        ASSERT(m_size > 0);
        m_data[--m_size].~T();
    }

    // value is taken by copy, so it may refer to an element of this array
    void insert(size_t index, T value)
    {
        ASSERT(index <= m_size);
        push_back(::move(value));
        for (size_t i = m_size - 1; i > index; i--)
            ::swap(m_data[i], m_data[i - 1]);
    }

    void erase(size_t index)
    {
        ASSERT(index < m_size);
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
// Stack and Queue
//////////////////////////////////////////////////////////////////////////

// Linked lists on an arena. A new or zeroed struct is empty. Always pass the same arena for a given container.
// Popped nodes are reused, so clearing the arena also means zeroing the container.

template <class T>
struct ListNode { ListNode* next; T value; };

template <class T>
ListNode<T>* NodeAlloc(Arena* arena, ListNode<T>*& freeList, const T& value)
{
    ListNode<T>* node = freeList;
    if (node) freeList = node->next;
    else      node = PushArray<ListNode<T>>(arena, 1);
    node->next = nullptr;
    node->value = value;
    return node;
}

template <class T>
struct Stack
{
    ListNode<T>* top = nullptr;
    ListNode<T>* freeList = nullptr;
    size_t count = 0;
};

template <class T>
T* StackPush(Arena* arena, Stack<T>& stack, const T& value)
{
    ListNode<T>* node = NodeAlloc(arena, stack.freeList, value);
    node->next = stack.top;
    stack.top = node;
    stack.count++;
    return &node->value;
}

template <class T>
bool StackPop(Stack<T>& stack, T& value)
{
    ListNode<T>* node = stack.top;
    if (!node) return false;
    value = node->value;
    stack.top = node->next;
    node->next = stack.freeList;
    stack.freeList = node;
    stack.count--;
    return true;
}

template <class T>
struct Queue
{
    ListNode<T>* first = nullptr;
    ListNode<T>* last = nullptr;
    ListNode<T>* freeList = nullptr;
    size_t count = 0;
};

template <class T>
T* QueuePush(Arena* arena, Queue<T>& queue, const T& value)
{
    ListNode<T>* node = NodeAlloc(arena, queue.freeList, value);
    if (queue.last) queue.last->next = node; else queue.first = node;
    queue.last = node;
    queue.count++;
    return &node->value;
}

template <class T>
bool QueuePop(Queue<T>& queue, T& value)
{
    ListNode<T>* node = queue.first;
    if (!node) return false;
    value = node->value;
    queue.first = node->next;
    if (!queue.first) queue.last = nullptr;
    node->next = queue.freeList;
    queue.freeList = node;
    queue.count--;
    return true;
}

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
        ASSERT(size <= max_elements);
    }

    StaticArray(std::initializer_list<T> il)
        : current_size(0)
    {
        for(auto i : il)
            push_back(i);
    }

    reference operator[] (size_type pos)
    {
        ASSERT(pos < current_size);
        return m_data[pos];
    }

    const_reference operator[] (size_type pos) const
    {
        ASSERT(pos < current_size);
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
        ASSERT(current_size < max_elements);
        *(data() + current_size) = value;
        current_size++;
    }

    void push_back(T&& value) noexcept
    {
        ASSERT(current_size < max_elements);
        *(data() + current_size) = ::move(value);
        current_size++;
    }

    void pop_back() noexcept
    {
        ASSERT(current_size > 0);
        current_size--;
    }

    void resize(size_type new_size) noexcept
    {
        ASSERT(new_size <= max_elements);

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
        ASSERT(current_size < max_elements);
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
    constexpr float3 operator-(float3 a) { return { -a.x, -a.y, -a.z }; }
    constexpr float3 operator*(float3 a, float3 b) { return { a.x * b.x, a.y * b.y, a.z * b.z }; }
    constexpr float4 operator+(float4 a, float4 b) { return { a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w }; }
    constexpr float4 operator*(float4 a, float s) { return { a.x * s, a.y * s, a.z * s, a.w * s }; }

    using ::min;
    using ::max;

    constexpr float clamp(float v, float lo, float hi) { return v < lo ? lo : (hi < v ? hi : v); }
    constexpr float2 clamp(float2 v, float2 lo, float2 hi) { return { clamp(v.x, lo.x, hi.x), clamp(v.y, lo.y, hi.y) }; }
    constexpr float3 clamp(float3 v, float3 lo, float3 hi) { return { clamp(v.x, lo.x, hi.x), clamp(v.y, lo.y, hi.y), clamp(v.z, lo.z, hi.z) }; }
    constexpr float lerp(float a, float b, float t) { return a + (b - a) * t; }

    constexpr float dot(float2 a, float2 b) { return a.x * b.x + a.y * b.y; }
    constexpr float dot(float3 a, float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    constexpr float3 cross(float3 a, float3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
    constexpr float radians(float degrees) { return degrees * (pi / 180.0f); }
    inline float abs(float v) { return fabsf(v); }
    inline float sin(float v) { return sinf(v); }
    inline float cos(float v) { return cosf(v); }
    inline float atan2(float y, float x) { return atan2f(y, x); }
    inline float exp(float v) { return expf(v); }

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

    // Rotation, stored as x, y, z, w. The default is identity
    struct quat
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 1.0f;

        constexpr quat() = default;
        constexpr quat(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}
    };

    inline float length(quat q) { return sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); }

    inline quat normalize(quat q)
    {
        float len = length(q);
        return len > 0.0f ? quat{ q.x / len, q.y / len, q.z / len, q.w / len } : quat{};
    }

    // axis must be normalized, angle is in radians
    inline quat angleAxis(float angle, float3 axis)
    {
        const float halfAngle = angle * 0.5f;
        const float s = sin(halfAngle);
        const float c = cos(halfAngle);
        return { axis.x * s, axis.y * s, axis.z * s, c };
    }

    // a * b rotates by b first, then by a
    constexpr quat operator*(quat a, quat b)
    {
        return {
            a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
        };
    }

    // q must be normalized
    constexpr float3 operator*(quat q, float3 v)
    {
        const float3 axis = { q.x, q.y, q.z };
        const float3 first = cross(axis, v);
        const float3 second = cross(axis, first);
        return v + (first * q.w + second) * 2.0f;
    }

    // Column-major, for column vectors (m * v), same layout as an HLSL column_major float4x4
    struct float4x4
    {
        float4 columns[4] = {
            { 1.0f, 0.0f, 0.0f, 0.0f },
            { 0.0f, 1.0f, 0.0f, 0.0f },
            { 0.0f, 0.0f, 1.0f, 0.0f },
            { 0.0f, 0.0f, 0.0f, 1.0f }
        };
    };

    constexpr float4 operator*(const float4x4& m, float4 v)
    {
        return m.columns[0] * v.x + m.columns[1] * v.y + m.columns[2] * v.z + m.columns[3] * v.w;
    }

    constexpr float4x4 operator*(const float4x4& a, const float4x4& b)
    {
        float4x4 result;
        for (int i = 0; i < 4; i++)
            result.columns[i] = a * b.columns[i];
        return result;
    }

    // Scale, then rotate, then translate
    constexpr float4x4 transformMatrix(float3 translation, quat rotation, float3 scale)
    {
        const float3 x = rotation * float3(scale.x, 0.0f, 0.0f);
        const float3 y = rotation * float3(0.0f, scale.y, 0.0f);
        const float3 z = rotation * float3(0.0f, 0.0f, scale.z);

        float4x4 result;
        result.columns[0] = { x.x, x.y, x.z, 0.0f };
        result.columns[1] = { y.x, y.y, y.z, 0.0f };
        result.columns[2] = { z.x, z.y, z.z, 0.0f };
        result.columns[3] = { translation.x, translation.y, translation.z, 1.0f };
        return result;
    }

    // Right handed view matrix
    inline float4x4 lookAt(float3 eye, float3 center, float3 up)
    {
        const float3 toCenter = center - eye;
        const float3 forward = normalize(toCenter);
        const float3 side = cross(forward, up);
        const float3 right = normalize(side);
        const float3 trueUp = cross(right, forward);

        float4x4 result;
        result.columns[0] = { right.x, trueUp.x, -forward.x, 0.0f };
        result.columns[1] = { right.y, trueUp.y, -forward.y, 0.0f };
        result.columns[2] = { right.z, trueUp.z, -forward.z, 0.0f };
        result.columns[3] = { -dot(right, eye), -dot(trueUp, eye), dot(forward, eye), 1.0f };
        return result;
    }

    // Right handed, depth 0 to 1, fovY is in radians
    inline float4x4 perspective(float fovY, float aspect, float zNear, float zFar)
    {
        const float halfFov = fovY * 0.5f;
        const float s = sin(halfFov);
        const float c = cos(halfFov);
        const float focal = c / s;
        const float depthScale = zFar / (zNear - zFar);

        float4x4 result;
        result.columns[0] = { focal / aspect, 0.0f, 0.0f, 0.0f };
        result.columns[1] = { 0.0f, focal, 0.0f, 0.0f };
        result.columns[2] = { 0.0f, 0.0f, depthScale, -1.0f };
        result.columns[3] = { 0.0f, 0.0f, zNear * depthScale, 0.0f };
        return result;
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
    PCG32(uint64 seed, uint64 sequence);

    uint32 Next()
    {
        uint64 old = state;
        state = old * 6364136223846793005ull + increment;
        uint32 xorShifted = (uint32)(((old >> 18) ^ old) >> 27);
        uint32 rotation = (uint32)(old >> 59);
        return (xorShifted >> rotation) | (xorShifted << ((32 - rotation) & 31));
    }

    // [0, bound), bound must not be 0
    uint32 Next(uint32 bound);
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
    StringView(const char* s, size_t n) : m_data(s), m_size(n) { ASSERT(s || n == 0); }

    const char* data() const { return m_data; }
    size_t size() const { return m_size; }
    bool empty() const { return m_size == 0; }
    const char* begin() const { return m_data; }
    const char* end() const { return m_data + m_size; }
    char front() const { ASSERT(m_size > 0); return m_data[0]; }
    char back() const { ASSERT(m_size > 0); return m_data[m_size - 1]; }
    char operator[](size_t i) const { ASSERT(i < m_size); return m_data[i]; }

    // pos and n are clamped to the view
    StringView substr(size_t pos, size_t n = npos) const
    {
        if (pos > m_size)
            pos = m_size;
        size_t rest = m_size - pos;
        return StringView(m_data ? m_data + pos : nullptr, n < rest ? n : rest);
    }

    size_t find(char c, size_t pos = 0) const;

    size_t find(StringView v, size_t pos = 0) const;

    size_t rfind(char c) const;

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
        ASSERT(s || n == 0);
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
    void assign(const char* s, size_t n);

    void append(const char* s, size_t n);
};

// printf style: %d %i %u %x %X %s %c %f %%, with -, 0, width, precision and h, l, ll, z
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 1, 2)))
#endif
String formatString(const char* fmt, ...);

// pushed strings are zero terminated
StringView PushString(Arena* arena, StringView text);

#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 3)))
#endif
StringView PushFormat(Arena* arena, const char* fmt, ...);

// for functions that take "..." themselves. args is consumed
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 0)))
#endif
StringView PushFormatV(Arena* arena, const char* fmt, va_list args);

//////////////////////////////////////////////////////////////////////////
// Paths: UTF-8 strings. '/' separates, on Windows '\\' too
//////////////////////////////////////////////////////////////////////////

bool isPathSeparator(char c);

// Length of "/" or "C:/" or "C:" at the start of the path
size_t pathRootLength(StringView path);

// "a/b.txt" -> "b.txt", "a/" -> ""
StringView pathFileName(StringView path);

// "a/b.txt" -> ".txt", ".hidden" -> ""
StringView pathExtension(StringView path);

// "a/b.txt" -> "b"
StringView pathStem(StringView path);

// "a/b.txt" -> "a", "a/" -> "a", "/a" -> "/", "a" -> ""
StringView pathParent(StringView path);

// An absolute or rooted child replaces the parent
StringView PushPathJoin(Arena* arena, StringView parent, StringView child);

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
size_t hashValue(StringView v);

inline size_t hashValue(const String& s) { return hashValue(StringView(s)); }

template <class T> inline void hash_combine(size_t& seed, const T& v)
{
    seed ^= hashValue(v) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
}

template <class T>
bool operator==(const Slice<T>& a, const Slice<T>& b)
{
    if (a.count != b.count)
        return false;
    for (size_t i = 0; i < a.count; i++)
        if (!(a.data[i] == b.data[i]))
            return false;
    return true;
}

template <class T>
size_t hashValue(const Slice<T>& slice)
{
    size_t hash = 0;
    for (const T& item : slice)
        hash_combine(hash, item);
    return hash;
}

//////////////////////////////////////////////////////////////////////////
// Map
//////////////////////////////////////////////////////////////////////////

// Keys need hashValue(key) and ==. Keys are copied as they are: a StringView key must outlive its entry.
template <class K, class V>
struct MapNode { MapNode* next; size_t hash; K key; V value; };

template <class K, class V>
struct Map
{
    MapNode<K, V>** slots = nullptr;
    MapNode<K, V>* freeList = nullptr;
    size_t slotCount = 0; // 0 or a power of two
    size_t count = 0;
};

template <class K, class V>
V* MapFind(const Map<K, V>& map, const K& key)
{
    if (!map.slotCount) return nullptr;
    size_t hash = hashValue(key);
    for (MapNode<K, V>* node = map.slots[hash & (map.slotCount - 1)]; node; node = node->next)
        if (node->hash == hash && node->key == key)
            return &node->value;
    return nullptr;
}

// the old slot array stays in the arena; all old ones together are smaller than the new one
template <class K, class V>
void MapReserve(Arena* arena, Map<K, V>& map, size_t wanted)
{
    size_t slotCount = map.slotCount ? map.slotCount : 16;
    while (slotCount < wanted) slotCount *= 2;
    if (slotCount == map.slotCount) return;
    MapNode<K, V>** slots = PushArray<MapNode<K, V>*>(arena, slotCount);
    for (size_t i = 0; i < map.slotCount; i++)
        for (MapNode<K, V>* node = map.slots[i], *next = nullptr; node; node = next)
        {
            next = node->next;
            size_t slot = node->hash & (slotCount - 1);
            node->next = slots[slot];
            slots[slot] = node;
        }
    map.slots = slots;
    map.slotCount = slotCount;
}

// inserts, or overwrites the value of an existing key
template <class K, class V>
V* MapSet(Arena* arena, Map<K, V>& map, const K& key, const V& value)
{
    if (V* found = MapFind(map, key)) { *found = value; return found; }
    MapReserve(arena, map, map.count + 1);
    MapNode<K, V>* node = map.freeList;
    if (node) map.freeList = node->next;
    else      node = PushArray<MapNode<K, V>>(arena, 1);
    node->hash = hashValue(key);
    node->key = key;
    node->value = value;
    size_t slot = node->hash & (map.slotCount - 1);
    node->next = map.slots[slot];
    map.slots[slot] = node;
    map.count++;
    return &node->value;
}

template <class K, class V>
bool MapRemove(Map<K, V>& map, const K& key)
{
    if (!map.slotCount) return false;
    size_t hash = hashValue(key);
    for (MapNode<K, V>** link = &map.slots[hash & (map.slotCount - 1)]; *link; link = &(*link)->next)
    {
        MapNode<K, V>* node = *link;
        if (node->hash == hash && node->key == key)
        {
            *link = node->next;
            node->next = map.freeList;
            map.freeList = node;
            map.count--;
            return true;
        }
    }
    return false;
}

// visits every entry, in no particular order; do not add or remove while visiting
template <class K, class V, class F>
void MapEach(const Map<K, V>& map, F visit)
{
    for (size_t i = 0; i < map.slotCount; i++)
        for (MapNode<K, V>* node = map.slots[i]; node; node = node->next)
            visit(node->key, node->value);
}
