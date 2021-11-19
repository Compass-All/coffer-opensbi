#include <sbi/ebi/memutil.h>
#include <sbi/ebi/pmp.h>
#include <sbi/ebi/sm.h>
#include <sbi/riscv_asm.h>
#include <sbi/riscv_encoding.h>
#include <sbi/riscv_io.h>
#include <sbi/riscv_locks.h>
#include <sbi/sbi_string.h>
#include <sbi/sbi_hartmask.h>

#define HOSTOS_CTX (&hostos_ctx[current_hartid()])

enclave_ctx_t enclaves[NUM_ENCLAVE + 1];
enclave_ctx_t backend_driver_ctx[NUM_BACKEND_DRV];
hostos_ctx_t hostos_ctx[SBI_HARTMASK_MAX_BITS];

int enclave_on_core[NUM_CORES];
spinlock_t enclave_lock, core_lock;
spinlock_t backend_driver_lock[NUM_BACKEND_DRV];

extern char _base_start, _base_end;
extern char _be_dma_start,  _be_dma_end;

#ifdef EBI_DEBUG
uintptr_t get_pa(pte_t *root, uintptr_t va)
{
	uintptr_t l[] = { (va & MASK_L2) >> 30, (va & MASK_L1) >> 21,
			  (va & MASK_L0) >> 12 };
	pte_t tmp_entry;
	uintptr_t tmp;
	int i = 0;
	while (1) {
		tmp_entry = root[l[i]];
		if (!tmp_entry.pte_v) {
			sbi_error("Invalid\n");
			return 0;
		}
		if ((tmp_entry.pte_r | tmp_entry.pte_w | tmp_entry.pte_x)) {
			break;
		}
		tmp  = tmp_entry.ppn << 12;
		root = (pte_t *)(tmp);
		i++;
	}
	if (i == 2)
		return (tmp_entry.ppn << 12) | (va & 0xfff);
	else if (i == 1)
		return (tmp_entry.ppn >> 9) << 21 | (va & 0x1fffff);
	else {
		return 0;
	}
}
#endif // EBI_DEBUG

//TODO(Mingde) ask you to rewrite it
static void init_enclave_context(enclave_ctx_t *ectx)
{
	// these three sentences seem to be optimized
	uintptr_t new_mstatus = csr_read(CSR_MSTATUS) &
				~(MSTATUS_MPP | MSTATUS_SIE | MSTATUS_SPIE);
	new_mstatus |= MSTATUS_MPP & (MSTATUS_MPP >> 1);
	new_mstatus |= MSTATUS_SIE;
	sbi_debug("new_mstatus = %lx\n", new_mstatus);
	sbi_memset(ectx, 0, sizeof(enclave_ctx_t));
	ectx->ctx_csr.mstatus = new_mstatus;
	ectx->ctx_csr.sstatus = csr_read(CSR_SSTATUS) & ~(SSTATUS_SIE);
	ectx->ctx_csr.mepc    = ectx->start_pa;
}

static void save_csr_context(csr_ctx_t *ctx, struct sbi_trap_regs *regs)
{
	ctx->satp    = csr_read(CSR_SATP);
	ctx->mepc    = csr_read(CSR_MEPC) + 4;
	ctx->mstatus = regs->mstatus;
	// ctx->mideleg  = csr_read(CSR_MIDELEG);
	ctx->sie      = csr_read(CSR_SIE);
	ctx->stvec    = csr_read(CSR_STVEC);
	ctx->sstatus  = csr_read(CSR_SSTATUS);
	ctx->sscratch = csr_read(CSR_SSCRATCH);
	ctx->sepc     = csr_read(CSR_SEPC);
}

static void restore_csr_context(csr_ctx_t *ctx, struct sbi_trap_regs *regs)
{
	csr_write(CSR_SATP, ctx->satp);
	flush_tlb();

	// csr_write(CSR_MIDELEG, ctx->mideleg);
	csr_write(CSR_SIE, ctx->sie);
	csr_write(CSR_STVEC, ctx->stvec);
	csr_write(CSR_SSTATUS, ctx->sstatus);
	csr_write(CSR_SSCRATCH, ctx->sscratch);
	csr_write(CSR_SEPC, ctx->sepc);

	regs->mepc    = ctx->mepc - 4;
	regs->mstatus = ctx->mstatus;
}

