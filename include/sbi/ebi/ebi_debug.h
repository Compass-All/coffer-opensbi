#pragma once

#include <sbi/sbi_console.h>
#include <sbi/sbi_hart.h>
#include <types.h>
#include <util/gnu_attribute.h>

// #define EBI_DEBUG
#define EBI_EVAL

#ifdef EBI_DEBUG
#define sbi_debug(fmt, ...) sbi_printf("[%s] " fmt, __func__, ##__VA_ARGS__)
#else
#define sbi_debug(fmt, ...)
#endif
#define sbi_error(fmt, ...)                                     \
    sbi_printf("\033[1;41m[%s ERROR] " fmt "\033[0m", __func__, \
        ##__VA_ARGS__)
#define sbi_fatal(fmt, ...)                                         \
    do {                                                            \
        sbi_printf("\033[0;41m[%s FATAL] " fmt "\033[0m", __func__, \
            ##__VA_ARGS__);                                         \
        sbi_hart_hang();                                            \
    } while (0)

#define show(v) sbi_debug(#v "\t=\t0x%lx\n", (u64)(v));

__unused void hexdump(paddr_t addr, usize len);