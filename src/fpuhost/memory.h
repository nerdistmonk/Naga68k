#ifndef FPUHOST_MEMORY_H
#define FPUHOST_MEMORY_H

#include "sysdeps.h"
#include "FPUBRIDG.h"

static inline uae_u32 get_byte(uaecptr a) { return CPU_GetByte(a); }
static inline uae_u32 get_word(uaecptr a) { return CPU_GetWord(a); }
static inline uae_u32 get_long(uaecptr a) { return CPU_GetLong(a); }
static inline void put_byte(uaecptr a, uae_u32 v) { CPU_PutByte(a, v); }
static inline void put_word(uaecptr a, uae_u32 v) { CPU_PutWord(a, v); }
static inline void put_long(uaecptr a, uae_u32 v) { CPU_PutLong(a, v); }

/* only feeds a debug dump that is compiled out */
static inline uae_u8 *get_real_address(uaecptr)
{
	static uae_u8 nothing[128];

	return nothing + 64;
}

#endif