static void save_umode_context(uintptr_t *usr_ctx, struct sbi_trap_regs *regs)
{
	sbi_memcpy(usr_ctx, regs, EAPP_CTX_SIZE);
}

static void restore_umode_context(uintptr_t *usr_ctx,
				  struct sbi_trap_regs *regs)
{
	sbi_memcpy(regs, usr_ctx, EAPP_CTX_SIZE);
}

// static void enclave_mem_free(enclave_ctx_t* ectx)
// {
//     int eid = ectx->id;
//     int i;

//     // ectx->lmap_offset_addr      = 0;
//     // ectx->pt_root_addr     = 0;
//     // ectx->inverse_map_addr = 0;
//     free_section_for_enclave(eid);

//     for (i = 0; i < PMP_REGION_MAX; i++) {
//         // ectx->pmp_reg[i].used = 0;
//         //TODO(free PMP configurations...)
//     }

//     sbi_debug("Freed enclave %d\n", eid);
// }

static size_t init_enclave(size_t mem_size)
{
	size_t enclave_id   = -1, i;
	enclave_ctx_t *ectx = NULL;
	spin_lock(&enclave_lock);
	for (i = 1; i <= NUM_ENCLAVE; ++i) {
		if (enclaves[i].status == ENC_FREE) {
			enclave_id = i;
			break;
		}
	}
	if (enclave_id < 1) {
		sbi_error("No available enclaves!\n");
		spin_unlock(&enclave_lock);
		return EBI_ERROR;
	}
	ectx = &enclaves[enclave_id];
	init_enclave_context(ectx);
	ectx->id     = enclave_id;
	ectx->status = ENC_LOAD;
	sbi_debug("Created enclave with ID=%lx\n", ectx->id);
	sbi_debug("ectx->mem_regions[0].cnt = %d\n", ectx->mem_regions[0].cnt);

	// Allocate initial memory
	// ectx->start_pa = 0;
	ectx->start_pa = alloc_paritions_for_enclave(
		ectx, 0xc00000000,
		PARTITION_UP(mem_size + EPAGE_SIZE) >> PARTITION_SHIFT);
	sbi_debug("Start PA = 0x%lx\n", ectx->start_pa);

	ectx->ctx_csr.mepc = ectx->start_pa;
	if (!ectx->start_pa) {
		sbi_error("Failed to allocate section for enclave #0x%lx\n",
			  ectx->id);
		ectx->status = ENC_FREE;
		spin_unlock(&enclave_lock);
		return EBI_ERROR;
	}
	spin_unlock(&enclave_lock);
	return enclave_id;
}

static void init_backend_drivers()
{
	uintptr_t be_dma_start = (uintptr_t)&_be_dma_start;
	enclave_ctx_t *dma_drv_ctx = &backend_driver_ctx[0];
	intptr_t new_mstatus = csr_read(CSR_MSTATUS) &
				~(MSTATUS_MPP | MSTATUS_SIE | MSTATUS_SPIE);
	new_mstatus |= MSTATUS_MPP & (MSTATUS_MPP >> 1);

	dma_drv_ctx->ctx_csr.mepc = be_dma_start;
	dma_drv_ctx->ctx_csr.satp = 0;
	dma_drv_ctx->ctx_csr.mstatus = new_mstatus;
	dma_drv_ctx->ctx_csr.sstatus = csr_read(CSR_SSTATUS) & ~(SSTATUS_SIE);
}

void init_sm(void)
{
	size_t i;
	init_memory_pool();
	// HOSTOS_CTX->status = ENC_RUN;
	for (i = 1; i <= NUM_ENCLAVE; ++i)
		enclaves[i].status = ENC_FREE;
	SPIN_LOCK_INIT(&enclave_lock);
	SPIN_LOCK_INIT(&core_lock);

	for (i = 0; i < NUM_BACKEND_DRV; i++) {
		SPIN_LOCK_INIT(&backend_driver_lock[i]);
	}
	init_backend_drivers();

	sbi_debug("enclaves init successfully!\n");
}

