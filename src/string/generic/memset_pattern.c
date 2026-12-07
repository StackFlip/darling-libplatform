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
typedef uint64_t xsim_v16u __attribute__((vector_size(16), aligned(1), may_alias));

static inline void
xsim_copy_lt16_safe(uint8_t *d, const uint8_t *s, size_t n)
{
	if (n >= 8) {
		uint64_t lo = *(const xsim_u64 *)s;
		uint64_t hi = *(const xsim_u64 *)(s + n - 8);
		*(xsim_u64 *)d = lo;
		*(xsim_u64 *)(d + n - 8) = hi;
		return;
	}
	if (n >= 4) {
		uint32_t lo = *(const xsim_u32 *)s;
		uint32_t hi = *(const xsim_u32 *)(s + n - 4);
		*(xsim_u32 *)d = lo;
		*(xsim_u32 *)(d + n - 4) = hi;
		return;
	}
	if (n >= 2) {
		uint16_t h = *(const xsim_u16 *)s;
		uint8_t last = s[n - 1];
		*(xsim_u16 *)d = h;
		d[n - 1] = last;
		return;
	}
	if (n == 1) {
		*d = *s;
	}
}
#endif

#if !_PLATFORM_OPTIMIZED_MEMSET_PATTERN4

void
_platform_memset_pattern4(void *b, const void *pattern4, size_t len)
{
#if defined(__x86_64__)
	if (len == 0) {
		return;
	}
	if (__builtin_expect(len < 4, 0)) {
		xsim_copy_lt16_safe((uint8_t *)b, (const uint8_t *)pattern4, len);
		return;
	}
	uint32_t p32 = *(const xsim_u32 *)pattern4;
	uint8_t *d = (uint8_t *)b;
	uint64_t p64 = (uint64_t)p32 | ((uint64_t)p32 << 32);
	size_t qwords = len >> 3;
	if (qwords != 0) {
		__asm__ __volatile__(
			"rep stosq"
			: "+D"(d), "+c"(qwords)
			: "a"(p64)
			: "memory"
		);
	}
	size_t rem = len & 7U;
	if (rem >= 4) {
		*(xsim_u32 *)d = p32;
		d += 4;
		rem -= 4;
	}
	if (rem != 0) {
		const uint8_t *pat_bytes = (const uint8_t *)&p32;
		if (rem >= 2) {
			d[0] = pat_bytes[0];
			d[1] = pat_bytes[1];
			d += 2;
			pat_bytes += 2;
			rem -= 2;
		}
		if (rem & 1U) {
			*d = *pat_bytes;
		}
	}
#else
	char * start = (char *)b;
	char * p = (char *)b;
	while ((start + len) - p >= 4) {
		_platform_memmove(p, pattern4, 4);
		p += 4;
	}
	if ((start + len) - p != 0) {
		_platform_memmove(p, pattern4, (start + len) - p);
	}
#endif
}

#if VARIANT_STATIC
void
memset_pattern4(void *b, const void *pattern4, size_t len)
{
	return _platform_memset_pattern4(b, pattern4, len);
}
#endif

#endif


#if !_PLATFORM_OPTIMIZED_MEMSET_PATTERN8

void
_platform_memset_pattern8(void *b, const void *pattern8, size_t len)
{
#if defined(__x86_64__)
	if (len == 0) {
		return;
	}
	if (__builtin_expect(len < 8, 0)) {
		xsim_copy_lt16_safe((uint8_t *)b, (const uint8_t *)pattern8, len);
		return;
	}
	uint64_t p64 = *(const xsim_u64 *)pattern8;
	uint8_t *d = (uint8_t *)b;
	size_t qwords = len >> 3;
	__asm__ __volatile__(
		"rep stosq"
		: "+D"(d), "+c"(qwords)
		: "a"(p64)
		: "memory"
	);
	size_t rem = len & 7U;
	if (rem != 0) {
		xsim_copy_lt16_safe(d, (const uint8_t *)&p64, rem);
	}
#else
	char * start = (char *)b;
	char * p = (char *)b;
	while ((start + len) - p >= 8) {
		_platform_memmove(p, pattern8, 8);
		p += 8;
	}
	if ((start + len) - p != 0) {
		_platform_memmove(p, pattern8, (start + len) - p);
	}
#endif
}

#if VARIANT_STATIC
void
memset_pattern8(void *b, const void *pattern8, size_t len)
{
	return _platform_memset_pattern8(b, pattern8, len);
}
#endif

#endif


#if !_PLATFORM_OPTIMIZED_MEMSET_PATTERN16

void
_platform_memset_pattern16(void *b, const void *pattern16, size_t len)
{
#if defined(__x86_64__)
	if (len == 0) {
		return;
	}
	if (__builtin_expect(len < 16, 0)) {
		xsim_copy_lt16_safe((uint8_t *)b, (const uint8_t *)pattern16, len);
		return;
	}
	const uint8_t *ps = (const uint8_t *)pattern16;
	uint64_t lo = ((const xsim_u64 *)ps)[0];
	uint64_t hi = ((const xsim_u64 *)ps)[1];
	xsim_v16u v = { lo, hi };
	uint8_t *d = (uint8_t *)b;
	while (len >= 64) {
		((xsim_v16u *)d)[0] = v;
		((xsim_v16u *)d)[1] = v;
		((xsim_v16u *)d)[2] = v;
		((xsim_v16u *)d)[3] = v;
		d += 64;
		len -= 64;
		__asm__ __volatile__("" : "+r"(d) : : "memory");
	}
	while (len >= 16) {
		*(xsim_v16u *)d = v;
		d += 16;
		len -= 16;
		__asm__ __volatile__("" : "+r"(d) : : "memory");
	}
	if (len != 0) {
		uint8_t pat[16];
		*(xsim_v16u *)pat = v;
		xsim_copy_lt16_safe(d, pat, len);
	}
#else
	char * start = (char *)b;
	char * p = (char *)b;
	while ((start + len) - p >= 16) {
		_platform_memmove(p, pattern16, 16);
		p += 16;
	}
	if ((start + len) - p != 0) {
		_platform_memmove(p, pattern16, (start + len) - p);
	}
#endif
}

#if VARIANT_STATIC
void
memset_pattern16(void *b, const void *pattern16, size_t len)
{
	return _platform_memset_pattern16(b, pattern16, len);
}
#endif

#endif