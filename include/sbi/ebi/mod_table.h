#ifndef EBI_MOD_TABLE_H
#define EBI_MOD_TABLE_H

#include <driver/driver.h>
extern spinlock_t share_module_lock, nonshare_module_lock;

typedef struct {
	int owner;

	uint8_t *hash; // to be changed: a pointer pointing to static variable
} nonshare_module_info_t;

typedef struct {
	int owned_by[NUM_ENCLAVE + 1]; // to be optimized: one bit per enclave

	uint8_t *hash;
} share_module_info_t;

inline int is_share_module(uint32_t mod_id)
{
	return (mod_id >= MOD_SHARE_START);
}

int nonshare_module_already_occupied(uint32_t mod_id);
uint8_t *get_module_md2_hash(uint32_t mod_id);
int set_nonshare_module_owner(uint32_t mod_id, int owner);
int set_share_module_owner(uint32_t mod_id, int owner, int operation);
void update_enclave_module_table(uint32_t cnt, extra_module_t *table,
	uintptr_t start_addr, uintptr_t size);

#endif // EBI_MOD_TABLE_H