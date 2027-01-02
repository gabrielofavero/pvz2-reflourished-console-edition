/* AArch64 math calls use v0 and v1 for arguments, and v0 for floating-point results.
 * SPDX-License-Identifier: GPL-2.0-only */
#ifndef GUEST_MATH_H
#define GUEST_MATH_H

static int startup_math(void *cpu, const char *name, unsigned long long *x)
{
    char *v0 = (char *)cpu + SNX_CPU_V;
    const char *v1 = v0 + 16;

#define MATH1(type, function) \
    if (!strcmp(name, #function)) { \
        type value; \
        memcpy(&value, v0, sizeof value); \
        value = function(value); \
        memcpy(v0, &value, sizeof value); \
        return 1; \
    }
#define MATH2(type, function) \
    if (!strcmp(name, #function)) { \
        type left, right; \
        memcpy(&left, v0, sizeof left); \
        memcpy(&right, v1, sizeof right); \
        left = function(left, right); \
        memcpy(v0, &left, sizeof left); \
        return 1; \
    }

    MATH1(double, acos)
    MATH1(float, acosf)
    MATH1(double, asin)
    MATH1(float, asinf)
    MATH1(float, atanf)
    MATH2(double, atan2)
    MATH2(float, atan2f)
    MATH1(double, cos)
    MATH1(float, cosf)
    MATH1(double, exp)
    MATH2(double, fmod)
    MATH2(float, fmodf)
    MATH1(double, log)
    MATH1(float, logf)
    MATH1(double, log10)
    MATH1(float, log10f)
    MATH2(double, pow)
    MATH2(float, powf)
    MATH1(double, sin)
    MATH1(float, sinf)
    MATH1(double, sqrt)
    MATH1(float, sqrtf)
    MATH1(float, tanf)

#undef MATH1
#undef MATH2

    if (!strcmp(name, "sincosf")) {
        float angle;
        memcpy(&angle, v0, sizeof angle);
        *(float *)startup_host_ptr(cpu, x[0]) = sinf(angle);
        *(float *)startup_host_ptr(cpu, x[1]) = cosf(angle);
        return 1;
    }
    if (!strcmp(name, "lroundf")) {
        float value;
        memcpy(&value, v0, sizeof value);
        /* Bionic long is 64-bit on AArch64. */
        x[0] = (uint64_t)llroundf(value);
        return 1;
    }
    return 0;
}

#endif /* GUEST_MATH_H */
