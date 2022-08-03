#include <enclave/eid.h>
#include <memory/memory.h>
#include <sbi/ebi/ebi_debug.h>
#include <sbi/ebi/enclave.h>
#include <sbi/ebi/partition_pool.h>
#include <sbi/ebi/pmp.h>
#include <sbi/riscv_asm.h>
#include <sbi/riscv_encoding.h>
#include <sbi/sbi_system.h>

// #define PMP_DISABLED_FÍOR_TEST

#define IDX_TO_ADDR_CSR(n) (CSR_PMPADDR0 + (n))

#if __riscv_xlen == 64
#define IDX_TO_CFG_CSR(n) ((CSR_PMPCFG0 + ((n) >> 2)) & ~1)
#define IDX_TO_CFG_SHIFT(n) (((n)&7) << 3)
#elif __riscv_xlen == 32
#define IDX_TO_CFG_CSR(n) (CSR_PMPCFG0 + ((n) >> 2))
#define IDX_TO_CFG_SHIFT(n) (((n)&3) << 3)
#else
#error "Unexpected __riscv_xlen"
#endif

#define PMP_A_OFF 0
#define PMP_ENABLE (PMP_R | PMP_W | PMP_X)
#define PMP_DISABLE 0

#define PMP_SET_IDX(idx, addr, perm, TYPE)                                 \
    do {                                                                   \
        int pmpaddr_csr = IDX_TO_ADDR_CSR(idx);                            \
        int pmpcfg_csr = IDX_TO_CFG_CSR(idx);                              \
        int pmpcfg_shift = IDX_TO_CFG_SHIFT(idx);                          \
        u64 cfg_mask = ~(0xFFUL << pmpcfg_shift);                          \
        u64 pmpcfg = csr_read_num(pmpcfg_csr) & cfg_mask;                  \
        pmpcfg |= ((perm | PMP_A_##TYPE) << pmpcfg_shift) & ~cfg_mask;     \
        csr_write_num(pmpaddr_csr, ((addr) >> PMP_SHIFT) & PMP_ADDR_MASK); \
        csr_write_num(pmpcfg_csr, pmpcfg);                                 \
    } while (0)

// TODO(PMP should configure for all harts)

#ifndef PMP_DISABLED_FOR_TEST
static void pmp_clear(void)
{
    // int i;
    // sbi_debug("Clear\n");
    // for (i = 0; i < 2 * NUM_REGIONS + 2; ++i) {
    //     PMP_SET_IDX(i, 0, PMP_DISABLE, OFF);
    // }
}
#endif

void pmp_enable(int idx, paddr_t addr, usize size)
{
#ifndef PMP_DISABLED_FOR_TEST
    // sbi_debug("Enable: [%d] addr=0x%lx, size=0x%lx\n", idx, addr, size);
    // PMP_SET_IDX(2 * idx, addr, PMP_ENABLE, OFF);
    // PMP_SET_IDX(2 * idx + 1, addr + size, PMP_ENABLE, TOR);
    usize shift = PARTITION_SHIFT + 1;
    paddr_t napot_addr;
    napot_addr = (addr >> shift) << shift;
    napot_addr |= (1UL << (shift - 1)) - 1;
    show(napot_addr);

    PMP_SET_IDX(idx, napot_addr, PMP_ENABLE, NAPOT);
#endif
}

void pmp_disable(int idx)
{
    PMP_SET_IDX(2 * idx, 0, PMP_DISABLE, OFF);
    PMP_SET_IDX(2 * idx + 1, 0, PMP_DISABLE, OFF);
}

void pmp_switch(u64 eid)
{
#ifndef PMP_DISABLED_FOR_TEST
    if (eid != get_current_eid()) {
        show(eid);
        panic("Cannot update bucause enclave is not on hart!\n");
    }
    sbi_debug("Switching PMP to #%lu\n", eid);
    pmp_clear();
    if (eid == HOST_EID) {
        // sbi_debug("Grant host\n");
        // PMP_SET_IDX(0, -1, PMP_ENABLE, TOR);
        // // PMP_SET_IDX(2, MEMORY_POOL_START, PMP_DISABLE, NA4);
        // // PMP_SET_IDX(3, MEMORY_POOL_END, PMP_DISABLE, TOR);
        // PMP_SET_IDX(0, 0, PMP_ENABLE, NA4);
        PMP_SET_IDX(0, 0x140000000, PMP_ENABLE, TOR);
        PMP_SET_IDX(2, 0x150000000, PMP_ENABLE, NA4);
        PMP_SET_IDX(3, -1, PMP_ENABLE, TOR);
    } else {
        // sbi_debug("Grant #%lu\n", eid);
        region_update_permission(eid);
    }
    // pmp_dump();
#endif
}

__unused
void pmp_dump(void)
{
#ifndef PMP_DISABLED_FOR_TEST
    // unsigned int i;
    // int rc;
    // ulong prot, addr, log2len;
    // show(current_hartid());
    // for (i = 0; i < 2 * NUM_REGIONS + 2; i++) {
    //     rc = pmp_get(i, &prot, &addr, &log2len);
    //     if (rc) {
    //         panic("PMP info read error!\n");
    //     }
    //     sbi_debug("PMP#%u: prot=0x%lx, addr=0x%lx, log2len=%lu\n", i, prot, addr, log2len);
    // }
#endif
}
