/* The game's memory on the Xbox 360, a big-endian machine: it keeps the byte order of the PC. The exe's data, the files it reads into its own
   structures and the code that looks at one byte of a number all count on it. M16, M32, MF and MD (rt.h) give these types: they read and
   write numbers with the bytes turned round, which the processor does in one instruction for the integers. */
#pragma once
#define LE_TYPE(N, T, I, SWAP) struct __attribute__((packed, may_alias)) N { I r; \
    RT_INLINE_M operator T() const { I i = SWAP(r); T v; __builtin_memcpy(&v, &i, sizeof v); return v; } \
    RT_INLINE_M N &operator=(T v) { I i; __builtin_memcpy(&i, &v, sizeof v); r = SWAP(i); return *this; } \
    RT_INLINE_M N &operator=(const N &o) { r = o.r; return *this; } \
    RT_INLINE_M N &operator+=(T v) { return *this = (T)((T)*this + v); } RT_INLINE_M N &operator-=(T v) { return *this = (T)((T)*this - v); } \
    RT_INLINE_M T operator++(int) { T v = *this; *this = (T)(v + 1); return v; } RT_INLINE_M T operator--(int) { T v = *this; *this = (T)(v - 1); return v; } }
#define RT_INLINE_M inline __attribute__((always_inline))
LE_TYPE(m16, u16, u16, __builtin_bswap16);
LE_TYPE(m32, u32, u32, __builtin_bswap32);
LE_TYPE(mf, float, u32, __builtin_bswap32);
LE_TYPE(md, double, u64, __builtin_bswap64);
RT_INLINE_M m32 &operator|=(m32 &a, u32 v) { return a = (u32)a | v; }
RT_INLINE_M m32 &operator&=(m32 &a, u32 v) { return a = (u32)a & v; }
RT_INLINE_M m32 &operator^=(m32 &a, u32 v) { return a = (u32)a ^ v; }
RT_INLINE_M m16 &operator|=(m16 &a, u32 v) { return a = (u16)((u16)a | v); }
RT_INLINE_M m16 &operator&=(m16 &a, u32 v) { return a = (u16)((u16)a & v); }
