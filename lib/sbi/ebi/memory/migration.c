#include "migration.h"

static void update_page_table()
{
	return 0;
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
    paddr_t payload_pa = ectx->eapp_start;
    paddr_t page_table_addr;
    csr_satp_t satp;
    u64     satp_value;

#ifdef EBI_DEBUG
    dump_partition_ownership();
#endif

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
        ectx->start_pa                  += pa_diff;
        ectx->emod_manager_start_pa_ptr += pa_diff;
        ectx->payload_start_pa_ptr      += pa_diff;
        *(u64 *)ectx->emod_manager_start_pa_ptr += pa_diff;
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
    // if payload partition is migrated, update context
    if (payload_pa >= src_pa
        && payload_pa <= src_pa + migrated_sz) {
        sbi_debug("payload partition migrated\n");
        ectx->eapp_start                    += pa_diff;
        *(u64 *)ectx->payload_start_pa_ptr  += pa_diff;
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

#ifdef EBI_DEBUG
    dump_partition_ownership();
#endif

    return dst_region->pn + src_region->cnt;
}