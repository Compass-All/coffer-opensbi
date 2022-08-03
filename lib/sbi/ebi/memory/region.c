#include <sbi/ebi/region.h>
#include <types.h>
#include <sbi/ebi/partition_pool.h>
#include <sbi/ebi/enclave.h>
#include <sbi/riscv_locks.h>
#include <sbi/ebi/ebi_debug.h>
#include <enclave/eid.h>
#include <sbi/sbi_system.h>

#define NUM_MAX_REGION	NUM_PARTITIONS
#define PHYS_MEM_START	0x80000000UL
#define PHYS_MEM_END	0x480000000UL

/**
 * Use an array of length NUM_MAX_REGION as a linked list
 * accessed as array.
*/

typedef struct {
	paddr_t pa;
	usize 	size;
	usize	next;

	u8		valid;
} region_t;

typedef struct {
	usize head;
	usize cnt;
} enclave_region_t;

typedef struct {
	usize idx;
	u8	  ok;
} match_result_t;

static region_t region_list[NUM_MAX_REGION];
static enclave_region_t enclave_region[NUM_ENCLAVE + 1];

static spinlock_t region_lock;

// must be used within locks
static void set_region(usize idx, paddr_t pa, usize size)
{
	region_t *reg = &region_list[idx];
	if (!reg->valid)
		panic("cannot set invalid region\n");

	reg->pa 	= pa;
	reg->size	= size;
}

static inline region_t *get_region(usize idx)
{
	return &region_list[idx];
}

static void clear_region(usize idx)
{
	region_t *reg = get_region(idx);
	if (!reg->valid)
		panic("region invalid\n");
	
	reg->pa = 0;
	reg->size = 0;
	reg->next = 0;
	reg->valid = 0;
}

// return allocated index
// must be used within locks
static usize insert_region(paddr_t pa, usize size)
{
	usize i;

	for (i = 0; i < NUM_MAX_REGION; i++) {
		region_t *reg = get_region(i);
		if (reg->size == 0) {
			reg->pa 	= pa;
			reg->size 	= size;
			reg->next	= i;
			reg->valid  = 1;

			return i;
		}
	}

	// should never reach here
	panic("no free region\n");
}

static match_result_t match_region(usize eid, paddr_t pa)
{
	match_result_t ret = {
		.ok = 0,
		.idx = 0
	};

	enclave_region_t *enc_reg = &enclave_region[eid];

	usize cur = enc_reg->head;
	region_t *reg = get_region(cur);

	while (reg->valid) {
		if (pa >= reg->pa && pa < reg->pa + reg->size) {
			ret.ok = 1;
			ret.idx = cur;

			return ret;
		}

		cur = reg->next;
		reg = get_region(cur);
	}

	return ret;
}

static void remove_region(usize eid, usize idx)
{
	enclave_region_t *enc_reg = &enclave_region[eid];

	usize cur = enc_reg->head;
	usize prev = cur;
	region_t *reg = get_region(cur);

	while (reg->valid && cur != idx) {
		prev = cur;
		cur = reg->next;
		reg = get_region(cur);
	}

	if (!reg->valid)
		panic("Error: region not found in list");	
	
	region_t *prev_reg = get_region(prev);
	prev_reg->next = reg->next;

	clear_region(cur);
}

static void reset_head(usize eid, usize new_head)
{
	enclave_region_t *enc_reg = &enclave_region[eid];

	usize cur = enc_reg->head;
	usize prev;
	region_t *reg = get_region(cur);

	if (cur == new_head)
		return;

	while (reg->valid && cur != new_head) {
		prev = cur;
		cur = reg->next;
		reg = get_region(cur);
	}

	if (!reg->valid)
		panic("Error: new head not found in list");

	region_t *prev_reg = get_region(prev);
	prev_reg->next = reg->next;
	reg->next = enc_reg->head;
	enc_reg->head = new_head;
}

static void __enclave_add_region(usize eid, paddr_t pa, usize size)
{
	enclave_region_t *enc_reg = &enclave_region[eid];
	if (!enc_reg->cnt) {
		enc_reg->head = insert_region(pa, size);
		enc_reg->cnt++;

		sbi_debug("enclave %lu first region, index = %lu\n",
			eid, enc_reg->head);
		show(pa);
		show(size);
	} else {
		usize cur = enc_reg->head;
		usize prev = cur;
		region_t *reg = get_region(cur);

		while (reg->valid) {
			paddr_t start = -1UL;
			if (pa == reg->pa + reg->size) { // right adjacent
				start = reg->pa;
			} else if (pa + size == reg->pa) { // left adjacent
				start = pa;
			}

			if (start != -1UL) {
				set_region(cur, start, reg->size + size);
				return;
			}

			prev = cur;
			cur = reg->next;
			reg = get_region(cur);
		}

		reg = get_region(prev);
		reg->next = insert_region(pa, size);
		enc_reg->cnt++;
	}
}

