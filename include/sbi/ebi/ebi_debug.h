#pragma once

#include <sbi/sbi_console.h>
#include <sbi/sbi_hart.h>
#include <types.h>
#include <util/gnu_attribute.h>
#include <sbi/riscv_asm.h>

#ifdef __SBI_DEBUG__
#define EBI_DEBUG
#endif

#define EBI_EVAL

#ifdef EBI_DEBUG
#define sbi_debug(fmt, ...) sbi_printf("[Core %u][%s] " fmt, current_hartid(), __func__, ##__VA_ARGS__)
#else
#define sbi_debug(fmt, ...)
#endif

#define sbi_DEBUG(fmt, ...) sbi_printf("\033[1;33m[Core %u][%s] " fmt "\033[0m", current_hartid(), __func__, ##__VA_ARGS__)

#define sbi_error(fmt, ...)                                     \
    sbi_printf("\033[1;41m[%s ERROR] " fmt "\033[0m", __func__, \
        ##__VA_ARGS__)
#define sbi_fatal(fmt, ...)                                         \
    do {                                                            \
        sbi_printf("\033[0;41m[%s FATAL] " fmt "\033[0m", __func__, \
            ##__VA_ARGS__);                                         \
        sbi_hart_hang();                                            \
    } while (0)

#define EBI_OK 0
#define EBI_ERROR -1

// #define disable_intr() csr_read_clear(CSR_MSTATUS, MSTATUS_MIE)
#define disable_intr() csr_swap(CSR_MIE, 0)

// #define restore_intr(v) csr_write(CSR_MSTATUS, v)
#define restore_intr(v) csr_swap(CSR_MIE, v)
#define show(v) sbi_debug("[Core %u]" #v "\t=\t0x%lx\n", current_hartid(), (u64)(v));
#define LOG(v)  sbi_printf("[Core %u][%s] " #v "\t=\t0x%lx\n", current_hartid(), __func__, (u64)(v));

__unused void hexdump(paddr_t addr, usize len);
