#include <sbi/ebi/modmngr.h>
#include <sbi/sbi_console.h>
#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/memutil.h>
#include <sbi/sbi_ecall_interface.h>
#include <sbi/riscv_locks.h>
#include <sbi/ebi/sm.h>
#include <driver/driver.h>


static inline void update_enclave_module_table(uint32_t cnt, extra_module_t *table,
	uintptr_t start_addr, uintptr_t size)
{
	// dummy module version
	extra_module_t *emod = &table[cnt];
	emod->id = 1;
	emod->start_addr = start_addr;
	emod->size = size;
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
	uintptr_t host_vaddr = regs->a1;
	uintptr_t size = regs->a2;
	uint64_t mod_id = regs->a3;
	enclave_ctx_t *ectx;
	uintptr_t mod_table_addr;
	uintptr_t alloc_part_addr;

	if (eid > NUM_ENCLAVE) {
		sbi_error("Invalid enclave id 0x%lx\n", eid);
		return SBI_ERR_INVALID_PARAM;
	}

	if (get_enclave_status(eid) != ENC_IDLE) {
		sbi_error("The enclave is not idle\n");
		return SBI_ERR_FAILED;
	}

	// check whether already occupied

	ectx = &enclaves[eid];
	mod_table_addr = ectx->module_table_addr;

	sbi_debug("enclave id = 0x%lx, driver virtual addr = 0x%lx, "
			  "len = 0x%lx, module id = 0x%lx, "
			  "module table addr = 0x%lx\n",
				eid, host_vaddr, size, mod_id, mod_table_addr);

	alloc_part_addr = alloc_partitions_for_enclave(ectx, 0, 1);
	if (alloc_part_addr == 0) {
		sbi_error("Partition allocation failed\n");
		return SBI_ERR_FAILED;
	}
	sbi_debug("allocated partition at 0x%lx\n", alloc_part_addr);

	if (copy_from_user(alloc_part_addr, host_vaddr, size)) {
		sbi_debug("Error copying\n");
		return SBI_ERR_FAILED;
	}

	update_enclave_module_table(ectx->module_cnt, (extra_module_t *)mod_table_addr,
		alloc_part_addr, size);

	spin_lock(&enclave_lock);
	ectx->module_cnt++;
	spin_unlock(&enclave_lock);

	// update M mode module owner table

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

