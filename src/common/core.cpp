#if defined(_MSC_VER)
#include <intrin.h>
#elif defined(__x86_64__) || defined(__i386__)
#include <immintrin.h>
#endif
#include <nvrhi/common/core.h>

//////////////////////////////////////////////////////////////////////////
// Memory
//////////////////////////////////////////////////////////////////////////

// define CORE_NO_GLOBAL_NEW to keep the default new / delete

#ifndef CORE_NO_GLOBAL_NEW

void* operator new(size_t size) { return memAlloc(size ? size : 1); }
void* operator new[](size_t size) { return memAlloc(size ? size : 1); }
void operator delete(void* ptr) noexcept { memFree(ptr); }
void operator delete[](void* ptr) noexcept { memFree(ptr); }
void operator delete(void* ptr, size_t) noexcept { memFree(ptr); }
void operator delete[](void* ptr, size_t) noexcept { memFree(ptr); }

#endif

#ifndef CORE_NO_CRT
#include <stdlib.h>

void* memAlloc(size_t size)
{
    void* ptr = malloc(size);
    if (!ptr)
        abort();
    return ptr;
}

void memFree(void* ptr) { free(ptr); }
#endif

//////////////////////////////////////////////////////////////////////////
// Assert
//////////////////////////////////////////////////////////////////////////

// the CORE_NO_CRT version is in platform-windows.cpp
#if !defined(NDEBUG) && !defined(CORE_NO_CRT)
#include <stdio.h>

void coreAssertFail(const char* expression, const char* file, int line)
{
    fprintf(stderr, "%s(%d): assertion failed: %s\n", file, line, expression);
    fflush(stderr);
#if defined(_MSC_VER)
    __debugbreak();
#endif
    abort();
}
#endif


//////////////////////////////////////////////////////////////////////////
// C runtime replacement (CORE_NO_CRT)
//////////////////////////////////////////////////////////////////////////

#ifdef CORE_NO_CRT

#if defined(_MSC_VER)
extern "C"
{
    float floorf(float);
    float ceilf(float);
    float sqrtf(float);
    float sinf(float);
    float cosf(float);
    float tanf(float);
}
#pragma function(memcpy, memmove, memset, memcmp, strlen, strcmp, floorf, ceilf, sqrtf, sinf, cosf, tanf)
#define CORE_NO_IDIOM
#else
#if defined(__GNUC__) && !defined(__clang__)
#define CORE_NO_IDIOM __attribute__((optimize("no-tree-loop-distribute-patterns")))
#else
#define CORE_NO_IDIOM
#endif
#endif

extern "C"
{
    CORE_NO_IDIOM void* memset(void* dst, int c, size_t n)
    {
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
        __stosb((unsigned char*)dst, (unsigned char)c, n);
#else
        unsigned char* d = (unsigned char*)dst;
        for (size_t i = 0; i < n; i++)
            d[i] = (unsigned char)c;
#endif
        return dst;
    }

    CORE_NO_IDIOM void* memcpy(void* dst, const void* src, size_t n)
    {
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
        __movsb((unsigned char*)dst, (const unsigned char*)src, n);
#else
        unsigned char* d = (unsigned char*)dst;
        const unsigned char* s = (const unsigned char*)src;
        for (size_t i = 0; i < n; i++)
            d[i] = s[i];
#endif
        return dst;
    }

    CORE_NO_IDIOM void* memmove(void* dst, const void* src, size_t n)
    {
        unsigned char* d = (unsigned char*)dst;
        const unsigned char* s = (const unsigned char*)src;
        if (d < s || d >= s + n)
        {
            for (size_t i = 0; i < n; i++)
                d[i] = s[i];
        }
        else
        {
            for (size_t i = n; i-- > 0;)
                d[i] = s[i];
        }
        return dst;
    }

    CORE_NO_IDIOM int memcmp(const void* a, const void* b, size_t n)
    {
        const unsigned char* x = (const unsigned char*)a;
        const unsigned char* y = (const unsigned char*)b;
        for (size_t i = 0; i < n; i++)
        {
            if (x[i] != y[i])
                return (int)x[i] - (int)y[i];
        }
        return 0;
    }

    CORE_NO_IDIOM size_t strlen(const char* s)
    {
        const char* p = s;
        while (*p)
            p++;
        return (size_t)(p - s);
    }

    CORE_NO_IDIOM int strcmp(const char* a, const char* b)
    {
        while (*a && *a == *b)
        {
            a++;
            b++;
        }
        return (int)(unsigned char)*a - (int)(unsigned char)*b;
    }

    //////////////////////////////////////////////////////////////////////////
    // Math: floor, ceil, sqrt, sin, cos, tan
    //////////////////////////////////////////////////////////////////////////

    CORE_NO_IDIOM float floorf(float x)
    {
        if (!(x > -8388608.0f && x < 8388608.0f) || x == 0.0f)
            return x;
        int i = (int)x;
        return (float)(i - (x < (float)i ? 1 : 0));
    }

    CORE_NO_IDIOM float ceilf(float x)
    {
        if (!(x > -8388608.0f && x < 8388608.0f) || x == 0.0f)
            return x;
        int i = (int)x;
        float r = (float)(i + (x > (float)i ? 1 : 0));
        return (r == 0.0f && x < 0.0f) ? -0.0f : r;
    }

    float sqrtf(float x)
    {
#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
        return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(x)));
