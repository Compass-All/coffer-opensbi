#include <sbi/ebi/sm.h>
#include <sbi/ebi/enclave.h>
#include <sbi/sbi_ecall.h>
#include <sbi/sbi_ipi.h>
#include <sbi/ebi/ebi_debug.h>

int init_sm()
{
	int rc;

	init_enclave_desc();

	// init_memory_pool();

    rc = sbi_ecall_register_extension(&ecall_ebi);
    if (rc) {
        return rc;
    }

    // rc = sbi_ipi_event_create(&ipi_ebi_suspend_ops);
    // if (rc < 0) {
    //     return rc;
    // }
    // ipi_ebi_suspend_event = rc;

    // rc = sbi_ipi_event_create(&ipi_ebi_resume_ops);
    // if (rc < 0) {
    //     return rc;
    // }
    // ipi_ebi_resume_event = rc;

    sbi_debug("enclaves init successfully!\n");

	return 0;
}


// old file contents

// #include <sbi/ebi/sm.h>
// #include <sbi/ebi/ipi.h>
// #include <sbi/ebi/memutil.h>
// #include <sbi/ebi/pmp.h>
// #include <sbi/riscv_asm.h>
// #include <sbi/riscv_encoding.h>
// #include <sbi/riscv_io.h>
// #include <sbi/riscv_locks.h>
// #include <sbi/sbi_ecall.h>
// #include <sbi/sbi_hartmask.h>
// #include <sbi/sbi_string.h>
// #include <sbi/sbi_unpriv.h>
// #include <memory/page_table.h>

// #define HOSTOS_CTX (&hostos_ctx[current_hartid()])
// #define USR_ARG_SIZE 0x400UL

// enclave_ctx_t enclaves[NUM_ENCLAVE + 1];
// hostos_ctx_t hostos_ctx[SBI_HARTMASK_MAX_BITS];
// int enclave_on_core[NUM_CORES];
// spinlock_t enclave_lock, core_lock;

// extern char _base_start, _base_end;

// enclave_status_t get_enclave_status(uint64_t eid)
// {
// 	enclave_ctx_t *ectx = &enclaves[eid];
// 	return ectx->status;
// }

// //TODO(Mingde) ask you to rewrite it
// static void init_enclave_context(enclave_ctx_t *ectx)
// {
//     // these three sentences seem to be optimized
//     uintptr_t new_mstatus = csr_read(CSR_MSTATUS) & ~(MSTATUS_MPP | MSTATUS_SIE | MSTATUS_SPIE);
//     new_mstatus |= MSTATUS_MPP & (MSTATUS_MPP >> 1);
//     new_mstatus |= MSTATUS_SIE;
//     // channel can be established before init
//     message_channel_t rx_channel = ectx->rx_channel, tx_channel = ectx->tx_channel;
//     sbi_memset(ectx, 0, sizeof(enclave_ctx_t));
//     ectx->rx_channel = rx_channel;
//     ectx->tx_channel = tx_channel;
//     ectx->ctx_csr.mstatus = new_mstatus;
//     ectx->ctx_csr.sstatus = csr_read(CSR_SSTATUS) & ~(SSTATUS_SIE);
// }

// static void save_csr_context(csr_ctx_t* ctx, struct sbi_trap_regs* regs)
// {
//     ctx->satp = csr_read(CSR_SATP);
//     ctx->mepc = csr_read(CSR_MEPC) + 4;
//     ctx->mstatus = regs->mstatus;
//     // ctx->mideleg  = csr_read(CSR_MIDELEG);
//     ctx->sie = csr_read(CSR_SIE);
//     ctx->stvec = csr_read(CSR_STVEC);
//     ctx->sstatus = csr_read(CSR_SSTATUS);
//     ctx->sscratch = csr_read(CSR_SSCRATCH);
//     ctx->sepc = csr_read(CSR_SEPC);
// }

// static void restore_csr_context(csr_ctx_t* ctx, struct sbi_trap_regs* regs)
// {
//     csr_write(CSR_SATP, ctx->satp);
//     flush_tlb();

