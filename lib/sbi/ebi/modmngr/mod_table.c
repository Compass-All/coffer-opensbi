#include <sbi/ebi/modmngr.h>
#include <sbi/sbi_console.h>
#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/memutil.h>
#include <sbi/sbi_ecall_interface.h>
#include <sbi/riscv_locks.h>
#include <sbi/ebi/sm.h>
#include <driver/driver.h>
#include <sbi/ebi/mod_table.h>
#include <sbi/ebi/md2.h>

/**
 * @brief Hardcoded Hash Value Table
 */
__attribute__((section("rodata"))) uint8_t
nonshare_module_hash[NUM_NONSHARE_EXTRA_MODULES][MD2_BLOCK_SIZE] = {
	// {0xad, 0xb0, 0x72, 0xee, 0xb4, 0x9b, 0x89, 0xc2, 0xfd, 0x3e, 0x65, 0x83, 0x6d, 0xa0, 0x92, 0x97}
	{MOD_NONSHARE_DUMMY_HASH},
	{MOD_NONSHARE_UART_HASH},
	{MOD_NONSHARE_MMC_HASH}
};
// __attribute__((section("rodata"))) uint8_t
// share_module_hash[NUM_SHARE_EXTRA_MODULES][MD2_BLOCK_SIZE] = "aabbccdd";

__attribute__((section("rodata"))) uintptr_t
nonshare_module_peri_region[NUM_NONSHARE_EXTRA_MODULES][PERI_REGION_MAX * 2] = {
	{0, 0},
	{MOD_NONSHARE_UART_REG_ADDR, MOD_NONSHARE_UART_REG_SIZE},
	{MOD_NONSHARE_MMC_REG_ADDR, MOD_NONSHARE_MMC_REG_SIZE},
};


// -----------------------------------------------------------------------------


static nonshare_module_info_t nonshare_module_table[NUM_NONSHARE_EXTRA_MODULES];
static share_module_info_t share_module_table[NUM_SHARE_EXTRA_MODULES];

spinlock_t nonshare_module_lock;
spinlock_t share_module_lock;

int nonshare_module_already_occupied(uint32_t mod_id)
{
	return (nonshare_module_table[nonshare_mod_id_index(mod_id)].owner >= 0);
}

void set_module_peripheral(uint32_t mod_id, peripheral_t *peri)
{
	if (is_share_module(mod_id)) {
		spin_lock(&share_module_lock);
		share_module_table[share_mod_id_index(mod_id)].peripheral = *peri;
		spin_unlock(&share_module_lock);
	} else {
		spin_lock(&nonshare_module_lock);
		nonshare_module_table[nonshare_mod_id_index(mod_id)].peripheral = *peri;
		spin_unlock(&nonshare_module_lock);
	}
}

peripheral_t get_module_peripheral(uint32_t mod_id)
{
	if (is_share_module(mod_id)) {
		return share_module_table[share_mod_id_index(mod_id)].peripheral;
	} else {
		return nonshare_module_table[nonshare_mod_id_index(mod_id)].peripheral;
	}
}

void set_module_md2_hash(uint32_t mod_id, uint8_t *hash)
{
	if (is_share_module(mod_id)) {
		spin_lock(&share_module_lock);
		share_module_table[share_mod_id_index(mod_id)].hash = hash;
		spin_unlock(&share_module_lock);
	} else {
		spin_lock(&nonshare_module_lock);
		nonshare_module_table[nonshare_mod_id_index(mod_id)].hash = hash;
		spin_unlock(&nonshare_module_lock);
	}
}

uint8_t *get_module_md2_hash(uint32_t mod_id)
{
	if (is_share_module(mod_id)) {
		return share_module_table[share_mod_id_index(mod_id)].hash;
	} else {
		return nonshare_module_table[nonshare_mod_id_index(mod_id)].hash;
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
	nonshare_module_table[nonshare_mod_id_index(mod_id)].owner = owner;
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
	share_module_table[share_mod_id_index(mod_id)].owned_by[owner]
		= operation ? 1 : 0;
	spin_unlock(&share_module_lock);

	return 0;
}
