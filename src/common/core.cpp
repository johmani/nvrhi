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
    float atan2f(float, float);
    float fabsf(float);
}
#pragma function(memcpy, memmove, memset, memcmp, strlen, strcmp, floorf, ceilf, sqrtf, sinf, cosf, tanf, atan2f)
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
    // Math: floor, ceil, fabs, sqrt, sin, cos, tan, atan2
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

    CORE_NO_IDIOM float fabsf(float x)
    {
        union { float f; unsigned u; } v = { x };
        v.u &= 0x7fffffffu;
        return v.f;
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
    double coreSinPoly(double x)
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

    double coreCosPoly(double x)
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

    bool coreReduceAngle(float x, int* n, double* r)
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

    // https://git.musl-libc.org/cgit/musl/tree/src/math/atanf.c
    float coreAtan(float x)
    {
        const float high[] = { 4.6364760399e-01f, 7.8539812565e-01f, 9.8279368877e-01f, 1.5707962513e+00f };
        const float low[] = { 5.0121582440e-09f, 3.7748947079e-08f, 3.4473217170e-08f, 7.5497894159e-08f };
        const float a[] = { 3.3333328366e-01f, -1.9999158382e-01f, 1.4253635705e-01f, -1.0648017377e-01f, 6.1687607318e-02f };

        union { float f; unsigned u; } v = { x };
        unsigned sign = v.u >> 31;
        unsigned ix = v.u & 0x7fffffffu;
        int id = -1;

        if (ix >= 0x4c800000u) // |x| >= 2^26
        {
            if (x != x)
                return x;
            return sign ? -high[3] : high[3];
        }

        if (ix < 0x3ee00000u) // |x| < 0.4375
        {
            if (ix < 0x39800000u) // |x| < 2^-12
                return x;
        }
        else
        {
            v.u = ix;
            x = v.f;
            if (ix < 0x3f300000u)      { id = 0; x = (2.0f * x - 1.0f) / (2.0f + x); }
            else if (ix < 0x3f980000u) { id = 1; x = (x - 1.0f) / (x + 1.0f); }
            else if (ix < 0x401c0000u) { id = 2; x = (x - 1.5f) / (1.0f + 1.5f * x); }
            else                       { id = 3; x = -1.0f / x; }
        }

        float z = x * x;
        float w = z * z;
        float s1 = z * (a[0] + w * (a[2] + w * a[4]));
        float s2 = w * (a[1] + w * a[3]);
        if (id < 0)
            return x - x * (s1 + s2);

        z = high[id] - ((x * (s1 + s2) - low[id]) - x);
        return sign ? -z : z;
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
        if (!coreReduceAngle(x, &n, &r))
            return coreNaN();
        switch (n & 3)
        {
        case 0: return (float)coreSinPoly(r);
        case 1: return (float)coreCosPoly(r);
        case 2: return (float)-coreSinPoly(r);
        default: return (float)-coreCosPoly(r);
        }
    }

    float cosf(float x)
    {
        int n;
        double r;
        if (!coreReduceAngle(x, &n, &r))
            return coreNaN();
        switch (n & 3)
        {
        case 0: return (float)coreCosPoly(r);
        case 1: return (float)-coreSinPoly(r);
        case 2: return (float)-coreCosPoly(r);
        default: return (float)coreSinPoly(r);
        }
    }

    // https://git.musl-libc.org/cgit/musl/tree/src/math/atan2f.c
    float atan2f(float y, float x)
    {
        const float pi = 3.1415927410e+00f;
        const float piLow = -8.7422776573e-08f;

        if (x != x || y != y)
            return x + y;

        union { float f; unsigned u; } vx = { x }, vy = { y };
        unsigned ix = vx.u;
        unsigned iy = vy.u;
        if (ix == 0x3f800000u) // x = 1
            return coreAtan(y);

        unsigned m = ((iy >> 31) & 1) | ((ix >> 30) & 2); // 2 * sign(x) + sign(y)
        ix &= 0x7fffffffu;
        iy &= 0x7fffffffu;

        if (iy == 0)
            return m < 2 ? y : (m == 2 ? pi : -pi);

        if (ix == 0)
            return (m & 1) ? -pi / 2 : pi / 2;

        if (ix == 0x7f800000u)
        {
            if (iy == 0x7f800000u)
            {
                float z = (m & 2) ? 3 * pi / 4 : pi / 4;
                return (m & 1) ? -z : z;
            }

            float z = (m & 2) ? pi : 0.0f;
            return (m & 1) ? -z : z;
        }

        if (ix + (26u << 23) < iy || iy == 0x7f800000u) // |y / x| > 2^26
            return (m & 1) ? -pi / 2 : pi / 2;

        float z = 0.0f;
        if (!((m & 2) && iy + (26u << 23) < ix))
            z = coreAtan(fabsf(y / x));

        switch (m)
        {
        case 0: return z;
        case 1: return -z;
        case 2: return pi - (z - piLow);
        default: return (z - piLow) - pi;
        }
    }

    float tanf(float x)
    {
        int n;
        double r;
        if (x == 0.0f)
            return x;
        if (!coreReduceAngle(x, &n, &r))
            return coreNaN();
        double s = coreSinPoly(r);
        double c = coreCosPoly(r);
        return (float)((n & 1) ? -c / s : s / c);
    }
}

#endif