//     // csr_write(CSR_MIDELEG, ctx->mideleg);
//     csr_write(CSR_SIE, ctx->sie);
//     csr_write(CSR_STVEC, ctx->stvec);
//     csr_write(CSR_SSTATUS, ctx->sstatus);
//     csr_write(CSR_SSCRATCH, ctx->sscratch);
//     csr_write(CSR_SEPC, ctx->sepc);

//     regs->mepc = ctx->mepc - 4;
//     regs->mstatus = ctx->mstatus;
// }

// static void save_umode_context(uintptr_t* usr_ctx, struct sbi_trap_regs* regs)
// {
//     sbi_memcpy(usr_ctx, regs, EAPP_CTX_SIZE);
// }

// static void restore_umode_context(uintptr_t* usr_ctx,
//     struct sbi_trap_regs* regs)
// {
//     sbi_memcpy(regs, usr_ctx, EAPP_CTX_SIZE);
// }

// static void load_usr_args(enclave_ctx_t* ectx, uintptr_t argc, uintptr_t* host_argv)
// {
//     static unsigned char args_buf[USR_ARG_SIZE];
//     struct sbi_trap_info _;
//     uintptr_t* tmp_argv = (uintptr_t*)args_buf;
//     unsigned char* pos = (unsigned char*)(tmp_argv + argc + 1);
//     unsigned char* usr_arg;
//     uintptr_t i, usr_sp = ectx->usr_ctx[CTX_INDEX_a3], usr_sp_pa = ectx->usr_ctx[CTX_INDEX_a4];
//     size_t arg_len;

//     for (i = 0; i < argc; ++i) {
//         tmp_argv[i] = pos - args_buf;
//         sbi_debug("args_buf[%lu] = %p\n", i, (void*)tmp_argv[i]);
//         usr_arg = (unsigned char*)sbi_load_ulong(host_argv + i, &_);
//         do {
//             *pos = sbi_load_u8(usr_arg, &_);
//             ++pos;
//             ++usr_arg;
//         } while (*(pos - 1) != '\0');
//     }
//     tmp_argv[argc] = 0;

//     arg_len = pos - args_buf;
//     usr_sp -= arg_len;
//     usr_sp_pa -= arg_len;
//     args_buf[arg_len] = '\0';
//     sbi_debug("usr_sp = %p\n", (void*)usr_sp);
//     for (i = 0; i < argc; ++i) {
//         tmp_argv[i] += usr_sp;
//         sbi_debug("args_buf[%lu] = %p\n", i, (void*)tmp_argv[i]);
//     }
//     // sbi_memcpy((void*)usr_sp_pa, args_buf, arg_len + 1);
//     ectx->usr_ctx[CTX_INDEX_a0] = argc;
//     ectx->usr_ctx[CTX_INDEX_a1] = usr_sp; // va to argv
//     ectx->usr_ctx[CTX_INDEX_a3] = usr_sp;
// }

// // static void enclave_mem_free(enclave_ctx_t* ectx)
// // {
// //     int eid = ectx->id;
// //     int i;

// //     // ectx->lmap_offset_addr      = 0;
// //     // ectx->pt_root_addr     = 0;
// //     // ectx->inverse_map_addr = 0;
// //     free_section_for_enclave(eid);

// //     for (i = 0; i < PMP_REGION_MAX; i++) {
// //         // ectx->pmp_reg[i].used = 0;
// //         //TODO(free PMP configurations...)
// //     }

// //     sbi_debug("Freed enclave %d\n", eid);
// // }

// static size_t init_enclave(size_t mem_size)
// {
//     size_t enclave_id = -1, i;
//     enclave_ctx_t* ectx = NULL;
//     spin_lock(&enclave_lock);
//     for (i = 1; i <= NUM_ENCLAVE; ++i) {
//         if (enclaves[i].status == ENC_FREE) {
//             enclave_id = i;
//             break;
//         }
//     }
//     if (enclave_id < 1) {
//         sbi_error("No available enclaves!\n");
//         spin_unlock(&enclave_lock);
//         return EBI_ERROR;
//     }
//     ectx = &enclaves[enclave_id];
//     init_enclave_context(ectx);
//     ectx->id = enclave_id;
//     ectx->status = ENC_LOAD;
//     sbi_debug("Created enclave with ID=%lx\n", ectx->id);
//     sbi_debug("ectx->mem_regions[0].cnt = %d\n", ectx->mem_regions[0].cnt);

