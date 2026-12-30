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

#ifndef NO_CRT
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

// the NO_CRT version is in platform-windows.cpp
#if defined(ENABLE_ASSERTS) && !defined(NO_CRT)
#include <stdio.h>

void coreAssertFail(const char* expression, const char* file, int line, const char* message)
{
    fprintf(stderr, "%s(%d): assertion failed: %s %s\n", file, line, expression, message ? message : "");
    fflush(stderr);
    // execution continues when the debugger resumes, without a debugger the break ends the program
    DEBUGBREAK();
}
#endif


//////////////////////////////////////////////////////////////////////////
// C runtime replacement (NO_CRT)
//////////////////////////////////////////////////////////////////////////

#ifdef NO_CRT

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
    float expf(float);
}
#pragma function(memcpy, memmove, memset, memcmp, strlen, strcmp, floorf, ceilf, sqrtf, sinf, cosf, tanf, atan2f, expf)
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

    float expf(float x)
    {
        if (x != x)
            return x;
        if (x > 88.722839f)
        {
            uint32 infBits = 0x7f800000u;
            float result;
            memcpy(&result, &infBits, sizeof(result));
            return result;
        }
        if (x < -103.97208f)
            return 0.0f;

        const double invLn2 = 1.44269504088896340736;
        const double ln2 = 0.69314718055994530942;

        double xd = (double)x;
        double kf = xd * invLn2;
        int k = (int)(kf >= 0.0 ? kf + 0.5 : kf - 0.5);
        double r = xd - (double)k * ln2;

        double p = 1.0 + r * (1.0 + r * (0.5 + r * (1.0 / 6.0 + r * (1.0 / 24.0 + r * (1.0 / 120.0 + r * (1.0 / 720.0))))));

        // multiply by 2^k using IEEE-754 double exponent
        uint64 scaleBits = (uint64)(k + 1023) << 52;
        double scale;
        memcpy(&scale, &scaleBits, sizeof(scale));
        return (float)(p * scale);
    }
}

#endif

//////////////////////////////////////////////////////////////////////////
// String
//////////////////////////////////////////////////////////////////////////

size_t StringView::find(char c, size_t pos) const
{
    for (size_t i = pos; i < m_size; i++)
        if (m_data[i] == c)
            return i;
    return npos;
}

size_t StringView::find(StringView v, size_t pos) const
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

size_t StringView::rfind(char c) const
{
    for (size_t i = m_size; i > 0; i--)
        if (m_data[i - 1] == c)
            return i - 1;
    return npos;
}

void String::assign(const char* s, size_t n)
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

void String::append(const char* s, size_t n)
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

//////////////////////////////////////////////////////////////////////////
// Formatting
//////////////////////////////////////////////////////////////////////////

namespace
{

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

size_t formatFloatDigits(char* text, double value, int prec)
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

size_t formatBuffer(char* buf, size_t cap, const char* fmt, va_list args)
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
                while ((prec < 0 || n < (size_t)prec) && str[n])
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
            ASSERT(!"formatString: unsupported conversion");
            out.put('%');
            out.put(spec);
        }
    }

    if (cap)
        buf[out.len < cap ? out.len : cap - 1] = 0;

    return out.len;
}

}

String formatString(const char* fmt, ...)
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

StringView PushString(Arena* arena, StringView text)
{
    char* data = PushArray<char>(arena, text.size() + 1);
    if (text.size())
        memcpy(data, text.data(), text.size());
    return StringView(data, text.size());
}

StringView PushFormatV(Arena* arena, const char* fmt, va_list args)
{
    va_list copy;
    va_copy(copy, args);
    size_t length = formatBuffer(nullptr, 0, fmt, copy);
    va_end(copy);

    char* data = PushArray<char>(arena, length + 1);
    formatBuffer(data, length + 1, fmt, args);
    return StringView(data, length);
}

StringView PushFormat(Arena* arena, const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    StringView text = PushFormatV(arena, fmt, args);
    va_end(args);
    return text;
}

//////////////////////////////////////////////////////////////////////////
// Paths
//////////////////////////////////////////////////////////////////////////

bool isPathSeparator(char c)
{
#ifdef _WIN32
    return c == '/' || c == '\\';
#else
    return c == '/';
#endif
}

size_t pathRootLength(StringView path)
{
#ifdef _WIN32
    if (path.size() >= 2 && path[1] == ':')
        return path.size() > 2 && isPathSeparator(path[2]) ? 3 : 2;
#endif
    return !path.empty() && isPathSeparator(path[0]) ? 1 : 0;
}

StringView pathFileName(StringView path)
{
    size_t start = path.size();
    size_t root = pathRootLength(path);
    while (start > root && !isPathSeparator(path[start - 1]))
        start--;
    return path.substr(start);
}

