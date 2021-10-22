#pragma once

#include <util/util.h>
#include <sbi/sbi_console.h>

#define EBI_DEBUG
#define EBI_EVAL

#ifdef EBI_DEBUG
#define sbi_debug(fmt, ...) sbi_printf("[%s] " fmt, __func__, ##__VA_ARGS__)
#else
#define sbi_debug(fmt, ...)
#endif
#define sbi_error(fmt, ...)                                         \
	sbi_printf("\033[1;41m[%s ERROR] " fmt "\033[0m", __func__, \
		   ##__VA_ARGS__)

#define CONTEXT_ADDR(reg, base) (##reg##_INDEX * REGBYTES)(base)
#define CONTEXT_ADDR_SP(reg) CONTEXT_ADDR(reg, sp)

// TODO(wtf? to be optimized)
#define A0_INDEX 10
#define A1_INDEX 11
#define A7_INDEX 17
#define MAX_INDEX 32

#define REGBYTES (1 << LOG_REGBYTES)
#define INTEGER_CONTEXT_SIZE (32 * REGBYTES)
#define GPR_CONTEXT_SIZE (MAX_INDEX * (REGBYTES))

#define EBI_OK 0
#define EBI_ERROR -1
