#include "mem_tools.h"
#include "mempool.h"
#include <sbi/ebi/ipi.h>
#include <sbi/riscv_asm.h>
#include <sbi/riscv_encoding.h>
#include <sbi/riscv_locks.h>
#include <sbi/sbi_string.h>
#include <sbi/sbi_unpriv.h>
#include <util/gnu_attribute.h>
#include <types.h>
#include <memory/page_table.h>

static inline uintptr_t alloc_aux(region_t* enc_rgn, const region_t* avail_rgn, int owner, uintptr_t va)
{
    int i;
    enc_rgn->cnt = avail_rgn->cnt;
    enc_rgn->pn = avail_rgn->pn;
    for (i = 0; i < enc_rgn->cnt; i++) {
        memory_pool[i + enc_rgn->pn].owner = owner;
        memory_pool[i + enc_rgn->pn].va = va + i * PARTITION_SIZE;
    }
    spin_unlock(&memory_pool_lock);
    return PN_TO_PA(enc_rgn->pn);
}

static region_t* find_smallest_region(enclave_ctx_t* ectx)
{
    region_t* ret = &ectx->mem_regions[0];
    int i;
    for (i = 1; i < PMP_REGION_MAX && ectx->mem_regions[i].cnt; i++) {
        if (ectx->mem_regions[i].cnt < ret->cnt) {
            ret = &ectx->mem_regions[i];
        }
    }
    return ret;
}

static pte_t* get_pte(pte_t* root, uintptr_t va)
{
    uintptr_t layer_offset[] = { (va & MASK_L2) >> 30, (va & MASK_L1) >> 21,
        (va & MASK_L0) >> 12 };
    pte_t* tmp_entry;
    int i;
    for (i = 0; i < 3; ++i) {
        tmp_entry = &root[layer_offset[i]];
        if (!tmp_entry->v) {
            return NULL;
        }
        if ((tmp_entry->r | tmp_entry->w | tmp_entry->x)) {
            return tmp_entry;
        }
        root = (pte_t*)((uintptr_t)tmp_entry->ppn << EPAGE_SHIFT);
    }
    return NULL;
}

paddr_t get_pa(pte_t *table_root, vaddr_t va)
{
	sv39_vaddr_t vaddr = va_to_sv39(va);
	pte_t pte = *get_pte(table_root, va);
	return (pte.ppn << PAGE_SHIFT) + vaddr.offset;
}

static void update_page_table(
    paddr_t root_addr,
    usize   pa_diff,
    paddr_t region_start,
    paddr_t region_end
)
{
    pte_t *table_root = (pte_t *)root_addr;
    const u32 number_of_pte = PAGE_SIZE / sizeof(pte_t);

    for (int i = 0; i < number_of_pte; i++) {
        pte_t *pte = &table_root[i];
        if (pte->v == 0)
            continue;

        paddr_t paddr = pte->ppn << PAGE_SHIFT;
        if (paddr >= region_start && paddr < region_end) {
            show(paddr);
            paddr += pa_diff;   // signed addition
            pte->ppn = paddr >> PAGE_SHIFT;
            show(paddr);
        }

        if (pte->r == 0 && pte->w == 0 && pte->x == 0) {
            update_page_table(paddr, pa_diff, region_start, region_end);
        }
    }
}

