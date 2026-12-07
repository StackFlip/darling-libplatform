/*-
 * Copyright (c) 1990, 1993
 *	The Regents of the University of California.  All rights reserved.
 *
 * This code is derived from software contributed to Berkeley by
 * Chris Torek.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 4. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include <platform/string.h>

#if !_PLATFORM_OPTIMIZED_MEMMOVE

#if defined(__x86_64__)
typedef uint16_t xsim_u16 __attribute__((aligned(1), may_alias));
typedef uint32_t xsim_u32 __attribute__((aligned(1), may_alias));
typedef uint64_t xsim_u64 __attribute__((aligned(1), may_alias));
typedef uint64_t xsim_v16u __attribute__((vector_size(16), aligned(1), may_alias));

void *
_platform_memmove(void *dst0, const void *src0, size_t length)
{
	if (length == 0 || dst0 == src0) {
		return dst0;
	}
	uint8_t *d = (uint8_t *)dst0;
	const uint8_t *s = (const uint8_t *)src0;

	if (length <= 32) {
		if (length >= 16) {
			xsim_v16u v0 = *(const xsim_v16u *)s;
			xsim_v16u v1 = *(const xsim_v16u *)(s + length - 16);
			*(xsim_v16u *)d = v0;
			*(xsim_v16u *)(d + length - 16) = v1;
			return dst0;
		}
		if (length >= 8) {
			uint64_t v0 = *(const xsim_u64 *)s;
			uint64_t v1 = *(const xsim_u64 *)(s + length - 8);
			*(xsim_u64 *)d = v0;
			*(xsim_u64 *)(d + length - 8) = v1;
			return dst0;
		}
		if (length >= 4) {
			uint32_t v0 = *(const xsim_u32 *)s;
			uint32_t v1 = *(const xsim_u32 *)(s + length - 4);
			*(xsim_u32 *)d = v0;
			*(xsim_u32 *)(d + length - 4) = v1;
			return dst0;
		}
		if (length >= 2) {
			uint16_t v0 = *(const xsim_u16 *)s;
			uint8_t v1 = s[length - 1];
			*(xsim_u16 *)d = v0;
			d[length - 1] = v1;
			return dst0;
		}
		*d = *s;
		return dst0;
	}

	uintptr_t diff = (uintptr_t)d - (uintptr_t)s;
	if (diff >= length) {
		if (length <= 256) {
			uint8_t *d_end = d + length;
			xsim_v16u tail = *(const xsim_v16u *)(s + length - 16);
			while (length > 16) {
				*(xsim_v16u *)d = *(const xsim_v16u *)s;
				d += 16;
				s += 16;
				length -= 16;
				__asm__ __volatile__("" : "+r"(d), "+r"(s) : : "memory");
			}
			*(xsim_v16u *)(d_end - 16) = tail;
		} else {
			__asm__ __volatile__(
				"rep movsb"
				: "+D"(d), "+S"(s), "+c"(length)
				:
				: "memory"
			);
		}
		return dst0;
	}

	/* Overlapping backwards copy; avoid flipping DF via std/cld. */
	xsim_v16u head = *(const xsim_v16u *)s;
	size_t rem = length;
	while (rem > 16) {
		rem -= 16;
		*(xsim_v16u *)(d + rem) = *(const xsim_v16u *)(s + rem);
		__asm__ __volatile__("" : : : "memory");
	}
	*(xsim_v16u *)d = head;
	return dst0;
}
#else

#include <sys/types.h>

/*
 * sizeof(word) MUST BE A POWER OF TWO
 * SO THAT wmask BELOW IS ALL ONES
 */
typedef	long word;		/* "word" used for optimal copy speed */

#define	wsize	sizeof(word)
#define	wmask	(wsize - 1)

/*
 * Copy a block of memory, handling overlap.
 * This is the routine that actually implements
 * (the portable versions of) bcopy, memcpy, and memmove.
 */

void *
_platform_memmove(void *dst0, const void *src0, size_t length)
{
	char *dst = dst0;
	const char *src = src0;
	size_t t;

	if (length == 0 || dst == src)		/* nothing to do */
		goto done;

	/*
	 * Macros: loop-t-times; and loop-t-times, t>0
	 */
#define	TLOOP(s) if (t) TLOOP1(s)
#define	TLOOP1(s) do { s; } while (--t)

	if ((unsigned long)dst < (unsigned long)src) {
		/*
		 * Copy forward.
		 */
		t = (uintptr_t)src;	/* only need low bits */
		if ((t | (uintptr_t)dst) & wmask) {
			/*
			 * Try to align operands.  This cannot be done
			 * unless the low bits match.
			 */
			if ((t ^ (uintptr_t)dst) & wmask || length < wsize)
				t = length;
			else
				t = wsize - (t & wmask);
			length -= t;
			TLOOP1(*dst++ = *src++);
		}
		/*
		 * Copy whole words, then mop up any trailing bytes.
		 */
		t = length / wsize;
		TLOOP(*(word *)dst = *(word *)src; src += wsize; dst += wsize);
		t = length & wmask;
		TLOOP(*dst++ = *src++);
	} else {
		/*
		 * Copy backwards.  Otherwise essentially the same.
		 * Alignment works as before, except that it takes
		 * (t&wmask) bytes to align, not wsize-(t&wmask).
		 */
		src += length;
		dst += length;
		t = (uintptr_t)src;
		if ((t | (uintptr_t)dst) & wmask) {
			if ((t ^ (uintptr_t)dst) & wmask || length <= wsize)
				t = length;
			else
				t &= wmask;
			length -= t;
			TLOOP1(*--dst = *--src);
		}
		t = length / wsize;
		TLOOP(src -= wsize; dst -= wsize; *(word *)dst = *(word *)src);
		t = length & wmask;
		TLOOP(*--dst = *--src);
	}
done:
	return (dst0);
}
#endif

#if VARIANT_STATIC
void *
memmove(void *dst0, const void *src0, size_t length)
{
	return _platform_memmove(dst0, src0, length);
}

void *
memcpy(void *dst0, const void *src0, size_t length)
{
	return _platform_memmove(dst0, src0, length);
}
#endif

#endif