//     // Allocate initial memory
//     // ectx->start_pa = 0;
//     ectx->start_pa = alloc_partitions_for_enclave(
//         ectx, 0xC0000000,
//         PARTITION_UP(mem_size + EPAGE_SIZE) >> PARTITION_SHIFT);
//     sbi_debug("Start PA = 0x%lx\n", ectx->start_pa);

//     // ectx->ctx_csr.mepc = ectx->start_pa;
//     if (!ectx->start_pa) {
//         sbi_error("Failed to allocate section for enclave #0x%lx\n",
//             ectx->id);
//         ectx->status = ENC_FREE;
//         spin_unlock(&enclave_lock);
//         return EBI_ERROR;
//     }
//     spin_unlock(&enclave_lock);
//     return enclave_id;
// }

// int init_sm(void)
// {
//     size_t i;
//     int rc;

//     for (i = 1; i <= NUM_ENCLAVE; ++i)
//         enclaves[i].status = ENC_FREE;
//     SPIN_LOCK_INIT(&enclave_lock);
//     SPIN_LOCK_INIT(&core_lock);

//     init_memory_pool();

//     rc = sbi_ecall_register_extension(&ecall_ebi);
//     if (rc) {
//         return rc;
//     }

//     rc = sbi_ipi_event_create(&ipi_ebi_suspend_ops);
//     if (rc < 0) {
//         return rc;
//     }
//     ipi_ebi_suspend_event = rc;
//     rc = sbi_ipi_event_create(&ipi_ebi_resume_ops);
//     if (rc < 0) {
//         return rc;
//     }
//     ipi_ebi_resume_event = rc;

//     sbi_debug("enclaves init successfully!\n");
//     return 0;
// }

// /*
//  * Memory layout and enclave context (partial):
//  *
//  *                     -----------------  HIGH ADDR
//  *                     ^ < user payload >
//  *                     | EUSR_MEM_SIZE
//  *                     v
//  * ectx->eapp_start => -----------------
//  *                     ^ < driver list >
//  *                     | `drv_size' == DRV_MAX * sizeof(drv_addr_t)
//  *                     v
//  * ectx->drv_list ===> -----------------
//  *                     ^ < drivers (optional) >
//  *                     |
//  *                     v
//  *                     -----------------
//  *                     ^ < base module >
//  *                     | PAGE_UP(&_base_end - &_base_start)
//  *                     v
//  * ectx->pa_start ===> -----------------  LOW ADDR
//  *
//  */
// // uintptr_t create_enclave(struct sbi_trap_regs* regs)
// // {
// //     uintptr_t payload_addr = regs->a0;
// //     size_t payload_size = regs->a1;
// //     enclave_ctx_t* ectx = NULL;
// //     uintptr_t enclave_id = 0;
// //     uint32_t hart_id = current_hartid();

// //     // uintptr_t pa_start;

// //     uintptr_t base_start_addr, base_end_addr;
// //     uintptr_t enclave_base_addr;
// //     size_t base_size; //, drv_size;

// //     // Check payload size
// //     sbi_debug("User payload @0x%lx\n", payload_addr);

// //     base_start_addr = (uintptr_t)&_base_start;
// //     base_end_addr = (uintptr_t)&_base_end;
// //     base_size = base_end_addr - base_start_addr;

// //     if ((enclave_id = init_enclave(PARTITION_UP(base_size) + PARTITION_UP(payload_size))) == EBI_ERROR) {
// //         return regs->a0 = EBI_ERROR;
// //     }
// //     ectx = &enclaves[enclave_id];
// //     regs->a0 = enclave_id;

