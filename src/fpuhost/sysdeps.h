#ifndef FPUHOST_SYSDEPS_H
#define FPUHOST_SYSDEPS_H

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t uae_u8;
typedef int8_t uae_s8;
typedef uint16_t uae_u16;
typedef int16_t uae_s16;
typedef uint32_t uae_u32;
typedef int32_t uae_s32;
typedef uint64_t uae_u64;
typedef int64_t uae_s64;
typedef uae_u32 uaecptr;

#define SIZEOF_LONG_DOUBLE __SIZEOF_LONG_DOUBLE__
#define REGPARAM
#define UVAL64(a) (a ## ul)

#endif