static u32 region_migration(
    region_t *src_region,
    region_t *dst_region,
    int current_eid
)
{
    paddr_t src_pa  = PN_TO_PA(src_region->pn);
    paddr_t dst_pa  = PN_TO_PA(dst_region->pn);
    usize   pa_diff = dst_pa - src_pa;
    usize   migrated_sz = src_region->cnt << PARTITION_SHIFT;
    int     src_owner = memory_pool[src_region->pn].owner;
    enclave_ctx_t* ectx = &enclaves[src_owner];
    paddr_t emod_manager_pa = ectx->start_pa;
    paddr_t page_table_addr;
    csr_satp_t satp;
    u64     satp_value;

    sbi_debug("perfroming migration from PN#%d to PN#%d\n",
        src_region->pn, dst_region->pn);
    show(src_pa); show(dst_pa); show(pa_diff);
    show(migrated_sz); show(src_owner);

    // 1. copy and set owner
    sbi_memcpy((void*)dst_pa, (void*)src_pa, migrated_sz);
    for (int i = 0; i < src_region->cnt; i++)
        memory_pool[dst_region->pn + i].owner = ectx->id;

    // 2. if primary partition is migrated, update csr
    if (emod_manager_pa >= src_pa
        && emod_manager_pa <= src_pa + migrated_sz) {
        sbi_debug("primary partition migrated\n");
        ectx->start_pa      += pa_diff;
        ectx->eapp_start    += pa_diff;
        page_table_addr = ectx->start_pa + ectx->page_table_offset;
        satp = (csr_satp_t) {
            .ppn    = page_table_addr >> PAGE_SHIFT,
            .asid   = 0,
            .mode   = SATP_SV39,
        };
        satp_value = *(u64 *)&satp;
        if (current_eid == src_owner) {
            csr_write(CSR_SATP, satp_value);
        } else {
            ectx->ctx_csr.satp = satp_value;
        }
    }
    
    page_table_addr = ectx->start_pa + ectx->page_table_offset;
    // 3. update_page_table
    update_page_table(
        page_table_addr,
        pa_diff,
        src_pa,
        src_pa + migrated_sz
    );

    // 4. free source
    free_regions(src_region, 1);

    return dst_region->pn + src_region->cnt;
}

// static uint32_t region_migration(region_t* src_region, region_t* dst_region,
//     int current_id)
// {
//     uintptr_t src_pa = PN_TO_PA(src_region->pn);
//     uintptr_t dst_pa = PN_TO_PA(dst_region->pn);
//     uintptr_t pa_diff = dst_pa - src_pa;
//     uintptr_t migrated_sz = src_region->cnt << PARTITION_SHIFT;
//     int src_owner = memory_pool[src_region->pn].owner;
//     uintptr_t linear_start_va = memory_pool[src_region->pn].va;
//     // uint32_t hartid		  = current_hartid();
//     // uintptr_t eid		  = (uintptr_t)enclave_on_core[hartid];
//     enclave_ctx_t* ectx = &enclaves[src_owner];
//     bool in_pagetable = 0;
//     uintptr_t *pt_root_addr = NULL, *offset_addr = NULL;
//     inverse_map_t* inv_map_addr = NULL;
//     uintptr_t pt_root = 0;
//     int i, tmp_pn;
//     uintptr_t va, satp, offset;
//     inverse_map_t* inv_map_entry;

//     pt_root_addr = (uintptr_t*)ectx->pt_root_addr;
//     if (pt_root_addr) {
//         tmp_pn = ((uintptr_t)pt_root_addr - MEMORY_POOL_START) >> PARTITION_SHIFT;
//         inv_map_addr = (inverse_map_t*)ectx->inverse_map_addr;
//         offset_addr = (uintptr_t*)ectx->lmap_offset_addr;
//         pt_root = *pt_root_addr;

//         // 1. judge whether the region contains pagetable
//         if (src_region->pn <= tmp_pn && tmp_pn < src_region->pn + src_region->cnt) {
//             sbi_debug("the region to be migrated contains pagetable\n");
//             in_pagetable = true;
//         }
//     } else {
//         in_pagetable = false;
//     }
//     sbi_debug("perfroming migration from PN#%d to PN#%d, linear_start_va = 0x%lx\n", src_region->pn, dst_region->pn,
//         linear_start_va);

