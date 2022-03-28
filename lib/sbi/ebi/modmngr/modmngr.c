#include <sbi/ebi/modmngr.h>
#include <sbi/sbi_console.h>
#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/memutil.h>
#include <sbi/sbi_ecall_interface.h>
#include <sbi/riscv_locks.h>
#include <sbi/ebi/sm.h>
#include <driver/driver.h>
#include <sbi/sbi_string.h>
#include <sbi/ebi/mod_table.h>
#include <sbi/ebi/md2.h>

static void dump_hash(uint8_t *hash)
{
	for (int i = 0; i < MD2_BLOCK_SIZE; i++)
		sbi_printf("0x%x ", hash[i]);
	sbi_printf("\n");
}

static int attest_module(uint32_t mod_id, void* mod_start, size_t mod_size)
{
    uint8_t md2hash[MD2_BLOCK_SIZE];
	uint8_t *hash;
	int ret = 0;

    md2(mod_start, mod_size, md2hash);
	hash = get_module_md2_hash(mod_id);

	ret = sbi_strncmp((char *)md2hash, (char *)hash, MD2_BLOCK_SIZE - 1);

	if (ret) {
		sbi_debug("expected:\n");
		dump_hash(hash);
		sbi_debug("actually:\n");
		dump_hash(md2hash);
	}

	return ret;
}

void extra_module_init()
{
	for (int i = 0; i < NUM_NONSHARE_EXTRA_MODULES; i++) {
		set_nonshare_module_owner(i, -1);
		set_module_md2_hash(i, (uint8_t *)&nonshare_module_hash[i]);
		set_module_peripheral(i, (peripheral_t *)&nonshare_module_peri_region[i]);
	}

	// for (int i = MOD_SHARE_START;
	// 	i < MOD_SHARE_START + NUM_SHARE_EXTRA_MODULES; i++) {
	// 	// global boolean value default to faluse
	// 	// so no need to set owned_by value
	// 	set_module_md2_hash(i, &share_module_hash[nonshare_mod_id_index(i)];)
	// }
}

static void update_enclave_module_table(uint32_t cnt, extra_module_t *table,
	uint32_t mod_id, uint8_t is_sharable, uintptr_t start_addr, uintptr_t size)
{
	// dummy module version
	extra_module_t *device = &table[cnt];
	device->id = mod_id;
	device->is_sharable = is_sharable;
	device->start_addr = start_addr;
	device->size = size;

	device->peripheral = get_module_peripheral(mod_id);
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
	enclave_t *enc;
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
	if (!(is_share_module(mod_id))
		&& nonshare_module_already_occupied(mod_id)) {
		sbi_error("Error: Module %lu already occupied\n", mod_id);
		return SBI_ERR_MODULE_OCCUPIED;
	}

	enc = get_enclave_by_eid(eid);
	mod_table_addr = enc->module_table_addr;

	sbi_debug("enclave id = 0x%lx, driver virtual addr = 0x%lx, "
			  "len = 0x%lx, module id = 0x%lx, "
			  "module table addr = 0x%lx\n",
				eid, host_vaddr, size, mod_id, mod_table_addr);

	// allocate memory
	alloc_part_addr = alloc_partitions_for_enclave(enc, 0, 1);
	if (alloc_part_addr == 0) {
		sbi_error("Partition allocation failed\n");
		return SBI_ERR_FAILED;
	}
	sbi_debug("allocated partition at 0x%lx\n", alloc_part_addr);

	// copy module
	if (copy_from_user(alloc_part_addr, host_vaddr, size)) {
		sbi_debug("Error copying\n");
		return SBI_ERR_FAILED;
	}

	// attest : to be optimized: attest before copying
	if (attest_module(mod_id, (void *)alloc_part_addr, size)) {
		sbi_error("Attestation failed\n");
		// TODO: free allocated module memory here
		// kill the enclave
		return SBI_ERR_MODULE_ATTEST_FAILED;
	}

	// update S mode module table
	update_enclave_module_table(enc->module_cnt,
		(extra_module_t *)mod_table_addr, mod_id,
		is_share_module(mod_id), alloc_part_addr, size);

	spin_lock(&enclave_lock);
	enc->module_cnt++;
	spin_unlock(&enclave_lock);

	// update M mode module owner table
	if (is_share_module(mod_id)) {
		set_share_module_owner(mod_id, eid, 1);
	} else {
		set_nonshare_module_owner(mod_id, eid);
	}

	return 0;
}