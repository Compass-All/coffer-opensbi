#include <sbi/ebi/modmngr.h>
#include <sbi/sbi_console.h>
#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/memutil.h>
#include <sbi/sbi_ecall_interface.h>
#include <sbi/riscv_locks.h>
#include <sbi/ebi/sm.h>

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
	uintptr_t host_vaddr = regs->a1;
	uintptr_t size = regs->a2;
	uint64_t mod_id = regs->a3;

	enclave_ctx_t *ectx;
	// uintptr_t alloc_part_addr;
	uintptr_t mod_table_addr;

	if (eid > NUM_ENCLAVE) {
		sbi_error("Invalid enclave id\n");
		return SBI_ERR_INVALID_PARAM;
	}

	if (get_enclave_status(eid) != ENC_IDLE) {
		sbi_error("The enclave is not idle\n");
		return SBI_ERR_FAILED;
	}

	ectx = &enclaves[eid];
	mod_table_addr = ectx->module_table_addr;

	sbi_debug("enclave id = 0x%lx, driver virtual addr = 0x%lx, "
			  "len = 0x%lx, module id = 0x%lx"
			  "module table addr = 0x%lx\n",
				eid, host_vaddr, size, mod_id, mod_table_addr);
			
	return 0;
}

// uint64_t nonshare_module_owner[NUM_NONSHARE_MODULE];
// spinlock_t nonshare_module_owner_lock;

// static inline uint64_t lookup_module_owner(uint64_t module_id)
// {
// 	return nonshare_module_owner[module_id];
// }

// __attribute__((unused)) static int set_module_owner(uint64_t eid, uint64_t module_id)
// {
// 	spin_lock(&nonshare_module_owner_lock);
// 	if (lookup_module_owner(module_id)) {
// 		sbi_error("Module is not sharable, already being occupied\n");
// 		return SBI_ERR_MODULE_OCCUPIED;
// 	}
// 	nonshare_module_owner[module_id] = eid;
// 	spin_unlock(&nonshare_module_owner_lock);

// 	sbi_debug("module 0x%lx owner set to 0x%lx\n",
// 			module_id, eid);

// 	return 0;
// }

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
// int extra_module_register(struct sbi_trap_regs* regs)
// {
// 	uint64_t eid = regs->a0;
// 	uintptr_t vaddr = regs->a1;
// 	uintptr_t len = regs->a2;
// 	uint64_t module_id = regs->a3;
// 	enclave_ctx_t *ectx = &enclaves[eid];
// 	uintptr_t alloc_part;

// 	sbi_debug("enclave id = 0x%lx, driver virtual addr = 0x%lx, "
// 			  "len = 0x%lx, module id = 0x%lx\n",
// 				eid, vaddr, len, module_id);

// 	if (get_enclave_status(eid) != ENC_IDLE) {
// 		sbi_error("The enclave is not idle\n");
// 		return SBI_ERR_FAILED;
// 	}

// 	if (set_module_owner(eid, module_id) < 0) {
// 		return SBI_ERR_FAILED;
// 	}
	
// 	spin_lock(&enclave_lock);
// 	ectx->module_list |= (1UL << module_id);
// 	spin_unlock(&enclave_lock);
	
// 	alloc_part = alloc_partitions_for_enclave(ectx, 0, 1);
// 	if (alloc_part == 0) {
// 		sbi_error("Error allocating\n");
// 		return SBI_ERR_FAILED;
// 	}
// 	sbi_debug("allocated partition at 0x%lx\n", alloc_part);

// 	if (copy_from_user(alloc_part, vaddr, len)) {
// 		sbi_debug("Error copying\n");
// 		return SBI_ERR_FAILED;
// 	}

// 	return 0;
// }