//     // 2. Copy, set VA&owner
//     sbi_memcpy((void*)dst_pa, (void*)src_pa, migrated_sz);
//     for (i = 0; i < src_region->cnt; i++) {
//         memory_pool[dst_region->pn + i].owner = ectx->id;
//         memory_pool[dst_region->pn + i].va = memory_pool[src_region->pn + i].va;
//     }

//     tmp_pn = (ectx->start_pa - MEMORY_POOL_START) >> PARTITION_SHIFT;
//     sbi_debug("tmp_pn: %d, src_region: region@{pn=%d, cnt=%d}\n", tmp_pn, src_region->pn, src_region->cnt);
//     if (src_region->pn <= tmp_pn && tmp_pn < src_region->pn + src_region->cnt) {
//         ectx->start_pa += pa_diff;
//         sbi_debug("updtate start_pa:%lx\n", ectx->start_pa);
//     }

//     tmp_pn = (ectx->eapp_start - MEMORY_POOL_START) >> PARTITION_SHIFT;
//     if (src_region->pn <= tmp_pn && tmp_pn < src_region->pn + src_region->cnt) {
//         ectx->eapp_start += pa_diff;
//         sbi_debug("updtate eapp_start:%lx\n", ectx->eapp_start);
//     }

//     // 3. For base module, calculate the new PA of pt_root,
//     //    inv_map, and va_pa_offset.
//     //    Update the enclave context, and their value accordingly
//     if (in_pagetable) {
//         ectx->pt_root_addr += pa_diff;
//         ectx->inverse_map_addr += pa_diff;
//         ectx->lmap_offset_addr += pa_diff;

//         // ectx->drv_list += pa_diff;

//         pt_root_addr = (uintptr_t*)ectx->pt_root_addr;
//         inv_map_addr = (inverse_map_t*)ectx->inverse_map_addr;
//         offset_addr = (uintptr_t*)ectx->lmap_offset_addr;

//         // Update pt_root
//         *pt_root_addr += pa_diff; // value of pt_root update
//         pt_root = *pt_root_addr;
//         satp = pt_root >> EPAGE_SHIFT;
//         satp |= (uintptr_t)SATP_MODE_SV39 << 60;

//         if (current_id == src_owner) {
//             csr_write(CSR_SATP, satp);
//         } else {
//             ectx->ctx_csr.satp = satp;
//         }

//         *offset_addr -= pa_diff;
//     }

//     // 4. Update page table
//     //	a. update tree PTE
//     //	b. update leaf PTE
//     //		For each PA in the section:
//     //		(1). updates its linear map pte
//     //		(2). check the inverse map, update the PTE if PA is
//     //		     in the table and update the inverse map
//     if (in_pagetable)
//         update_tree_pte(pt_root, pa_diff);

//     for (offset = 0; offset < migrated_sz; offset += EPAGE_SIZE) {
//         update_leaf_pte(pt_root, linear_start_va + offset, dst_pa + offset);
//     }

//     for (offset = 0; offset < migrated_sz; offset += EPAGE_SIZE) {
//         inv_map_entry = look_up_inverse_map((inverse_map_t*)inv_map_addr, src_pa + offset);
        // if (src_pa + offset == 0x140d8f000) {
//             sbi_debug("find it!\n");
//             sbi_debug("find it inv_map_entry is inverse_map_t@{pa=0x%lx, va=0x%lx, cnt=%u}\n ", inv_map_entry->pa, inv_map_entry->va, inv_map_entry->count);
//             debug();
//         }
//         if (inv_map_entry) {
//             for (i = 0; i < inv_map_entry->count; i++) {
//                 va = inv_map_entry->va + i * EPAGE_SIZE;
//                 update_leaf_pte(pt_root, va,
//                     inv_map_entry->pa + pa_diff + i * EPAGE_SIZE);
//             }
//             inv_map_entry->pa += pa_diff;
//         }
//     }

//     // 5. Free the source sectino
//     free_regions(src_region, 1);

