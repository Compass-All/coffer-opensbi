#include "mempool.h"
#include <sbi/riscv_locks.h>
#include <sbi/sbi_string.h>
#include <sbi/sbi_unpriv.h>

static uintptr_t alloc_aux(region_t* enc_rgn, const region_t* avail_rgn, int owner)
{
    int i;
    enc_rgn->cnt = avail_rgn->cnt;
    enc_rgn->pn = avail_rgn->pn;
    for (i = 0; i < enc_rgn->cnt; i++) {
        memory_pool[i + enc_rgn->pn].owner = owner;
    }
	spin_unlock(&memory_pool_lock);
	return PN_TO_PA(enc_rgn->pn);
}


//TODO (alloc for Linux)
static uintptr_t alloc_section_for_host_os(){
	return 0;
}

uintptr_t out_of_memory()
{
    sbi_debug("OUT OF MEMORY!");
    // TODO (should get memory from linux)
	return 0;
}

// core function of memory managment
// TODO(handle va, and memory migration)
uintptr_t alloc_paritions_for_enclave(enclave_ctx_t* ectx, uintptr_t va, int num)
{
    int i;
    uintptr_t eid;
    uintptr_t ret = 0;
    region_t avail;
    int tried_flag = 0;

    eid = ectx->id;

	spin_lock(&memory_pool_lock);
    // 0. (optimization) check whether there is any section available
    if (eid == 0) { // From Host OS
        // TODO(mantian gap betwen enclave and host OS)
        return alloc_section_for_host_os();
    }

    // // 1. Look for available sections adjacent to allocated
    // //    sections owned by the enclave. If found, update PMP config
    // //    and return the pa of the section
    // for (i = 0; i < MEMORY_POOL_PARTITION_NUM; i++) {
    //     sec = &memory_pool[i];
    // }

    // 1. if the enclave is new-created, allocate paritions to free memory
    if (ectx->mem_regions[0].cnt == 0) {
        avail = find_largest_free(0, -1, num);
        return alloc_aux(&ectx->mem_regions[0], &avail, eid);
    }

    // 2. if avaible adjacent, direct extend
    for (i = 0; i < PMP_REGION_MAX && ectx->mem_regions[i].cnt; i++) {
        avail = find_largest_nearby(ectx->mem_regions[i].pn - 1, -1, num);
        if (avail.cnt >= num) {
            avail.cnt += ectx->mem_regions[i].cnt;
            return alloc_aux(&ectx->mem_regions[i], &avail, eid);
        }
        avail = find_largest_nearby(ectx->mem_regions[i].pn + ectx->mem_regions[i].cnt, 1, num);
        if (avail.cnt >= num) {
            avail.pn = ectx->mem_regions[i].pn;
            avail.cnt += ectx->mem_regions[i].cnt;
            return alloc_aux(&ectx->mem_regions[i], &avail, eid);
        }
    }

    // 3. if avaible PMP entry, direct alloc
    if (i < PMP_REGION_MAX) {
        avail = find_largest_free(0, -1, num);
        return alloc_aux(&ectx->mem_regions[i], &avail, eid);
    }

    // 4. consider migrate to the largest free space
    //TODO

    sbi_debug("compact due to %ld\n", eid);
    if (tried_flag) {
        return out_of_memory();
    }
    // page_compaction();
    tried_flag = 1;
	spin_unlock(&memory_pool_lock);
	return ret;
}

void free_enclave_memory(enclave_ctx_t* ectx)
{
    int i, j;

    for (i = 0; i < PMP_REGION_MAX && ectx->mem_regions[i].cnt; i++) {
        sbi_memset((void*) PN_TO_PA(ectx->mem_regions[i].pn), 0, ectx->mem_regions[i].cnt << PARTITION_SHIFT);
        for (j = 0; j < ectx->mem_regions[i].cnt; j++) {
            memory_pool[j + ectx->mem_regions[i].pn].owner = -1;
        }
    }
}

void copy_from_user(uintptr_t maddr, uintptr_t uaddr, uintptr_t size)
{
    struct sbi_trap_info _;
    while (size > 0) {
        /* 8 bytes per iter */
        if (size >= 8) {
            *(uint64_t*)maddr = sbi_load_u64((uint64_t*)uaddr, &_);
            // load_uint64_t((uint64_t *)uaddr, mepc);
            maddr += 8;
            uaddr += 8;
            size -= 8;
        } else if (size >= 4) {
            *(uint32_t*)maddr = sbi_load_u32((uint32_t*)uaddr, &_);
            maddr += 4;
            uaddr += 4;
            size -= 4;
        } else if (size >= 2) {
            *(uint16_t*)maddr = sbi_load_u16((uint16_t*)uaddr, &_);
            maddr += 2;
            uaddr += 2;
            size -= 2;
        } else {
            *(uint8_t*)maddr = sbi_load_u8((uint8_t*)uaddr, &_);
            // sbi_printf("%c\n", *(char *)maddr);
            ++maddr;
            ++uaddr;
            --size;
        }
    }
}