static region_info_t __lookup_region(usize eid, usize cnt)
{
	region_info_t ret = {
		.pa = 0,
		.size = 0
	};

	enclave_region_t *enc_reg = &enclave_region[eid];
	usize cur = enc_reg->head;
	region_t *reg = get_region(cur);
	for (usize i = 1; i <= enc_reg->cnt; i++) {
		if (i == cnt) {
			ret.pa = reg->pa;
			ret.size = reg->size;
			break;
		}

		cur = reg->next;
		reg = get_region(cur);
	}

	return ret;
}

static region_info_t __get_smallest_region(usize eid)
{
	region_info_t ret = {
		.pa = 0,
		.size = 0
	};

	enclave_region_t *enc_reg = &enclave_region[eid];
	usize cur = enc_reg->head;
	region_t *reg = get_region(cur);
	usize min_idx = cur;
	usize min_size = reg->size;
	for (usize i = 1; i <= enc_reg->cnt; i++) {
		if (min_size > reg->size)
			min_idx = cur;

		cur = reg->next;
		reg = get_region(cur);
	}
	region_t *min_reg = get_region(min_idx);
	ret.pa = min_reg->pa;
	ret.size = min_reg->size;

	return ret;
}

void enclave_add_region(usize eid, paddr_t pa, usize size)
{
	spin_lock(&region_lock);
	__enclave_add_region(eid, pa, size);
	spin_unlock(&region_lock);
}

int enclave_hit_region(usize eid, paddr_t pa)
{
	spin_lock(&region_lock);

	match_result_t res = match_region(eid, pa);
	if (!res.ok) {
		spin_unlock(&region_lock);
		return -1;
	}
	reset_head(eid, res.idx);

	spin_unlock(&region_lock);
	return 0;
}

void enclave_migrate_region(usize eid, paddr_t src_pa, paddr_t dst_pa)
{
	spin_lock(&region_lock);

	match_result_t res = match_region(eid, src_pa);
	if (!res.ok)
		panic("Error: migration info error\n");

	region_t *src_reg = get_region(res.idx);

	__enclave_add_region(eid, dst_pa, src_reg->size);
	remove_region(eid, res.idx);

	spin_unlock(&region_lock);
}

void free_enclave_regions(usize eid)
{
	spin_lock(&region_lock);

	enclave_region_t *enc_reg = &enclave_region[eid];

	usize cur = enc_reg->head;
	region_t *reg = get_region(cur);
	while (reg->valid) {
		usize next = reg->next;
		clear_region(cur);

		cur = next;
		reg = get_region(cur);
	}

	enc_reg->cnt = 0;
	enc_reg->head = 0;

	spin_unlock(&region_lock);
}

region_info_t lookup_region(usize eid, usize cnt)
{
	region_info_t ret;
	spin_lock(&region_lock);
	ret = __lookup_region(eid, cnt);
	spin_unlock(&region_lock);
	return ret;
}

usize get_enclave_region_num(usize eid)
{
	enclave_region_t *enc_reg = &enclave_region[eid];
	return enc_reg->cnt;
}

region_info_t get_smallest_region(usize eid)
{
	region_info_t ret;
	spin_lock(&region_lock);
	ret = __get_smallest_region(eid);
	spin_unlock(&region_lock);
	return ret;
}

__unused void dump_region(usize eid)
{
	enclave_region_t *enc_reg = &enclave_region[eid];

	usize cur = enc_reg->head;
	region_t *reg = get_region(cur);
	usize i = 1;
	while (reg->valid) {
		sbi_printf("Enclave %lu region %lu: pa = 0x%lx, size = 0x%lx\n",
			eid, i, reg->pa, reg->size);

		cur = reg->next;
		reg = get_region(cur);
		i++;
	}	
}

void init_regions()
{
	SPIN_LOCK_INIT(&region_lock);

	// init host region
	usize size_left = get_pool_base() - PHYS_MEM_START;
	usize size_right = PHYS_MEM_END - get_pool_base() - POOL_SIZE;
	enclave_add_region(HOST_EID, PHYS_MEM_START, size_left);
	enclave_add_region(HOST_EID, get_pool_base() + POOL_SIZE, size_right);
}