/*
 * Memory layout and enclave context (partial):
 *
 *                     -----------------  HIGH ADDR
 *                     ^ < user payload >
 *                     | EUSR_MEM_SIZE
 *                     v
 * ectx->eapp_start => -----------------
 *                     ^ < driver list >
 *                     | `drv_size' == DRV_MAX * sizeof(drv_addr_t)
 *                     v
 * ectx->drv_list ===> -----------------
 *                     ^ < drivers (optional) >
 *                     |
 *                     v
 *                     -----------------
 *                     ^ < base module >
 *                     | PAGE_UP(&_base_end - &_base_start)
 *                     v
 * ectx->pa_start ===> -----------------  LOW ADDR
 *
 */
uintptr_t create_enclave(struct sbi_trap_regs *regs)
{
	uintptr_t payload_addr = regs->a0;
	size_t payload_size    = regs->a1;
	enclave_ctx_t *ectx    = NULL;
	uintptr_t enclave_id   = 0;

	// uintptr_t pa_start;

	uintptr_t base_start_addr, base_end_addr;
	uintptr_t enclave_base_addr;
	size_t base_size; //, drv_size;

	// Check payload size
	sbi_debug("User payload @0x%lx\n", payload_addr);

	base_start_addr = (uintptr_t)&_base_start;
	base_end_addr	= (uintptr_t)&_base_end;
	base_size	= base_end_addr - base_start_addr;

	if ((enclave_id = init_enclave(PARTITION_UP(base_size) +
				       PARTITION_UP(payload_size))) ==
	    EBI_ERROR) {
		return EBI_ERROR;
	}
	ectx = &enclaves[enclave_id];

	// Copy base moudles (M^3)
	enclave_base_addr = ectx->start_pa;
	sbi_memcpy((void *)enclave_base_addr, (void *)base_start_addr,
		   base_size);
	ectx->eapp_start = ectx->start_pa + PARTITION_UP(base_size);
	// Copy drivers
	// TODO(how to integrate with drivers?)
	// NOTE: remember to update extx->eapp_start

	// Copy payload,
	if (copy_from_user(ectx->eapp_start, payload_addr, payload_size)) {
		return EBI_ERROR;
	}
	ectx->eapp_size = payload_size;

	return regs->a0 = enclave_id;
}