StringView pathExtension(StringView path)
{
    StringView name = pathFileName(path);
    size_t dot = name.rfind('.');
    if (dot == StringView::npos || dot == 0 || name == "..")
        return name.substr(name.size());
    return name.substr(dot);
}

StringView pathStem(StringView path)
{
    StringView name = pathFileName(path);
    StringView extension = pathExtension(path);
    return name.substr(0, name.size() - extension.size());
}

StringView pathParent(StringView path)
{
    size_t root = pathRootLength(path);
    size_t end = path.size();
    while (end > root && !isPathSeparator(path[end - 1]))
        end--;
    while (end > root && isPathSeparator(path[end - 1]))
        end--;
    return path.substr(0, end);
}

StringView PushPathJoin(Arena* arena, StringView parent, StringView child)
{
    if (parent.empty() || pathRootLength(child))
        return PushString(arena, child);

    bool drive = pathRootLength(parent) == 2 && parent.size() == 2;
    size_t separator = !drive && !isPathSeparator(parent.back()) ? 1 : 0;
    size_t size = parent.size() + separator + child.size();

    char* data = PushArray<char>(arena, size + 1);
    memcpy(data, parent.data(), parent.size());
    if (separator)
        data[parent.size()] = '/';
    if (child.size())
        memcpy(data + parent.size() + separator, child.data(), child.size());
    return StringView(data, size);
}

//////////////////////////////////////////////////////////////////////////
// Hashing
//////////////////////////////////////////////////////////////////////////

// FNV-1a. String and StringView hash the same
size_t hashValue(StringView v)
{
    uint64 h = 0xCBF29CE484222325ull;
    for (char c : v)
    {
        h ^= (uint8)c;
        h *= 0x100000001B3ull;
    }
    return hashMix(h);
}

//////////////////////////////////////////////////////////////////////////
// Random
//////////////////////////////////////////////////////////////////////////

PCG32::PCG32(uint64 seed, uint64 sequence) : state(0), increment((sequence << 1) | 1)
{
    Next();
    state += seed;
    Next();
}

uint32 PCG32::Next(uint32 bound)
{
    uint32 threshold = (0u - bound) % bound;
    for (;;)
    {
        uint32 r = Next();
        if (r >= threshold)
            return r % bound;
    }
}

//////////////////////////////////////////////////////////////////////////
// Arena
//////////////////////////////////////////////////////////////////////////

#if defined(__SANITIZE_ADDRESS__)
extern "C" void __asan_poison_memory_region(void const volatile*, size_t);
extern "C" void __asan_unpoison_memory_region(void const volatile*, size_t);
#define ASAN_POISON(p, n) __asan_poison_memory_region(p, n)
#define ASAN_UNPOISON(p, n) __asan_unpoison_memory_region(p, n)
#else
#define ASAN_POISON(p, n) ((void)0)
#define ASAN_UNPOISON(p, n) ((void)0)
#endif

static size_t AlignUpPow2(size_t v, size_t a) { return (v + a - 1) & ~(a - 1); }

Arena* ArenaAlloc(const ArenaDesc& desc, const char* file, int line)
{
    const size_t page = 4096; // Windows: GetSystemInfo
    size_t reserve = desc.reserveSize;
    size_t commit = desc.reserveSize;
    uint32 flags = desc.flags;
    void* base = desc.backingBuffer;
    if (base)
    {
        flags |= ArenaFlag_NoChain | ArenaFlag_Backing;
        bool usable = reserve >= c_ArenaHeaderSize && ((size_t)base & (alignof(Arena) - 1)) == 0;
        if (!usable) ArenaFatal(desc.name, reserve, file, line);
    }
    else
    {
        reserve = AlignUpPow2(desc.reserveSize, page);
        commit = AlignUpPow2(desc.commitSize, page);
        if (commit > reserve) commit = reserve;
        base = ReserveMemory(reserve);
        if (!base || !CommitMemory(base, commit)) ArenaFatal(desc.name, reserve, file, line);
    }

    Arena* arena = (Arena*)base;
    *arena = Arena{};
    arena->current = arena;
    arena->flags = flags;
    arena->commitSize = desc.commitSize;
    arena->reserveSize = desc.reserveSize;
    arena->pos = c_ArenaHeaderSize;
    arena->committed = commit;
    arena->reserved = reserve;
    arena->name = desc.name;
    arena->file = file;
    arena->line = line;
    ASAN_POISON((uint8*)base + c_ArenaHeaderSize, commit - c_ArenaHeaderSize);
    return arena;
}

static void ReleaseChain(Arena* last)
{
    for (Arena* block = last, *prev = nullptr; block; block = prev)
    {
        prev = block->prev;
        ASAN_UNPOISON(block, block->committed);
        if (!(block->flags & ArenaFlag_Backing)) ReleaseMemory(block, block->reserved);
    }
}

