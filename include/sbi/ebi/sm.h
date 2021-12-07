#ifndef EBI_ENCLAVE_H
#define EBI_ENCLAVE_H

#include "ebi_common.h"
#include "region.h"
#include <sbi/sbi_trap.h>
#include <sbi/riscv_locks.h>
#include <util/drv.h>
#include <util/util.h>

#define PERI_NUM_MAX 128

#define NUM_ENCLAVE 180
#define NUM_CORES 8

#define PMP_REGION_MAX 3

#ifndef __ASSEMBLER__

typedef enum {
    ENC_FREE, // Unused/unloaded
    ENC_LOAD, // Loaded, but not started
    ENC_IDLE, // Waiting
    ENC_RUN, // Running
    ENC_HALT_BY_SM
} enclave_status_t;

typedef struct {
    uintptr_t satp;
    uintptr_t mepc;
    uintptr_t mstatus;
    // uintptr_t medeleg;
    // uintptr_t mideleg;

    uintptr_t sstatus;
    uintptr_t stvec;
    uintptr_t sscratch;
    uintptr_t sie;
    uintptr_t sepc;
} csr_ctx_t;

typedef struct {
	size_t id;
	csr_ctx_t ctx_csr;
	enclave_status_t status;

	// eapp related information
	// uintptr_t mem_size;
	uintptr_t eapp_start;
	size_t eapp_size;
	uintptr_t eapp_param;
	uintptr_t usr_ctx[CTX_INDEX_MAX];

	// physcial address and mapping
	uintptr_t start_pa;
	uintptr_t pt_root_addr;
	uintptr_t inverse_map_addr;
	uintptr_t lmap_offset_addr;

	// PMP and secure I/O
	region_t mem_regions[PMP_REGION_MAX];
	uintptr_t module_table_addr;
	uintptr_t module_cnt;
	// peri_addr_t peri_list[PERI_NUM_MAX];
	uint8_t peri_cnt;
} enclave_ctx_t;

typedef struct {
    csr_ctx_t ctx_csr;
    uintptr_t usr_ctx[CTX_INDEX_MAX];
} hostos_ctx_t;

extern enclave_ctx_t enclaves[NUM_ENCLAVE + 1];
extern int enclave_on_core[NUM_CORES];
extern spinlock_t enclave_lock;

extern int init_sm(void);
extern uintptr_t create_enclave(struct sbi_trap_regs *args);
extern uintptr_t enter_enclave(struct sbi_trap_regs *args);
extern uintptr_t exit_enclave(struct sbi_trap_regs *regs);
extern uintptr_t suspend_enclave(uintptr_t id, struct sbi_trap_regs *regs);
extern uintptr_t resume_enclave(uintptr_t id, struct sbi_trap_regs *regs);
enclave_status_t get_enclave_status(uint64_t eid);
// enclave_ctx_t *eid_to_context(uintptr_t eid);
// int enclave_num();
// int check_alive(uintptr_t eid);

// driver manager
// extern drv_addr_t *drv_addr_list;
// uintptr_t copy_drv_with_list(uintptr_t *dst_addr, uintptr_t drv_mask);
// void inform_peripheral(struct sbi_trap_regs *regs);

#endif // __ASSEMBLER__

#endif // EBI_ENCLAVE_H
