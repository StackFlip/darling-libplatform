/*
 * SSE2 is part of the x86_64 baseline. Always align 16-byte reads so
 * looking for a terminator never fetches from the next page. Only store
 * whole vectors when all 16 destination bytes are known to be writable.
 */

#include <platform/string.h>
#include <emmintrin.h>

typedef unsigned char byte;

static inline __m128i
load_block(const void *p)
{
	return _mm_load_si128((const __m128i *)p);
}

static inline unsigned
matches(__m128i block, __m128i target)
{
	return (unsigned)_mm_movemask_epi8(_mm_cmpeq_epi8(block, target));
}

/* Return n if the byte is absent. Keep bounded loads inside the range. */
static inline size_t
scan(const byte *s, byte c, size_t n)
{
	size_t i = 0;
	while (i < n && ((uintptr_t)(s + i) & 15)) {
		if (s[i] == c)
			return i;
		i++;
	}

	const __m128i target = _mm_set1_epi8((char)c);
	while (n - i >= 16) {
		unsigned mask = matches(load_block(s + i), target);
		if (mask)
			return i + __builtin_ctz(mask);
		i += 16;
	}
	while (i < n && s[i] != c)
		i++;
	return i;
}

/* Start in the aligned block containing s, ignoring any earlier matches.
 * The next block is safe to read only after ruling out a NUL in this one. */
static inline const char *
find_or_nul(const char *s, char c)
{
	const __m128i target = _mm_set1_epi8(c);
	const __m128i zero = _mm_setzero_si128();
	unsigned offset = (uintptr_t)s & 15;
	const char *p = (const char *)((uintptr_t)s - offset);
	__m128i block = load_block(p);
	unsigned mask = matches(block, target) | matches(block, zero);
	mask &= 0xffffu << offset;
	while (!mask) {
		p += 16;
		block = load_block(p);
		mask = matches(block, target) | matches(block, zero);
	}
	return p + __builtin_ctz(mask);
}

size_t
_platform_strlen(const char *str)
{
	return (size_t)(find_or_nul(str, 0) - str);
}

size_t
_platform_strnlen(const char *s, size_t maxlen)
{
	return scan((const byte *)s, 0, maxlen);
}

void *
_platform_memchr(const void *s, int c, size_t n)
{
	size_t i = scan(s, (byte)c, n);
	return i == n ? NULL : (byte *)s + i;
}

char *
_platform_strchr(const char *s, int c)
{
	const char *p = find_or_nul(s, (char)c);
	return *p == (char)c ? (char *)p : NULL;
}

static inline unsigned
differences(__m128i a, __m128i b, int string)
{
	unsigned mask = matches(a, b) ^ 0xffffu;
	if (string)
		mask |= matches(a, _mm_setzero_si128());
	return mask;
}

/* x86 pages are at least 4 KiB and aligned to that boundary. */
static inline int
fits_in_page(const void *p, size_t width)
{
	return ((uintptr_t)p & 4095) <= 4096 - width;
}

/* The first mismatch or NUL decides the result. A NUL in b either
 * mismatches a, or is also a NUL in a. */
static inline int
compare(const byte *a, const byte *b, size_t n, int string)
{
	if ((((uintptr_t)a ^ (uintptr_t)b) & 15) == 0) {
		while (n && ((uintptr_t)a & 15)) {
			if (*a != *b || (string && !*a))
				return *a - *b;
			a++;
			b++;
			n--;
		}
		while (n >= 16) {
			unsigned mask = differences(load_block(a), load_block(b), string);
			if (mask) {
				unsigned i = __builtin_ctz(mask);
				return a[i] - b[i];
			}
			a += 16;
			b += 16;
			n -= 16;
		}
	} else {
		/* Different offsets can never align together. Use 8-byte loads
		 * and step bytewise near either 4 KiB x86 page boundary. */
		while (n >= 8) {
			if (string && (!fits_in_page(a, 8) || !fits_in_page(b, 8))) {
				if (*a != *b || !*a)
					return *a - *b;
				a++;
				b++;
				n--;
				continue;
			}
			__m128i x = _mm_loadl_epi64((const __m128i_u *)a);
			__m128i y = _mm_loadl_epi64((const __m128i_u *)b);
			unsigned mask = differences(x, y, string) & 0xffu;
			if (mask) {
				unsigned i = __builtin_ctz(mask);
				return a[i] - b[i];
			}
			a += 8;
			b += 8;
			n -= 8;
		}
	}
	while (n) {
		if (*a != *b || (string && !*a))
			return *a - *b;
		a++;
		b++;
		n--;
	}
	return 0;
}

