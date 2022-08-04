#include <sbi/ebi/region.h>
#include <types.h>
#include <sbi/ebi/partition_pool.h>
#include <sbi/ebi/enclave.h>
#include <sbi/riscv_locks.h>
#include <sbi/ebi/ebi_debug.h>
#include <enclave/eid.h>
#include <sbi/sbi_system.h>
#include <sbi/sbi_list.h>

#define NUM_MAX_REGION	NUM_PARTITIONS
#define PHYS_MEM_START	0x80000000UL
#define PHYS_MEM_END	0x480000000UL

static region_t regions[NUM_MAX_REGION];
static enclave_region_t enclave_regions[NUM_ENCLAVE + 1];

static spinlock_t region_lock;

static region_t *alloc_new_region()
{
	for (int i = 0; i < NUM_MAX_REGION; i++) {
		region_t *reg = &regions[i];
		if (!reg->size)
			return reg;
	}

	panic("Out of region source\n");
	return NULL;
}

enclave_region_t *get_enclave_regions(u64 eid)
{
	return &enclave_regions[eid];
}

void lock_region()
{
	spin_lock(&region_lock);
}

void unlock_region()
{
	spin_unlock(&region_lock);
}

static inline void set_region(region_t *reg, paddr_t pa, usize size)
{
	reg->pa 	= pa;
	reg->size 	= size;
}

// TODO: implement this
static void __enclave_add_new_region(u64 eid, paddr_t pa, usize size)
{
	region_t *reg = alloc_new_region();
	enclave_region_t *enc_reg = get_enclave_regions(eid);
	show(enc_reg->count);

	reg->pa = pa;
	reg->size = size;
	sbi_list_add(&reg->entry, &enc_reg->reg_list);
	enc_reg->count++;

	sbi_debug("New region\n");
	show(reg->pa);
	show(reg->size);
}

static int __enclave_expand_region(u64 eid, paddr_t pa, usize size)
{
	enclave_region_t *enc_reg = get_enclave_regions(eid);
	region_t *cur;

	sbi_list_for_each_entry(cur, &enc_reg->reg_list, entry) {
		paddr_t start = -1UL;
		if (pa + size == cur->pa) { // left adjacent
			start = pa;
		} else if (cur->pa + cur->size == pa) { // right adjacent
			start = cur->pa;
		}

		if (start != -1UL) {
			sbi_debug("Add to original region\n");
			show(start);
			show(size + cur->size);
			set_region(cur, start, size + cur->size);
			return 0;
		}
	}

	return -1;
}

static int __enclave_hit_region(u64 eid, paddr_t pa)
{
	enclave_region_t *enc_reg = get_enclave_regions(eid);
	region_t *cur;

	sbi_list_for_each_entry(cur, &enc_reg->reg_list, entry) {
		if (cur->pa <= pa && pa < cur->pa + cur->size) {
			sbi_list_del_init(&cur->entry);
			sbi_list_add(&cur->entry, &enc_reg->reg_list);
			return 0;
		}
	}

	return -1;
}

static void __enclave_free_regions(u64 eid)
{
	enclave_region_t *enc_reg = get_enclave_regions(eid);

	sbi_list_del_init(&enc_reg->reg_list);
	enc_reg->count = 0;
}

void enclave_free_regions(u64 eid)
{
	lock_region();
	__enclave_free_regions(eid);
	unlock_region();
}

void __enclave_add_region(u64 eid, paddr_t pa, usize size)
{
	int ret = __enclave_expand_region(eid, pa, size);
	if (ret)
		__enclave_add_new_region(eid, pa, size);
}

void enclave_add_region(u64 eid, paddr_t pa, usize size)
{
	lock_region();
	__enclave_add_region(eid, pa, size);
	unlock_region();
}

void enclave_hit_region(u64 eid, paddr_t pa)
{
	lock_region();

	int ret = __enclave_hit_region(eid, pa);
	if (ret)
		panic("Enclave did not hit region");

	unlock_region();
}

void region_init()
{
	SPIN_LOCK_INIT(&region_lock);
	for (int i = 0; i < NUM_ENCLAVE + 1; i++) {
		enclave_region_t *enc_reg = get_enclave_regions(i);
		SBI_INIT_LIST_HEAD(&enc_reg->reg_list);
	}

	usize size_left = get_pool_base() - PHYS_MEM_START;
	usize size_right = PHYS_MEM_END - get_pool_base() - POOL_SIZE;

	enclave_add_region(HOST_EID, 0UL, PHYS_MEM_START); // for testing purpose, disable IO protection

	enclave_add_region(HOST_EID, PHYS_MEM_START, size_left);
	enclave_add_region(HOST_EID, get_pool_base() + POOL_SIZE, size_right);
}

void dump_region_list(u64 eid)
{
	lock_region();

	region_t *cur;
	int i = 0;
	enclave_region_t *enc_reg = get_enclave_regions(eid);
	sbi_printf("Dump region list of enclave %lu, count = %lu:\n",
		eid, enc_reg->count);
	
	if (!enc_reg->count) {
		unlock_region();
		return;
	}
	sbi_list_for_each_entry(cur, &enc_reg->reg_list, entry) {
		sbi_printf("%d: pa = 0x%lx, size = 0x%lx\n", i, cur->pa, cur->size);
	
		i++;
		if (i > enc_reg->count) {
			panic("Exceed max num");
		}
	}
	sbi_printf("------------------------------\n");

	unlock_region();
}