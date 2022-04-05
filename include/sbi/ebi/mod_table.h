// deprecated


// #ifndef EBI_MOD_TABLE_H
// #define EBI_MOD_TABLE_H

// #include <driver/driver.h>
// #include <sbi/ebi/md2.h>

// #define share_mod_id_index(mod_id) (mod_id - MOD_SHARE_START)
// #define nonshare_mod_id_index(mod_id) (mod_id)

// extern spinlock_t share_module_lock, nonshare_module_lock;
// extern uint8_t nonshare_module_hash[NUM_NONSHARE_EXTRA_MODULES][MD2_BLOCK_SIZE];
// extern uintptr_t nonshare_module_peri_region[NUM_NONSHARE_EXTRA_MODULES][PERI_REGION_MAX * 2];

// typedef struct {
// 	int owner; // eid of the owner. -1 if not occupied.

// 	uint8_t *hash; // to be changed: a pointer pointing to static variable
// 	peripheral_t peripheral;
// } nonshare_module_info_t;

// typedef struct {
// 	// owned_by is a boolean-valued array, with each element representing
// 	// whether a module is owned by an enclave
// 	uint8_t owned_by[NUM_ENCLAVE + 1]; // to be optimized: one bit per enclave

// 	uint8_t *hash;
// 	peripheral_t peripheral;
// } share_module_info_t;

// inline int is_share_module(uint32_t mod_id)
// {
// 	return (mod_id >= MOD_SHARE_START);
// }

// int nonshare_module_already_occupied(uint32_t mod_id);
// void set_module_md2_hash(uint32_t mod_id, uint8_t *hash);
// uint8_t *get_module_md2_hash(uint32_t mod_id);
// int set_nonshare_module_owner(uint32_t mod_id, int owner);
// int set_share_module_owner(uint32_t mod_id, int owner, int operation);
// void set_module_peripheral(uint32_t mod_id, peripheral_t *peri);
// peripheral_t get_module_peripheral(uint32_t mod_id);

// #endif // EBI_MOD_TABLE_H