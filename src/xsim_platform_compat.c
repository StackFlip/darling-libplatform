/* Platform ABI additions folded cleanly for M2 (MIT/APSL-2.0 Darling host libplatform). */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#if !VARIANT_STATIC
extern void abort(void) __attribute__((noreturn));
#endif
extern void _simple_vdprintf(int, const char *, va_list);
extern void _simple_dprintf(int, const char *, ...);

static void xsim_platform_abort(void) __attribute__((noreturn));
static void xsim_platform_abort(void)
{
#if VARIANT_STATIC
    __builtin_trap();
#else
    abort();
#endif
}

__attribute__((visibility("default")))
unsigned long _platform_memcmp_zero_aligned8(const void *buffer, size_t size)
{
    const uint64_t *words = (const uint64_t *)buffer;
    uint64_t bits = 0;
    for (size_t index = 0; index < size / 8; index++) {
        bits |= words[index];
    }
    return bits != 0;
}

static int key_matches(const char *value)
{
    const char *key = "security_config=";
    while (*key && *value == *key) {
        key++;
        value++;
    }
    return !*key;
}

void xsim_platform_config_init(const char *const *apple)
{
    if (!apple) {
        return;
    }
    for (; *apple; apple++) {
        if (!key_matches(*apple)) {
            continue;
        }
        const char *value = *apple + sizeof("security_config=") - 1;
        if (value[0] != '0' || value[1] != 'x' || !value[2]) {
            xsim_platform_abort();
        }
        uint64_t config = 0;
        for (value += 2; *value; value++) {
            unsigned int digit;
            if (*value >= '0' && *value <= '9') {
                digit = (unsigned int)(*value - '0');
            } else if (*value >= 'a' && *value <= 'f') {
                digit = (unsigned int)(*value - 'a' + 10);
            } else if (*value >= 'A' && *value <= 'F') {
                digit = (unsigned int)(*value - 'A' + 10);
            } else {
                xsim_platform_abort();
            }
            if (config > UINT64_MAX / 16) {
                xsim_platform_abort();
            }
            config = config * 16 + digit;
        }
        if (config) {
            _simple_dprintf(2, "xsim: requested Darwin security configuration is unsupported\n");
            xsim_platform_abort();
        }
    }
}

__attribute__((visibility("default")))
uint64_t os_security_config_get(void)
{
    return 0;
}

__attribute__((visibility("default")))
void _os_log_simple(const void *sender, const uint8_t *sender_uuid, const uint8_t *cache_uuid,
                    uintptr_t cache_address, uint8_t type, const char *subsystem,
                    const char *format, ...)
{
    (void)sender;
    (void)sender_uuid;
    (void)cache_uuid;
    (void)cache_address;
    _simple_dprintf(2, "xsim log type=%u subsystem=%s: ", type, subsystem ? subsystem : "");
    va_list arguments;
    va_start(arguments, format);
    _simple_vdprintf(2, format, arguments);
    va_end(arguments);
    _simple_dprintf(2, "\n");
}
