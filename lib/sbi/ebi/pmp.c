// #include "memory/mempool.h"
// #include <sbi/ebi/memutil.h>
// #include <sbi/ebi/pmp.h>
// #include <sbi/riscv_asm.h>
// #include <sbi/riscv_encoding.h>

// #define IDX_TO_ADDR_CSR(n) (CSR_PMPADDR0 + (n))

// #if __riscv_xlen == 64
// #define IDX_TO_CFG_CSR(n) ((CSR_PMPCFG0 + ((n) >> 2)) & ~1)
// #define IDX_TO_CFG_SHIFT(n) (((n)&7) << 3)
// #elif __riscv_xlen == 32
// #define IDX_TO_CFG_CSR(n) (CSR_PMPCFG0 + ((n) >> 2))
// #define IDX_TO_CFG_SHIFT(n) (((n)&3) << 3)
// #else
// #error "Unexpected __riscv_xlen"
// #endif

// #define PMP_A_OFF 0
// #define PMP_ENABLE (PMP_R | PMP_W | PMP_X)
// #define PMP_DISABLE 0

// #define PMP_SET_IDX(idx, addr, perm, TYPE)                                 \
//     do {                                                                   \
//         int pmpaddr_csr = IDX_TO_ADDR_CSR(idx);                            \
//         int pmpcfg_csr = IDX_TO_CFG_CSR(idx);                              \
//         int pmpcfg_shift = IDX_TO_CFG_SHIFT(idx);                          \
//         uintptr_t cfg_mask = ~(0xFFUL << pmpcfg_shift);                    \
//         uintptr_t pmpcfg = csr_read_num(pmpcfg_csr) & cfg_mask;            \
//         pmpcfg |= ((perm | PMP_A_##TYPE) << pmpcfg_shift) & ~cfg_mask;     \
//         csr_write_num(pmpaddr_csr, ((addr) >> PMP_SHIFT) & PMP_ADDR_MASK); \
//         csr_write_num(pmpcfg_csr, pmpcfg);                                 \
//     } while (0)

// // TODO(PMP should configure for all harts)

// // static void pmp_clear(void)
// // {
// //     int i;
// //     for (i = 0; i < 2 * PMP_REGION_MAX; ++i) {
// //         PMP_SET_IDX(i, 0, PMP_DISABLE, OFF);
// //     }
// // }

// void pmp_switch(enclave_ctx_t* ectx)
// {
//     // int i;
//     // pmp_clear();
//     // if (!ectx) {
//     //     PMP_SET_IDX(0, -1, PMP_ENABLE, TOR);
//     //     PMP_SET_IDX(1, MEMORY_POOL_START, PMP_DISABLE, NA4);
//     //     PMP_SET_IDX(2, MEMORY_POOL_END, PMP_DISABLE, TOR);
//     // } else {
//     //     for (i = 0; i < PMP_REGION_MAX; ++i) {
//     //         if (ectx->mem_regions[i].cnt) {
//     //             sbi_debug("Updating PMP entries for Enc#%lu: pn=%d, cnt=%d\n",
//     //                 ectx->id, ectx->mem_regions[i].pn, ectx->mem_regions[i].cnt);
//     //             sbi_debug("Addr range: 0x%lx - 0x%lx\n", PN_TO_PA(ectx->mem_regions[i].pn), PN_TO_PA(ectx->mem_regions[i].pn + ectx->mem_regions[i].cnt));
//     //             PMP_SET_IDX(2 * i, PN_TO_PA(ectx->mem_regions[i].pn), PMP_ENABLE, NA4);
//     //             PMP_SET_IDX(2 * i + 1, PN_TO_PA(ectx->mem_regions[i].pn + ectx->mem_regions[i].cnt), PMP_ENABLE, TOR);
//     //         }
//     //     }
//     // }
// }

// void pmp_update(enclave_ctx_t* ectx)
// {
//     if (ectx) {
//         pmp_switch(ectx);
//     }
// }

// void pmp_allow_access(peri_addr_t* peri)
// {
//     // TODO
// }

// void pmp_allow_region(uintptr_t pa, uintptr_t size)
// {
//     // TODO
// }