int
_platform_strcmp(const char *s1, const char *s2)
{
	return compare((const byte *)s1, (const byte *)s2, SIZE_MAX, 1);
}

int
_platform_strncmp(const char *s1, const char *s2, size_t n)
{
	return compare((const byte *)s1, (const byte *)s2, n, 1);
}

int
_platform_memcmp(const void *s1, const void *s2, size_t n)
{
	return compare(s1, s2, n, 0);
}

typedef uint64_t unaligned64 __attribute__((aligned(1), may_alias));
typedef uint32_t unaligned32 __attribute__((aligned(1), may_alias));
typedef uint16_t unaligned16 __attribute__((aligned(1), may_alias));

/* Copy fewer than 16 bytes. Read both ends before writing either so the
 * stores work for either overlap direction, even when the ends overlap. */
static inline void
copy_short(byte *d, const byte *s, size_t n)
{
	if (n >= 8) {
		uint64_t first = *(const unaligned64 *)s;
		uint64_t last = *(const unaligned64 *)(s + n - 8);
		*(unaligned64 *)d = first;
		*(unaligned64 *)(d + n - 8) = last;
	} else if (n >= 4) {
		uint32_t first = *(const unaligned32 *)s;
		uint32_t last = *(const unaligned32 *)(s + n - 4);
		*(unaligned32 *)d = first;
		*(unaligned32 *)(d + n - 4) = last;
	} else if (n >= 2) {
		uint16_t first = *(const unaligned16 *)s;
		uint16_t last = *(const unaligned16 *)(s + n - 2);
		*(unaligned16 *)d = first;
		*(unaligned16 *)(d + n - 2) = last;
	} else if (n) {
		*d = *s;
	}
}

void *
_platform_memmove(void *dst, const void *src, size_t n)
{
	byte *d = dst;
	const byte *s = src;
	if (n < 16) {
		copy_short(d, s, n);
		return dst;
	}
	if (d == s)
		return dst;

	/* Only a destination starting inside the source needs a backward copy. */
	if ((uintptr_t)d - (uintptr_t)s < n) {
		size_t tail = (uintptr_t)(s + n) & 15;
		n -= tail;
		copy_short(d + n, s + n, tail);
		while (n >= 16) {
			n -= 16;
			_mm_storeu_si128((__m128i_u *)(d + n), load_block(s + n));
		}
	} else {
		size_t head = -(uintptr_t)s & 15;
		copy_short(d, s, head);
		d += head;
		s += head;
		n -= head;
		while (n >= 16) {
			_mm_storeu_si128((__m128i_u *)d, load_block(s));
			d += 16;
			s += 16;
			n -= 16;
		}
	}
	copy_short(d, s, n);
	return dst;
}

char *
_platform_strcpy(char *restrict dst, const char *restrict src)
{
	char *d = dst;
	while ((uintptr_t)src & 15) {
		if (!(*d++ = *src++))
			return dst;
	}
	for (;;) {
		__m128i block = load_block(src);
		if (matches(block, _mm_setzero_si128()))
			break;
		_mm_storeu_si128((__m128i_u *)d, block);
		src += 16;
		d += 16;
	}
	while ((*d++ = *src++))
		;
	return dst;
}

#if VARIANT_STATIC
size_t
strlen(const char *s)
{
	return _platform_strlen(s);
}

size_t
strnlen(const char *s, size_t n)
{
	return _platform_strnlen(s, n);
}

char *
strchr(const char *s, int c)
{
	return _platform_strchr(s, c);
}

int
strcmp(const char *s1, const char *s2)
{
	return _platform_strcmp(s1, s2);
}

int
strncmp(const char *s1, const char *s2, size_t n)
{
	return _platform_strncmp(s1, s2, n);
}

char *
strcpy(char *restrict dst, const char *restrict src)
{
	return _platform_strcpy(dst, src);
}

void *
memchr(const void *s, int c, size_t n)
{
	return _platform_memchr(s, c, n);
}

int
memcmp(const void *s1, const void *s2, size_t n)
{
	return _platform_memcmp(s1, s2, n);
}

int
bcmp(const void *s1, const void *s2, size_t n)
{
	return _platform_memcmp(s1, s2, n);
}

void *
memmove(void *dst, const void *src, size_t n)
{
	return _platform_memmove(dst, src, n);
}

void *
memcpy(void *dst, const void *src, size_t n)
{
	return _platform_memmove(dst, src, n);
}
#endif
