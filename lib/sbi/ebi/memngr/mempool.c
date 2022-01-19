#include "mempool.h"
#include <sbi/sbi_string.h>

partition_t memory_pool[MEMORY_POOL_PARTITION_NUM];
spinlock_t memory_pool_lock;

int compacted = 0;

static int pa_to_partition_up(uintptr_t pa)
{
    uintptr_t diff;
    if (pa < MEMORY_POOL_START) {
        pa = MEMORY_POOL_START;
    }
    diff = pa - MEMORY_POOL_START;
    if (diff % PARTITION_SIZE == 0) {
        return diff / PARTITION_SIZE;
    }
    return diff / PARTITION_SIZE + 1;
}

static int pa_to_partition_down(uintptr_t pa)
{
    uintptr_t diff;

    if (pa > MEMORY_POOL_END) {
        return MEMORY_POOL_PARTITION_NUM;
    }
    diff = pa - MEMORY_POOL_START;
    return diff / MEMORY_POOL_SIZE;
}

// find the largest continuous free partitions, O(N)
// maybe we can add some data structute to maintain relavant info
region_t find_largest_free(uintptr_t pa_start, uintptr_t pa_end, int req_num)
{
    int i;
    partition_t* ptn;
    uintptr_t head = 0, tail = 0;
    int hit = 0;
    int max_len = 0;
    int len;
    region_t ret = { 0 };
    int start = pa_to_partition_up(pa_start);
    int end = pa_to_partition_down(pa_end);

    // for_each_partition_in_pool(memory_pool, ptn, i)
    for (i = start; i < end; i++) {
        ptn = &memory_pool[i];
        if (ptn->owner >= 0 && hit) {
            len = (int)(tail - head + 1);
            if (len > max_len) {
                max_len = len;
                ret.pn = head;
                ret.cnt = max_len;
            }
            hit = 0;
        }

        if (ptn->owner < 0 && !hit) {
            head = ptn->pn;
            tail = ptn->pn;
            hit = 1;
            continue;
        }

        if (ptn->owner < 0 && hit) {
            tail++;
        }
    }

    if (hit) {
        len = (int)(tail - head + 1);
        if (len > max_len) {
            max_len = len;
            ret.pn = head;
            ret.cnt = max_len;
        }
    }

    if (ret.cnt > req_num) {
        ret.pn += (ret.cnt - req_num) / 2;
        ret.cnt = req_num;
    }
    // sbi_debug("largest free is region@{pn=%d, cnt=%d}\n", ret.pn, ret.cnt);
    return ret;
}

// step = -1 or 1
region_t find_largest_nearby(uintptr_t pn_start, int step, int req_num)
{
    int i;
    region_t ret = { .pn = pn_start, .cnt = 0 };
    for (i = pn_start; i >= 0 && i < MEMORY_POOL_PARTITION_NUM; i += step) {
        if ((!is_free(i)) || ret.cnt == req_num) {
            ret.pn += (step == -1);
            return ret;
        }
        ret.pn -= (step == -1);
        ret.cnt++;
    }
    ret.pn += (step == -1);
    return ret;
}

// partition_t *find_avail_partitions(int num)
// {
// 	uintptr_t ret_pn = 0;
// 	partition_t *sec = NULL;
// 	region_t reg	 = find_largest_free();

// 	if (reg.cnt == 0) {
// 		return NULL;
// 	}
// 	ret_pn = reg.pn + (reg.cnt >> 1);
// 	return &PN_TO_PARTITION(ret_pn);
// }

// void update_partition_info(uintptr_t pn, int owner, uintptr_t va)
// {
//     partition_t* ptn = &PN_TO_PARTITION(pn);
//     ptn->owner = owner;
//     ptn->va = va;
// }

void init_memory_pool()
{
    int i;
    // partition_t* pt = NULL;
    for (i = 0; i < MEMORY_POOL_PARTITION_NUM; i++) {
        // pt = &memory_pool[i];
        memory_pool[i].pn = i;
        memory_pool[i].owner = -1;
    }

    SPIN_LOCK_INIT(&memory_pool_lock);
}

void free_regions(region_t* rgns, size_t n)
{
    spin_trylock(&memory_pool_lock);
    int i, j;
    for (i = 0; i < n; ++i) {
        for (j = 0; j < rgns[i].cnt; ++j) {
            memory_pool[rgns[i].pn + j].owner = -1;
        }
    }
    spin_unlock(&memory_pool_lock);
}

#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic push
void dump_section_ownership()
{
	
	int i, j;
	partition_t *sec;
	// const int line_len = 5; // complex version
	const int line_len = 32; // brief version

	// complex version (do not delete)
	sbi_debug("------------------------- start\n");
	// for (j = 0; j < MEMORY_POOL_SECTION_NUM; j += line_len) {
	// 	for (i = 0, sec = &memory_pool[i+j];
	// 			i < line_len;
	// 			i++, sec = &memory_pool[i+j])
	// 		sbi_printf("0x%lx: %d\t", sec->sfn, sec->owner);
	// 	sbi_printf("\n");
	// }

	// brief version (do not delete)
	for (j = 0; j < MEMORY_POOL_PARTITION_NUM; j += line_len) {

		for (i = 0, sec = &memory_pool[i + j];
		     i < line_len && i + j < MEMORY_POOL_PARTITION_NUM;
		     i++, sec = &memory_pool[i + j]) {
			if (sec->owner < 0)
				sbi_printf("%4s", "x");
			else
				sbi_printf("%4d", sec->owner);
		}
		sbi_printf("\n");
	}

	sbi_debug("--------------------------- end\n");
	//
}
#pragma GCC diagnostic pop

void debug_memdump(uintptr_t addr, size_t size)
{
	uint32_t *ptr = (uint32_t *)addr;
	while (size--) {
		sbi_debug("%16p : %8x\n", ptr, *ptr);
		ptr++;
	}
}