void ArenaRelease(Arena* arena)
{
#if ARENA_FREE_LIST
    ReleaseChain(arena->freeLast); // before the chain, which holds 'arena'
#endif
    ReleaseChain(arena->current);
}

void* ArenaPush(Arena* arena, size_t size, size_t align, bool zero)
{
    if (size > (size_t)-1 / 2) ArenaFatal(arena->name, size, arena->file, arena->line);
    Arena* current = arena->current;
    size_t start = AlignUpPow2((size_t)current + current->pos, align) - (size_t)current;
    size_t end = start + size;

    if (current->reserved < end && !(arena->flags & ArenaFlag_NoChain))
    {
        Arena* block = nullptr;
#if ARENA_FREE_LIST
        for (Arena* b = arena->freeLast, *above = nullptr; b; above = b, b = b->prev)
        {
            if (b->reserved >= AlignUpPow2(b->pos, align) + size)
            {
                if (above) above->prev = b->prev; else arena->freeLast = b->prev;
                block = b;
                break;
            }
        }
#endif
        if (!block)
        {
            ArenaDesc desc = { arena->reserveSize, arena->commitSize, arena->flags, arena->name };
            if (size + c_ArenaHeaderSize + align > desc.reserveSize)
                desc.reserveSize = desc.commitSize = AlignUpPow2(size + c_ArenaHeaderSize + align, align);
            block = ArenaAlloc(desc, arena->file, arena->line);
        }
        block->basePos = current->basePos + current->reserved;
        block->prev = arena->current;
        arena->current = block;
        current = block;
        start = AlignUpPow2((size_t)current + current->pos, align) - (size_t)current;
        end = start + size;
    }

    if (current->reserved < end) ArenaFatal(arena->name, size, arena->file, arena->line);

    if (current->committed < end)
    {
        size_t step = AlignUpPow2(current->commitSize, 4096);
        size_t target = AlignUpPow2(end, step);
        if (target > current->reserved) target = current->reserved;
        uint8* at = (uint8*)current + current->committed;
        if (!CommitMemory(at, target - current->committed)) ArenaFatal(arena->name, size, arena->file, arena->line);
        ASAN_POISON(at, target - current->committed);
        current->committed = target;
    }

    void* result = (uint8*)current + start;
    current->pos = end;
    ASAN_UNPOISON(result, size);
    if (zero) memset(result, 0, size);
    return result;
}

size_t ArenaPos(Arena* arena) { return arena->current->basePos + arena->current->pos; }

void ArenaPopTo(Arena* arena, size_t pos)
{
    size_t target = pos < c_ArenaHeaderSize ? c_ArenaHeaderSize : pos;
    Arena* current = arena->current;
    for (Arena* prev = nullptr; current->basePos >= target; current = prev)
    {
        prev = current->prev;
#if ARENA_FREE_LIST
        current->pos = c_ArenaHeaderSize;
        current->prev = arena->freeLast;
        arena->freeLast = current;
        ASAN_POISON((uint8*)current + c_ArenaHeaderSize, current->committed - c_ArenaHeaderSize);
#else
        ASAN_UNPOISON(current, current->committed);
        ReleaseMemory(current, current->reserved);
#endif
    }
    arena->current = current;
    size_t newPos = target - current->basePos;
    if (newPos < c_ArenaHeaderSize) newPos = c_ArenaHeaderSize; // ArenaPop can land in a block header
    ASSERT(newPos <= current->pos);
    ASAN_POISON((uint8*)current + newPos, current->pos - newPos);
    current->pos = newPos;
}

void ArenaPop(Arena* arena, size_t amount)
{
    size_t pos = ArenaPos(arena);
    ArenaPopTo(arena, amount < pos ? pos - amount : 0);
}
void ArenaClear(Arena* arena) { ArenaPopTo(arena, 0); }
ArenaTemp ArenaTempBegin(Arena* arena) { return ArenaTemp{ arena, ArenaPos(arena) }; }
void ArenaTempEnd(ArenaTemp temp) { ArenaPopTo(temp.arena, temp.pos); }

ArenaTemp ScratchBegin(Arena* const* conflicts, size_t count)
{
    Arena** slots = ScratchSlots();
    for (size_t slot = 0; slot < 2; slot++)
    {
        Arena*& scratch = slots[slot];
        if (!scratch) scratch = ArenaAlloc({ .name = "scratch" });
        bool used = false;
        for (size_t i = 0; i < count; i++)
            used |= conflicts[i] == scratch;
        if (!used) return ArenaTempBegin(scratch);
    }
    ArenaFatal("scratch (every one conflicts)", 0, "?", 0);
}