// //     // Copy base moudles (M^3)
// //     enclave_base_addr = ectx->start_pa;
// //     sbi_memcpy((void*)enclave_base_addr, (void*)base_start_addr,
// //         base_size);
// //     ectx->eapp_start = ectx->start_pa + PARTITION_UP(base_size);
// //     // Copy drivers
// //     // TODO(how to integrate with drivers?)
// //     // NOTE: remember to update extx->eapp_start

// //     // Copy payload,
// //     if (copy_from_user(ectx->eapp_start, payload_addr, payload_size)) {
// //         return regs->a0 = EBI_ERROR;
// //     }
// //     ectx->eapp_size = payload_size;

// //     if (ectx->status != ENC_LOAD) {
// //         sbi_error("init page failed,  eid = %lx\n", enclave_id);
// //         // sbi_error("ectx->status = %d, HOSTOS_CTX->status = %d\n",
// //         // 	  ectx->status, HOSTOS_CTX->status);
// //         return regs->a0 = EBI_ERROR;
// //     }

// //     ectx->ctx_csr.mepc = ectx->start_pa;
// //     sbi_debug("Entering enclave #0x%lx\n", enclave_id);
// //     sbi_debug("start_pa: %lx, eapp_start: %lx, regions[0]={pn:%d, cnt:%d}\n", ectx->start_pa, ectx->eapp_start, ectx->mem_regions[0].pn, ectx->mem_regions[0].cnt);

// //     // Copy user parameters
// //     // memcpy_from_user(ectx->user_param, regs->a2, regs->a1);
// //     // sbi_debug("mepc=0x%lx\n", mepc);

// //     // TODO(Configure PMP, save context)
// //     pmp_switch(ectx);
// //     save_umode_context(HOSTOS_CTX->usr_ctx, regs);
// //     save_csr_context(&HOSTOS_CTX->ctx_csr, regs);
// //     restore_csr_context(&ectx->ctx_csr, regs);
// //     flush_tlb();

// //     // sbi_debug(">>> host ctx:\n");
// //     // dump_csr_context(HOSTOS_CTX);
// //     // sbi_debug(">>> enclave ctx:\n");
// //     // dump_csr_context(ectx);

// //     // #ifdef EBI_DEBUG
// //     // 	uintptr_t mepc_pa =
// //     // 		get_pa((pte_t *)((HOSTOS_CTX->ns_satp & 0xFFFFFFFFFFF) << 12),
// //     // 		       HOSTOS_CTX->ns_mepc);
// //     // 	sbi_debug("MEPC: va=%lx, pa=%lx\n", HOSTOS_CTX->ns_mepc, mepc_pa);
// //     // 	debug_memdump(mepc_pa, 32);
// //     // #endif

// //     // Assign the enclave to a core
// //     // spin_lock(&core_lock);
// //     enclave_on_core[hart_id] = enclave_id;
// //     // spin_unlock(&core_lock);

// //     base_start_addr = (uintptr_t)&_base_start;
// //     base_end_addr = (uintptr_t)&_base_end;
// //     base_size = base_end_addr - base_start_addr;

// //     regs->a5 = regs->a1; // a5: argc
// //     regs->a6 = regs->a2; // a6: argv
// //     // regs->a0 = ectx->start_pa;
// //     // regs->a1 = enclave_id; // a1: id
// //     // regs->a2 = ectx->eapp_start; // a2: mem_start
// //     // regs->a3 = ectx->eapp_size; // a3: usr_size
// //     // regs->a4 = ectx->start_pa + PAGE_UP(base_size); // a4: drv_list, TODO(currently is NULL)
// //     regs->a0 = enclave_id;
// //     regs->a1 = ectx->start_pa;
// //     regs->a2 = base_size;
// //     regs->a3 = ectx->eapp_start;
// //     regs->a4 = ectx->eapp_size;

// //     // argc and argv may be unused

// //     // Switch runtime status
// //     spin_lock(&enclave_lock);
// //     // HOSTOS_CTX->status = ENC_IDLE;
// //     ectx->status = ENC_RUN;
// //     spin_unlock(&enclave_lock);
// //     return enclave_id;
// // }

