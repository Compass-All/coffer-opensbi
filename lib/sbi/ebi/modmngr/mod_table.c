#include <sbi/ebi/modmngr.h>
#include <sbi/sbi_console.h>
#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/memutil.h>
#include <sbi/sbi_ecall_interface.h>
#include <sbi/riscv_locks.h>
#include <sbi/ebi/sm.h>
#include <driver/driver.h>
#include <sbi/ebi/mod_table.h>

static nonshare_module_info_t nonshare_module_table[NUM_NONSHARE_EXTRA_MODULES];
static share_module_info_t share_module_table[NUM_SHARE_EXTRA_MODULES];

spinlock_t share_module_lock, nonshare_module_lock;

inline int is_share_module(uint32_t mod_id)
{
	return (mod_id >= MOD_SHARE_START);
}

int nonshare_module_already_occupied(uint32_t mod_id)
{
	return (nonshare_module_table[mod_id].owner >= 0);
}

uint8_t *get_module_md2_hash(uint32_t mod_id)
{
	if (is_share_module(mod_id)) {
		return share_module_table[MOD_SHARE_START + mod_id].hash;
	} else {
		return nonshare_module_table[mod_id].hash;
	}
}

int set_nonshare_module_owner(uint32_t mod_id, int owner)
{
	if (is_share_module(mod_id)) {
		sbi_error("Error setting nonsharable module owner\n");
		return SBI_ERR_FAILED;
	}

	if (owner >= 0 && nonshare_module_already_occupied(mod_id)) {
		sbi_error("Error: Module %d already occupied\n", mod_id);
		return SBI_ERR_MODULE_OCCUPIED;
	}

	spin_lock(&nonshare_module_lock);
	nonshare_module_table[mod_id].owner = owner;
	spin_unlock(&nonshare_module_lock);

	return 0;
}

// operation == 0: delete owner
// otherwise: add owner
int set_share_module_owner(uint32_t mod_id, int owner, int operation)
{
	if (!is_share_module(mod_id)) {
		sbi_error("Error setting sharable module owner\n");
		return SBI_ERR_FAILED;
	}

	spin_lock(&share_module_lock);
	share_module_table[MOD_SHARE_START + mod_id].owned_by[owner] = operation ? 1 : 0;
	spin_unlock(&share_module_lock);

	return 0;
}

inline void update_enclave_module_table(uint32_t cnt, extra_module_t *table,
	uintptr_t start_addr, uintptr_t size)
{
	// dummy module version
	extra_module_t *emod = &table[cnt];
	emod->id = 1;
	emod->start_addr = start_addr;
	emod->size = size;
}