//     // flush_dcache_range(dst_pa, dst_pa + SECTION_SIZE);
//     // invalidate_dcache_range(src_pa, src_pa + SECTION_SIZE);
//     // if (!in_pagetable) {
//     // 	flush_dcache_range(pt_root,
//     // 			   pt_root + PAGE_DIR_POOL * EPAGE_SIZE);
//     // }

//     return dst_region->pn + src_region->cnt;
// }

static int partition_swap(int p1, int p2)
{
    int free_partition_index = -1;
    int cur_eid = enclave_on_core[current_hartid()];
    region_t rg1, rg2, tmp;
    rg1 = (region_t) { memory_pool[p1].pn, 1 };
    rg2 = (region_t) { memory_pool[p2].pn, 1 };
    if (memory_pool[p1].owner == -1) {
        return region_migration(&rg2, &rg1, cur_eid);
    }
    if (memory_pool[p2].owner == -1) {
        return region_migration(&rg1, &rg2, cur_eid);
    }

    for (int i = 0; i < MEMORY_POOL_PARTITION_NUM; i++) {
        if (memory_pool[i].owner == -1) {
            free_partition_index = i;
            break;
        }
    }

    if (free_partition_index == -1) {
        sbi_error("NO SPACE FOR COMPACTION");
        return -1;
    }

    tmp = (region_t) { memory_pool[free_partition_index].pn, 1 };
    region_migration(&rg1, &tmp, cur_eid);
    region_migration(&rg2, &rg1, cur_eid);
    region_migration(&tmp, &rg2, cur_eid);

    sbi_memset((void*)(PN_TO_PA(memory_pool[free_partition_index].pn)), 0, PARTITION_SIZE);
    return 0;
}

static void page_compaction()
{
    int i, x, last = 0;
    region_t* tmp_enc_regions;
#ifdef EBI_DEBUG
    dump_partition_ownership();
#endif

    sbi_debug("[M mode section_compaction]\n");
    // sbi_error("PAGE COMPACTION NOT IMPLEMENTED YET");

#ifdef EBI_EVAL
    // dump_utilization_rate();
#endif

    for (i = 1; i < MEMORY_POOL_PARTITION_NUM; i++) {
        if (memory_pool[i].owner == memory_pool[i - 1].owner) {
            continue;
        }
        for (x = i + 1; x < MEMORY_POOL_PARTITION_NUM; x++) {
            if (memory_pool[x].owner == memory_pool[i - 1].owner) {
                break;
            }
        }
        // No other partition anymore
        if (x == MEMORY_POOL_PARTITION_NUM) {
            continue;
        }

        partition_swap(i, x);
    }

    // rebuild regions for all enclaves
    for (i = 1; i <= MEMORY_POOL_PARTITION_NUM; i++) {
        if (i != MEMORY_POOL_PARTITION_NUM && memory_pool[i].owner == -1) {
            continue;
        }
        if (i == MEMORY_POOL_PARTITION_NUM || memory_pool[i].owner != memory_pool[i - 1].owner) {
            tmp_enc_regions = enclaves[memory_pool[i - 1].owner].mem_regions;
            sbi_memset(tmp_enc_regions, 0, PMP_REGION_MAX * sizeof(region_t));
            tmp_enc_regions[0].pn = last;
            tmp_enc_regions[0].cnt = i - last;
            last = i;
            // enclaves[memory_pool[i-1].owner].mem_regions[0] =
        }
    }
    flush_tlb();
#ifdef EBI_DEBUG
    sbi_debug("Partition Compaction Finished\n");
    dump_partition_ownership();
#endif
}

// TODO (alloc for Linux)
static uintptr_t alloc_section_for_host_os()
{
    return 0;
}

uintptr_t out_of_memory()
{
    sbi_debug("OUT OF MEMORY!");
    // TODO (should get memory from linux?)
    return 0;
}