uintptr_t enter_enclave(struct sbi_trap_regs *regs)
{
	uintptr_t id	    = regs->a0;
	enclave_ctx_t *ectx = &enclaves[id];
	uint32_t hart_id    = current_hartid();
	uintptr_t base_start_addr, base_end_addr;
	size_t base_size;

	sbi_debug("regs @0x%p\n", regs);
	if (ectx->status != ENC_LOAD) {
		sbi_error("Invalid runtime state! eid = %lx\n", id);
		// sbi_error("ectx->status = %d, HOSTOS_CTX->status = %d\n",
		// 	  ectx->status, HOSTOS_CTX->status);
		return EBI_ERROR;
	}
	sbi_debug("Entering enclave #0x%lx\n", id);

	// Copy user parameters
	// memcpy_from_user(ectx->user_param, regs->a2, regs->a1);
	// sbi_debug("mepc=0x%lx\n", mepc);

	// TODO(Configure PMP, save context)
	pmp_switch(ectx);
	save_umode_context(HOSTOS_CTX->usr_ctx, regs);
	save_csr_context(&HOSTOS_CTX->ctx_csr, regs);
	restore_csr_context(&ectx->ctx_csr, regs);
	flush_tlb();

	// sbi_debug(">>> host ctx:\n");
	// dump_csr_context(HOSTOS_CTX);
	// sbi_debug(">>> enclave ctx:\n");
	// dump_csr_context(ectx);

	// #ifdef EBI_DEBUG
	// 	uintptr_t mepc_pa =
	// 		get_pa((pte_t *)((HOSTOS_CTX->ns_satp & 0xFFFFFFFFFFF) << 12),
	// 		       HOSTOS_CTX->ns_mepc);
	// 	sbi_debug("MEPC: va=%lx, pa=%lx\n", HOSTOS_CTX->ns_mepc, mepc_pa);
	// 	debug_memdump(mepc_pa, 32);
	// #endif

	// Assign the enclave to a core
	// spin_lock(&core_lock);
	enclave_on_core[hart_id] = id;
	// spin_unlock(&core_lock);

	base_start_addr = (uintptr_t)&_base_start;
	base_end_addr	= (uintptr_t)&_base_end;
	base_size	= base_end_addr - base_start_addr;

	// Initialize parameters for:
	// init_mem(_, id, mem_start, usr_size, drv_list, argc, argv)
	regs->a5 = regs->a1; // a5: argc
	regs->a6 = regs->a2; // a6: argv
	regs->a0 = ectx->start_pa;
	regs->a1 = id;		     // a1: id
	regs->a2 = ectx->eapp_start; // a2: mem_start
	regs->a3 = ectx->eapp_size;  // a3: usr_size
	regs->a4 = ectx->start_pa +
		   PAGE_UP(base_size); // a4: drv_list, TODO(currently is NULL)
	// argc and argv may be unused

	// Switch runtime status
	spin_lock(&enclave_lock);
	// HOSTOS_CTX->status = ENC_IDLE;
	ectx->status = ENC_RUN;
	spin_unlock(&enclave_lock);
	return id;
}

uintptr_t exit_enclave(struct sbi_trap_regs *regs)
{
	uintptr_t id	  = regs->a0;
	uintptr_t ret_val = regs->a1;
	uint32_t hart_id  = current_hartid();
	spin_lock(&enclave_lock);
	//TODO(deep copy )
	// enclave_ctx_t* ectx = &enclaves[id];
	region_t regions_to_free[PMP_REGION_MAX];
	sbi_memcpy(&regions_to_free, &enclaves[id].mem_regions,
		   sizeof(regions_to_free));
	if (enclaves[id].status != ENC_RUN) {
		sbi_error("Invalid runtime state! eid = %lx\n", id);
		spin_unlock(&enclave_lock);
		return EBI_ERROR;
	}

	enclaves[id].status = ENC_FREE;
	// HOSTOS_CTX->status  = ENC_RUN;
	spin_unlock(&enclave_lock);

	sbi_debug("Exiting encalve #0x%lx\n", id);

	// Free encalve memory, clean registers
	// enclave_mem_free(regions_to_free); // change implementation
	free_regions(regions_to_free, PMP_REGION_MAX);
	free_enclave_memory(&enclaves[id]);

	sbi_debug("Restoring context\n");
	// spin_lock(&core_lock);
	enclave_on_core[hart_id] = 0;
	// spin_unlock(&core_lock);

	// TODO(Linux still needs PMP to prevent access)
	pmp_switch(NULL);
	restore_umode_context(HOSTOS_CTX->usr_ctx, regs);
	restore_csr_context(&HOSTOS_CTX->ctx_csr, regs);

	// #ifdef EBI_DEBUG
	//     mtvec = csr_read(CSR_MTVEC);
	//     sbi_debug("After: mtvec=%lx\n", mtvec);
	//     uintptr_t satp = csr_read(CSR_SATP);
	//     uintptr_t mepc_pa = get_pa((pte_t*)((satp & 0xFFFFFFFFFFF) << 12), HOSTOS_CTX->ctx_csr.mepc);
	//     sbi_debug("MEPC: va=%lx, pa=%lx\n", HOSTOS_CTX->ctx_csr.mepc, mepc_pa);
	//     debug_memdump(mepc_pa, 32);
	// #endif

	// dump_csr_context(HOSTOS_CTX);

	// #ifdef EBI_DEBUG
	//     mtvec = csr_read(CSR_MTVEC);
	//     sbi_debug("After: mtvec=%lx\n", mtvec);
	// #endif

	// Set return value, switch runtime status
	regs->a0 = ret_val;

	return EBI_OK;
}

