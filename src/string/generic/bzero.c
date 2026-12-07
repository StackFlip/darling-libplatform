/*
 * Copyright (c) 2013 Apple Inc. All rights reserved.
 *
 * @APPLE_LICENSE_HEADER_START@
 * 
 * This file contains Original Code and/or Modifications of Original Code
 * as defined in and that are subject to the Apple Public Source License
 * Version 2.0 (the 'License'). You may not use this file except in
 * compliance with the License. Please obtain a copy of the License at
 * http://www.opensource.apple.com/apsl/ and read it before using this
 * file.
 * 
 * The Original Code and all software distributed under the License are
 * distributed on an 'AS IS' basis, WITHOUT WARRANTY OF ANY KIND, EITHER
 * EXPRESS OR IMPLIED, AND APPLE HEREBY DISCLAIMS ALL SUCH WARRANTIES,
 * INCLUDING WITHOUT LIMITATION, ANY WARRANTIES OF MERCHANTABILITY AND
 * FITNESS FOR A PARTICULAR PURPOSE, QUIET ENJOYMENT OR NON-INFRINGEMENT.
 * Please see the License for the specific language governing rights and
 * limitations under the License.
 * 
 * @APPLE_LICENSE_HEADER_END@
 */

#include <platform/string.h>

#if defined(__x86_64__)
typedef uint16_t xsim_u16 __attribute__((aligned(1), may_alias));
typedef uint32_t xsim_u32 __attribute__((aligned(1), may_alias));
typedef uint64_t xsim_u64 __attribute__((aligned(1), may_alias));
#endif

#if !VARIANT_STATIC
// to satisfy compiler-generated memset inside libplatform (e.g. makecontext)
__attribute__((visibility("hidden")))
void *
memset(void *b, int c, size_t len)
{
	return _platform_memset(b, c, len);
}
#endif

#if !_PLATFORM_OPTIMIZED_MEMSET

void *
_platform_memset(void *b, int c, size_t len) {
#if defined(__x86_64__)
	uint8_t byte = (uint8_t)c;
	if (__builtin_expect(len < 32, 0)) {
		uint8_t *p = (uint8_t *)b;
		if (len >= 16) {
			uint64_t pat = (uint64_t)byte * 0x0101010101010101ULL;
			((xsim_u64 *)p)[0] = pat;
			((xsim_u64 *)p)[1] = pat;
			((xsim_u64 *)(p + len - 16))[0] = pat;
			((xsim_u64 *)(p + len - 16))[1] = pat;
			return b;
		}
		if (len >= 8) {
			uint64_t pat = (uint64_t)byte * 0x0101010101010101ULL;
			((xsim_u64 *)p)[0] = pat;
			((xsim_u64 *)(p + len - 8))[0] = pat;
			return b;
		}
		if (len >= 4) {
			uint32_t pat32 = (uint32_t)byte * 0x01010101U;
			((xsim_u32 *)p)[0] = pat32;
			((xsim_u32 *)(p + len - 4))[0] = pat32;
			return b;
		}
		if (len >= 2) {
			uint16_t pat16 = (uint16_t)byte * 0x0101U;
			*(xsim_u16 *)p = pat16;
			p[len - 1] = byte;
			return b;
		}
		if (len == 1) {
			*p = byte;
		}
		return b;
	}
	if (len <= 256) {
		uint64_t pat = (uint64_t)byte * 0x0101010101010101ULL;
		uint8_t *d = (uint8_t *)b;
		size_t qwords = len >> 3;
		__asm__ __volatile__(
			"rep stosq"
			: "+D"(d), "+c"(qwords)
			: "a"(pat)
			: "memory"
		);
		if (len & 7U) {
			*(xsim_u64 *)((uint8_t *)b + len - 8) = pat;
		}
		return b;
	}
	{
		uint8_t *d = (uint8_t *)b;
		size_t cnt = len;
		__asm__ __volatile__(
			"rep stosb"
			: "+D"(d), "+c"(cnt)
			: "a"(byte)
			: "memory"
		);
	}
	return b;
#else
	unsigned char pattern[4];

	pattern[0] = (unsigned char)c;
	pattern[1] = (unsigned char)c;
	pattern[2] = (unsigned char)c;
	pattern[3] = (unsigned char)c;

	_platform_memset_pattern4(b, pattern, len);
	return b;
#endif
}

#if VARIANT_STATIC
void *
memset(void *b, int c, size_t len) {
	return _platform_memset(b, c, len);
}
#endif

#endif


#if !_PLATFORM_OPTIMIZED_BZERO

void
_platform_bzero(void *s, size_t n)
{
	_platform_memset(s, 0, n);
}

#if VARIANT_STATIC
void
bzero(void *s, size_t n) {
	_platform_bzero(s, n);
}

void
__bzero(void *s, size_t n) {
	_platform_bzero(s, n);
}
#endif

#endif