// inline uintptr_t enter_enclave(struct sbi_trap_regs* regs)
// {
//     // TODO(to check if eid is regs->a1)
//     uintptr_t eid = regs->a0;
//     uintptr_t argc = regs->a1, argv = regs->a2;
//     sbi_debug("argc=%lu, argv=%p\n", argc, (void*)argv);
//     enclave_ctx_t* ectx = &enclaves[eid];
//     // sbi_debug("enter_enclave: regs->a0 (id)= %lu, mepc=0x%lx [0x%lx] \n", regs->a0, enclaves[regs->a0].ctx_csr.mepc, get_pa((pte_t*)pt_root, enclaves[regs->a0].ctx_csr.mepc));
//     load_usr_args(ectx, argc, (uintptr_t*)argv);
//     resume_enclave(regs->a0, regs);
//     sbi_debug("a0 = %lu\n", eid);
//     return eid;
// }

// uintptr_t exit_enclave(struct sbi_trap_regs* regs)
// {
//     uintptr_t ret_val = regs->a1;
//     uint32_t hart_id = current_hartid();
//     uintptr_t id = enclave_on_core[hart_id];

//     sbi_debug("enclave 0x%lx exited\n", id);

//     spin_lock(&enclave_lock);
//     // TODO(deep copy )
//     //  enclave_ctx_t* ectx = &enclaves[id];
//     region_t regions_to_free[PMP_REGION_MAX];
//     sbi_memcpy(&regions_to_free, &enclaves[id].mem_regions,
//         sizeof(regions_to_free));
//     if (enclaves[id].status != ENC_RUN) {
//         sbi_error("Invalid runtime state! eid = %lx\n", id);
//         spin_unlock(&enclave_lock);
//         return EBI_ERROR;
//     }

//     enclaves[id].status = ENC_FREE;
//     // HOSTOS_CTX->status  = ENC_RUN;
//     spin_unlock(&enclave_lock);

//     sbi_debug("Exiting encalve #0x%lx\n", id);

//     // Free encalve memory, clean registers
//     // enclave_mem_free(regions_to_free); // change implementation
//     free_regions(regions_to_free, PMP_REGION_MAX);
//     free_enclave_memory(&enclaves[id]);

//     sbi_debug("Restoring context\n");
//     // spin_lock(&core_lock);
//     enclave_on_core[hart_id] = 0;
//     // spin_unlock(&core_lock);

//     // TODO(Linux still needs PMP to prevent access)
//     pmp_switch(NULL);
//     restore_umode_context(HOSTOS_CTX->usr_ctx, regs);
//     restore_csr_context(&HOSTOS_CTX->ctx_csr, regs);

//     // #ifdef EBI_DEBUG
//     //     mtvec = csr_read(CSR_MTVEC);
//     //     sbi_debug("After: mtvec=%lx\n", mtvec);
//     //     uintptr_t satp = csr_read(CSR_SATP);
//     //     uintptr_t mepc_pa = get_pa((pte_t*)((satp & 0xFFFFFFFFFFF) << 12), HOSTOS_CTX->ctx_csr.mepc);
//     //     sbi_debug("MEPC: va=%lx, pa=%lx\n", HOSTOS_CTX->ctx_csr.mepc, mepc_pa);
//     //     debug_memdump(mepc_pa, 32);
//     // #endif

//     // dump_csr_context(HOSTOS_CTX);

//     // #ifdef EBI_DEBUG
//     //     mtvec = csr_read(CSR_MTVEC);
//     //     sbi_debug("After: mtvec=%lx\n", mtvec);
//     // #endif

//     // Set return value, switch runtime status
//     regs->a0 = ret_val;

//     return EBI_OK;
// }

// // TODO Below not tested!

// uintptr_t suspend_enclave(uintptr_t eid, struct sbi_trap_regs* regs)
// {
//     enclave_ctx_t* ectx = &enclaves[eid];
//     uint32_t hartid = current_hartid();
//     sbi_debug("suspend enclave: %ld, mepc=0x%lx, satp=0x%lx\n", eid, regs->mepc, csr_read(satp));
//     if (ectx->status != ENC_RUN) {
//         sbi_error("Suspend error\n");
//         return EBI_ERROR;
//     }