// TODO Below not tested!

uintptr_t suspend_enclave(uintptr_t eid, struct sbi_trap_regs *regs)
{
	enclave_ctx_t *ectx = &enclaves[eid];
	uint32_t hartid	    = current_hartid();

	if (ectx->status != ENC_RUN) {
		sbi_error("Suspend error\n");
		return EBI_ERROR;
	}

	enclave_on_core[hartid] = 0;
	save_umode_context(ectx->usr_ctx, regs);
	save_csr_context(&ectx->ctx_csr, regs);

	// TODO(PMP related)
	// pmp_switch(ectx);

	restore_csr_context(&HOSTOS_CTX->ctx_csr, regs);
	restore_umode_context(HOSTOS_CTX->usr_ctx, regs);

	// csr_write(CSR_SATP, 0);
	ectx->status = ENC_IDLE;

	flush_tlb();
	return 0;
}

uintptr_t resume_enclave(uintptr_t eid, struct sbi_trap_regs *regs)
{
	enclave_ctx_t *ectx = &enclaves[eid];
	uint32_t hartid	    = current_hartid();
	if (ectx->status != ENC_IDLE) {
		sbi_error("Resume %lx error\n", eid);
		// while(1);
		return EBI_ERROR;
	}

	// spin_lock(&core_lock);
	enclave_on_core[hartid] = eid;
	// spin_unlock(&core_lock);

	save_umode_context(HOSTOS_CTX->usr_ctx, regs);
	save_csr_context(&HOSTOS_CTX->ctx_csr, regs);

	pmp_switch(ectx);
	restore_csr_context(&ectx->ctx_csr, regs);
	restore_umode_context(ectx->usr_ctx, regs);

	ectx->status = ENC_RUN;
	return eid;
}

void disable_pmp()
{
	uintptr_t p0 = 0, p1 = 0, p2 = 0, p3 = 0, p4 = 0, p5 = 0, cfg = 0;
	asm volatile("csrw pmpaddr0, %[p0]\n\t"
		     "csrw pmpaddr1, %[p1]\n\t"
		     "csrw pmpaddr2, %[p2]\n\t"
		     "csrw pmpaddr3, %[p3]\n\t"
		     "csrw pmpaddr4, %[p4]\n\t"
		     "csrw pmpaddr5, %[p5]\n\t"
		     "csrw pmpcfg0, %[cfg]" ::[p0] "r"(p0),
		     [p1] "r"(p1), [p2] "r"(p2), [p3] "r"(p3), [p4] "r"(p4),
		     [p5] "r"(p5), [cfg] "r"(cfg));
}

uintptr_t goto_backend_driver(uintptr_t eid, uintptr_t drv_id, struct sbi_trap_regs *regs)
{
	enclave_ctx_t *ectx = &enclaves[eid];
	enclave_ctx_t *drv_ctx = &backend_driver_ctx[drv_id];

	disable_pmp();
	
	spin_lock(&enclave_lock);
	spin_lock(&backend_driver_lock[drv_id]);

	sbi_debug("suspending enclave %d\n", (int)eid);
	save_umode_context(ectx->usr_ctx, regs);
	save_csr_context(&ectx->ctx_csr, regs);

	restore_csr_context(&drv_ctx->ctx_csr, regs);

	spin_unlock(&enclave_lock);
	return 0;
}


// note: currently we do not change enclave_on_core on entering backend driver
// and drv_id is temporally a dummy variable
uintptr_t back_from_backend_driver(uintptr_t eid, uintptr_t drv_id, struct sbi_trap_regs *regs)
{
	enclave_ctx_t *ectx = &enclaves[eid];

	spin_lock(&enclave_lock);
	spin_unlock(&backend_driver_lock[drv_id]);

	sbi_debug("back from backend\n");
	restore_csr_context(&ectx->ctx_csr, regs);
	restore_umode_context(ectx->usr_ctx, regs);
	
	spin_unlock(&enclave_lock);
	return 0;
}