#else
        return __builtin_sqrtf(x);
#endif
    }

    float sinf(float x);
    float cosf(float x);
    float tanf(float x);
}

namespace
{
    double coreKernelSin(double x)
    {
        const double S1 = -1.66666666416265235595e-01;
        const double S2 = 8.33333293858894631756e-03;
        const double S3 = -1.98393348360966317347e-04;
        const double S4 = 2.71831149398982190640e-06;
        double z = x * x;
        double w = z * z;
        double r = S3 + z * S4;
        double s = z * x;
        return (x + s * (S1 + z * S2)) + s * w * r;
    }

    double coreKernelCos(double x)
    {
        const double C0 = -4.99999997251031003120e-01;
        const double C1 = 4.16666233237390631894e-02;
        const double C2 = -1.38867637746099294692e-03;
        const double C3 = 2.43904487962774090654e-05;
        double z = x * x;
        double w = z * z;
        double r = C2 + z * C3;
        return ((1.0 + z * C0) + w * C1) + (w * z) * r;
    }

    bool coreReduce(float x, int* n, double* r)
    {
        if (!(x > -1048576.0f && x < 1048576.0f))
            return false;
        double xd = x;
        *n = (int)(xd * 6.36619772367581382433e-01 + (xd < 0.0 ? -0.5 : 0.5));
        *r = xd - (double)*n * 1.57079632673412561417e+00 - (double)*n * 6.07710050650619224932e-11;
        return true;
    }

    float coreNaN()
    {
        union { unsigned u; float f; } v = { 0x7fc00000u };
        return v.f;
    }
}

extern "C"
{
    float sinf(float x)
    {
        int n;
        double r;
        if (x == 0.0f)
            return x;
        if (!coreReduce(x, &n, &r))
            return coreNaN();
        switch (n & 3)
        {
        case 0: return (float)coreKernelSin(r);
        case 1: return (float)coreKernelCos(r);
        case 2: return (float)-coreKernelSin(r);
        default: return (float)-coreKernelCos(r);
        }
    }

    float cosf(float x)
    {
        int n;
        double r;
        if (!coreReduce(x, &n, &r))
            return coreNaN();
        switch (n & 3)
        {
        case 0: return (float)coreKernelCos(r);
        case 1: return (float)-coreKernelSin(r);
        case 2: return (float)-coreKernelCos(r);
        default: return (float)coreKernelSin(r);
        }
    }

    float tanf(float x)
    {
        int n;
        double r;
        if (x == 0.0f)
            return x;
        if (!coreReduce(x, &n, &r))
            return coreNaN();
        double s = coreKernelSin(r);
        double c = coreKernelCos(r);
        return (float)((n & 1) ? -c / s : s / c);
    }
}

#endif