//     enclave_on_core[hartid] = 0;
//     save_umode_context(ectx->usr_ctx, regs);
//     save_csr_context(&ectx->ctx_csr, regs);

//     pmp_switch(NULL);

//     restore_csr_context(&HOSTOS_CTX->ctx_csr, regs);
//     restore_umode_context(HOSTOS_CTX->usr_ctx, regs);

//     // csr_write(CSR_SATP, 0);
//     ectx->status = ENC_IDLE;
//     // regs->a0 = eid;

//     flush_tlb();
//     return eid;
// }

// uintptr_t resume_enclave(uintptr_t eid, struct sbi_trap_regs* regs)
// {
//     enclave_ctx_t* ectx = &enclaves[eid];
//     uint32_t hartid = current_hartid();
//     if (ectx->status != ENC_IDLE && ectx->status != ENC_HALT_BY_SM) {
//         sbi_error("Resume %lx error: status=%d\n", eid, ectx->status);
//         // while(1);
//         return EBI_ERROR;
//     }
//     if (ectx->status != ENC_HALT_BY_SM && enclave_on_core[hartid] != 0) {
//         sbi_error("Current hart already occupied!\n");
//         return EBI_ERROR;
//     }
//     enclave_on_core[hartid] = eid;

//     save_umode_context(HOSTOS_CTX->usr_ctx, regs);
//     save_csr_context(&HOSTOS_CTX->ctx_csr, regs);

//     pmp_switch(ectx);
//     restore_csr_context(&ectx->ctx_csr, regs);
//     restore_umode_context(ectx->usr_ctx, regs);

//     sbi_debug("resume enclave %lu, mepc=0x%lx\n", eid, regs->mepc);

//     ectx->status = ENC_RUN;
//     return eid;
// }

// // Message

// int ebi_listen_message(
// 	enclave_ctx_t *ectx,
// 	u64 sender_eid,
// 	vaddr_t rx_vaddr,
// 	usize len
// )
// {
// 	int ret = 0;
//     paddr_t rx_paddr;
//     u64 satp = csr_read(CSR_SATP);
//     pte_t *page_table_root;

//     if (satp == 0) {
//         sbi_error("Message can only be copied when MMU is on\n");
//         while (1);
//     }
//     page_table_root = (pte_t *)((satp << 20) >> 8);
//     rx_paddr = get_pa(page_table_root, rx_vaddr);

// 	if (ectx->id == HOST_EID) { // host listen
// 		enclave_ctx_t *sender_ectx = eid_to_ectx(sender_eid);
// 		ret = init_message_channel(
// 			&sender_ectx->tx_channel, sender_eid, 
// 			HOST_EID, rx_paddr, len
// 		);
// 	} else { // enclave listen, ignore sender_eid
// 		ret = init_message_channel(
// 			&ectx->rx_channel, HOST_EID,
// 			ectx->id, rx_paddr, len
// 		);
// 	}
// 	return ret;
// }

// int ebi_send_message(
//     enclave_ctx_t *ectx,
//     u64 receiver_eid,
//     vaddr_t tx_vaddr,
//     usize len
// )
// {
// 	int ret = 0;

// 	if (ectx->id == HOST_EID) { // host send
// 		enclave_ctx_t *receiver_ectx = eid_to_ectx(receiver_eid);
// 		ret = finish_channel(&receiver_ectx->rx_channel, tx_vaddr, len);
// 	} else { // enclave send, ignore receiver_eid
// 		ret = finish_channel(&ectx->tx_channel, tx_vaddr, len);
// 	}
// 	return ret;
// }

// int ebi_stop_listen(enclave_ctx_t *ectx, u64 sender_eid)
// {
// 	if (ectx->id == HOST_EID) {
// 		enclave_ctx_t *sender_ectx = eid_to_ectx(sender_eid);
// 		clear_channel(&sender_ectx->tx_channel);
// 	} else {
// 		clear_channel(&ectx->rx_channel);
// 	}
// 	return 0;
// }

// void panic(const char *panic_message)
// {
//     sbi_error("%s", panic_message);
//     while (1);
// }