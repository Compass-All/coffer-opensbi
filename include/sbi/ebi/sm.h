#ifndef EBI_SM_H
#define EBI_SM_H

#include "ebi_common.h"
#include "region.h"
#include <sbi/ebi/device.h>
#include <sbi/ebi/message_channel.h>
#include <sbi/riscv_atomic.h>
#include <sbi/riscv_locks.h>
#include <sbi/sbi_hartmask.h>
#include <sbi/sbi_list.h>
#include <sbi/sbi_trap.h>
#include <sbi/sbi_types.h>
#include <util/drv.h>

#define PERI_NUM_MAX 128

#define NUM_ENCLAVE 180
#define NUM_CORES SBI_HARTMASK_MAX_BITS

#define PMP_REGION_MAX 3

#define HOST_EID 0UL

#ifndef __ASSEMBLER__

typedef enum {
    ENC_FREE, // Unused/unloaded
    ENC_LOAD, // Loaded, but not started
    ENC_IDLE, // Waiting
    ENC_RUN, // Running
    ENC_HALT_BY_SM
} enclave_status_t;

typedef struct {
    // M-mode context
    ulong mepc;
    ulong mstatus;
    // uintptr_t medeleg;
    // uintptr_t mideleg;

    // S-mode context
    ulong satp;
    ulong sstatus;
    ulong stvec;
    ulong sscratch;
    ulong sie;
    ulong sepc;

    // U-mode context
    ulong usr_reg[CTX_INDEX_MAX];
} context_t;

typedef struct {
    uint64_t id;
    uint64_t hartid;
    enclave_status_t status;
    context_t ctx;

    struct sbi_dlist entry;

    region_t mem_regions[PMP_REGION_MAX];
    device_t* avail_device;

    message_channel_t tx_channel;
    message_channel_t rx_channel;

    /* ///// TODO refactor below ///// */

    // eapp related information
    // uintptr_t mem_size;
    uintptr_t eapp_start;
    size_t eapp_size;
    uintptr_t eapp_param;

    // physcial address and mapping
    uintptr_t start_pa;
    uintptr_t pt_root_addr;
    uintptr_t inverse_map_addr;
    uintptr_t lmap_offset_addr;

    // PMP and secure I/O
    // region_t mem_regions[PMP_REGION_MAX];
    uintptr_t module_table_addr;
    uintptr_t module_cnt;
    // peri_addr_t peri_list[PERI_NUM_MAX];
    uint8_t peri_cnt;
} enclave_t;

enclave_t* get_enclave_by_eid(uint64_t eid);
uint64_t get_eid_for_hart(uint64_t hartid);
void set_eid_for_hart(uint64_t hartid, uint64_t eid);
context_t* get_current_hart_host_ctx(void);
enclave_status_t get_enclave_status(uint64_t eid);
void wait_for_init_enclaves(enclave_t* enc);

int init_sm(void);

int create_enclave(struct sbi_trap_regs* args);
int enter_enclave(struct sbi_trap_regs* args);
int exit_enclave(struct sbi_trap_regs* regs);
int suspend_enclave(uintptr_t id, struct sbi_trap_regs* regs);
int resume_enclave(uintptr_t id, struct sbi_trap_regs* regs);

int ebi_listen_message(enclave_t* enc, u64 sender_eid, vaddr_t rx_addr, usize len);
int ebi_send_message(enclave_t* enc, u64 receiver_eid, vaddr_t tx_addr, usize len);
int ebi_stop_listen(enclave_t* enc, u64 sender_eid);

#endif // __ASSEMBLER__

#endif // EBI_SM_H
