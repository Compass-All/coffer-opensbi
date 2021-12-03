#include <sbi/ebi/modmngr.h>
#include <sbi/sbi_console.h>
#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/memutil.h>
#include <sbi/sbi_ecall_interface.h>
#include <sbi/riscv_locks.h>
#include <sbi/ebi/sm.h>

uint64_t nonshare_module_owner[NUM_NONSHARE_MODULE];
spinlock_t nonshare_module_owner_lock;

static inline uint64_t lookup_module_owner(uint64_t module_id)
{
	return nonshare_module_owner[module_id];
}

static int set_module_owner(uint64_t eid, uint64_t module_id)
{
	spin_lock(&nonshare_module_owner_lock);
	if (lookup_module_owner(module_id)) {
		sbi_error("Module is not sharable, already being occupied\n");
		return SBI_ERR_MODULE_OCCUPIED;
	}
	nonshare_module_owner[module_id] = eid;
	spin_unlock(&nonshare_module_owner_lock);

	sbi_debug("module 0x%lx owner set to 0x%lx\n",
			module_id, eid);

	return 0;
}

/**
 * 
 * @brief Register a driver for an enclave, invoked by host OS
 * 
 * @param regs
 * @param a0: enclave id
 * @param a1: driver addr (virtual)
 * @param a2: driver len
 * 
 * @return int, zero if successful
 */
int extra_module_register(struct sbi_trap_regs* regs)
{
	uint64_t eid = regs->a0;
	uintptr_t vaddr = regs->a1;
	uintptr_t len = regs->a2;
	uint64_t module_id = regs->a3;
	enclave_ctx_t *ectx = &enclaves[eid];
	uintptr_t alloc_part;


	sbi_debug("enclave id = 0x%lx, driver virtual addr = 0x%lx, len = 0x%lx, module id = 0x%lx\n",
			eid, vaddr, len, module_id);

	if (set_module_owner(eid, module_id) < 0) {
		return SBI_ERR_FAILED;
	}
	
	spin_lock(&enclave_lock);
	ectx->module_list |= (1UL << module_id);
	spin_unlock(&enclave_lock);
	
	alloc_part = alloc_partitions_for_enclave(ectx, 0, 1);
	if (alloc_part == 0) {
		sbi_error("Error allocating\n");
		return SBI_ERR_FAILED;
	}
	sbi_debug("allocated partition at 0x%lx\n", alloc_part);

	if (copy_from_user(alloc_part, vaddr, len)) {
		sbi_debug("Error copying\n");
		return SBI_ERR_FAILED;
	}

	return 0;
}

/**
 * @brief (This is only temporary implementation)
 * 
 * @param eid
 * @param regs 
 * @return int a bit mask indicating all modules owned by the enclave
 * If more modules are to be supported, the enclave may pass a pointer to the SM and use memory
 * to communicate instead of regitsers.
 */
int lookup_module_table(uint64_t eid, struct sbi_trap_regs* regs)
{
	enclave_ctx_t *ectx = &enclaves[eid];
	regs->a0 = ectx->module_list;

	sbi_debug("module list for enclave 0x%lx: 0x%lx\n", eid, regs->a0);

	return 0;
}