// core function of memory management
// TODO(handle va, and memory migration)
uintptr_t alloc_partitions_for_enclave(enclave_ctx_t* ectx, uintptr_t va, int num)
{
    int i;
    uintptr_t eid;
    region_t avail;
    region_t* tmp;
    int tried_flag = 0;
    uintptr_t ret;
    eid = ectx->id;

    spin_lock(&memory_pool_lock);
    // 0. (optimization) check whether there is any section available
    if (eid == 0) { // From Host OS
        // TODO(maintain gap betwen enclave and host OS)
        return alloc_section_for_host_os();
    }

extend:
    // 1. if the enclave is new-created, allocate partitions to free memory
    if (ectx->mem_regions[0].cnt == 0) {
        avail = find_largest_free(0, -1, num);
        if (avail.cnt < num)
            goto compact;
        return alloc_aux(&ectx->mem_regions[0], &avail, eid, va);
    }

    // 2. if available adjacent partitions exist, direct extend the current one
    for (i = 0; i < PMP_REGION_MAX && ectx->mem_regions[i].cnt; i++) {
        avail = find_largest_nearby(ectx->mem_regions[i].pn - 1, -1,
            num);
        if (avail.cnt >= num) {
            avail.cnt += ectx->mem_regions[i].cnt;
            return alloc_aux(&ectx->mem_regions[i], &avail, eid, va);
        }
        avail = find_largest_nearby(ectx->mem_regions[i].pn + ectx->mem_regions[i].cnt, 1, num);
        if (avail.cnt >= num) {
            avail.pn = ectx->mem_regions[i].pn;
            avail.cnt += ectx->mem_regions[i].cnt;
            return alloc_aux(&ectx->mem_regions[i], &avail, eid, va);
        }
    }

    // 3. if extra PMP entry exists, direct allocate
    if (i < PMP_REGION_MAX) {
        avail = find_largest_free(0, -1, num);
        return alloc_aux(&ectx->mem_regions[i], &avail, eid, va);
    }

    // 4. consider migrating to the largest free space
    tmp = find_smallest_region(ectx);
    avail = find_largest_free(0, -1, tmp->cnt + num);
    if (avail.cnt >= tmp->cnt) {
        spin_unlock(&memory_pool_lock);
        ret = PN_TO_PA(region_migration(tmp, &avail, eid));

        // Flush TLB and D-cache
        flush_tlb();
        sbi_debug("flush tlb finished\n");
        return ret;
    }

compact:
    // 5. compaction
    sbi_debug("compact for %ld\n", eid);
    if (tried_flag) {
        spin_unlock(&memory_pool_lock);
        return out_of_memory();
    }
    ipi_send_ebi_suspend();
    page_compaction();
    ipi_send_ebi_resume();
    // Flush TLB and D-cache
    flush_tlb();
    sbi_debug("flush tlb finished\n");

    tried_flag = 1;
    goto extend;

    __builtin_unreachable();
}

void free_enclave_memory(enclave_ctx_t* ectx)
{
    int i, j;

    for (i = 0; i < PMP_REGION_MAX && ectx->mem_regions[i].cnt; i++) {
        sbi_memset((void*)PN_TO_PA(ectx->mem_regions[i].pn), 0,
            ectx->mem_regions[i].cnt * PARTITION_SIZE);
        for (j = 0; j < ectx->mem_regions[i].cnt; j++) {
            memory_pool[j + ectx->mem_regions[i].pn].owner = -1;
        }
    }
}

int copy_from_user(uintptr_t maddr, uintptr_t uaddr, uintptr_t size)
{
    struct sbi_trap_info _;
    while (size > 0) {
        if (size >= 8) {
            *(uint64_t*)maddr = sbi_load_u64((uint64_t*)uaddr, &_);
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
            ++maddr;
            ++uaddr;
            --size;
        }
        if (_.cause) {
            sbi_error("Copy failed at 0x%lx\n", maddr);
            return EBI_ERROR;
        }
    }
    return 0;
}