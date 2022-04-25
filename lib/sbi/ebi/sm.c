#include <sbi/ebi/ipi.h>
#include <sbi/ebi/iomngr.h>
#include <sbi/ebi/memutil.h>
#include <sbi/ebi/pmp.h>
#include <sbi/ebi/sm.h>
#include <sbi/ebi/device.h>
#include <sbi/riscv_encoding.h>
#include <sbi/riscv_io.h>
#include <sbi/riscv_locks.h>
#include <sbi/sbi_ecall.h>
#include <sbi/sbi_string.h>
#include <sbi/sbi_unpriv.h>
#include <types.h>
#include <util/gnu_attribute.h>
#include <util/register.h>

#define USR_ARG_SIZE PAGE_SIZE

static enclave_t enclaves[NUM_ENCLAVE + 1];
static context_t hostos_ctx[NUM_CORES];
static uint64_t enclave_on_core[NUM_CORES];
static atomic_t num_initializing;
static spinlock_t enclave_lock;

extern char _base_start, _base_end;

#ifdef EBI_DEBUG
#define MASK_L0 0x1ff000
#define MASK_L1 0x3fe00000
#define MASK_L2 0x7fc0000000
// deprecated, to be replaced
paddr_t get_pa(pte_t* root, vaddr_t va)
{
    ulong l[] = { (va & MASK_L2) >> 30, (va & MASK_L1) >> 21,
        (va & MASK_L0) >> 12 };
    pte_t tmp_entry;
    ulong tmp;
    int i = 0;
    while (1) {
        tmp_entry = root[l[i]];
        if (!tmp_entry.v) {
            // sbi_error("Invalid\n");
            return 0;
        }
        if ((tmp_entry.r | tmp_entry.w | tmp_entry.x)) {
            break;
        }
        tmp = tmp_entry.ppn << 12;
        root = (pte_t*)(tmp);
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

inline enclave_t* get_enclave_by_eid(uint64_t eid)
{
    return &enclaves[eid];
}

inline uint64_t get_eid_for_hart(uint64_t hartid)
{
    return enclave_on_core[hartid];
}

inline void set_eid_for_hart(uint64_t hartid, uint64_t eid)
{
    enclave_on_core[hartid] = eid;
}

inline context_t* get_current_hart_host_ctx(void)
{
    return &hostos_ctx[current_hartid()];
}

inline enclave_status_t get_enclave_status(uint64_t eid)
{
    enclave_t* enc = &enclaves[eid];
    return enc->status;
}

inline void wait_for_init_enclaves(enclave_t* enc)
{
    while (atomic_read(&num_initializing) != (enc->status == ENC_LOAD)) { }
}

static void init_enclave_context(enclave_t* enc)
{
    // these three sentences seem to be optimized
    uintptr_t new_mstatus = csr_read(CSR_MSTATUS) & ~(MSTATUS_MPP | MSTATUS_SIE | MSTATUS_SPIE);
    new_mstatus |= MSTATUS_MPP & (MSTATUS_MPP >> 1);
    new_mstatus |= MSTATUS_SIE;
    // channel can be established before init
    message_channel_t rx_channel = enc->rx_channel, tx_channel = enc->tx_channel;
    sbi_memset(enc, 0, sizeof(enclave_t));
    enc->rx_channel = rx_channel;
    enc->tx_channel = tx_channel;
    enc->ctx.mstatus = new_mstatus;
    enc->ctx.sstatus = csr_read(CSR_SSTATUS) & ~(SSTATUS_SIE);
}

static void save_context(context_t* ctx, struct sbi_trap_regs* regs)
{
    sbi_memcpy(ctx->usr_reg, regs, EAPP_CTX_SIZE);

    ctx->satp = csr_read(CSR_SATP);
    // ctx->mepc = csr_read(CSR_MEPC) + 4;
    ctx->mepc = regs->mepc;
    ctx->mstatus = regs->mstatus;
    // ctx->mideleg  = csr_read(CSR_MIDELEG);
    ctx->sie = csr_read(CSR_SIE);
    ctx->stvec = csr_read(CSR_STVEC);
    ctx->sstatus = csr_read(CSR_SSTATUS);
    ctx->sscratch = csr_read(CSR_SSCRATCH);
    ctx->sepc = csr_read(CSR_SEPC);
}

static void restore_context(context_t* ctx, struct sbi_trap_regs* regs)
{
    csr_write(CSR_SATP, ctx->satp);
    flush_tlb();

    // csr_write(CSR_MIDELEG, ctx->mideleg);
    csr_write(CSR_SIE, ctx->sie);
    csr_write(CSR_STVEC, ctx->stvec);
    csr_write(CSR_SSTATUS, ctx->sstatus);
    csr_write(CSR_SSCRATCH, ctx->sscratch);
    csr_write(CSR_SEPC, ctx->sepc);

    // regs->mepc = ctx->mepc - 4;
    regs->mepc = ctx->mepc;
    regs->mstatus = ctx->mstatus;

    sbi_memcpy(regs, ctx->usr_reg, EAPP_CTX_SIZE);
}

static void load_usr_args(enclave_t* enc, ulong argc,
    ulong* host_argv)
{
    static unsigned char args_buf[USR_ARG_SIZE];
    struct sbi_trap_info _;
    ulong* tmp_argv = (ulong*)args_buf;
    unsigned char* pos = (unsigned char*)(tmp_argv + argc + 1);
    unsigned char* usr_arg;
    ulong i;
    vaddr_t usr_sp = enc->ctx.usr_reg[CTX_INDEX_a3];
    paddr_t usr_sp_pa = enc->ctx.usr_reg[CTX_INDEX_a4];
    size_t arg_len;

    for (i = 0; i < argc; ++i) {
        tmp_argv[i] = pos - args_buf;
        sbi_debug("args_buf[%lu] = %p\n", i, (void*)tmp_argv[i]);
        usr_arg = (unsigned char*)sbi_load_ulong(host_argv + i, &_);
        do {
            *pos = sbi_load_u8(usr_arg, &_);
            ++pos;
            ++usr_arg;
        } while (*(pos - 1) != '\0');
    }
    tmp_argv[argc] = 0;

    arg_len = pos - args_buf;
    usr_sp -= arg_len;
    usr_sp_pa -= arg_len;
    args_buf[arg_len] = '\0';
    sbi_debug("usr_sp = %p\n", (void*)usr_sp);
    for (i = 0; i < argc; ++i) {
        tmp_argv[i] += usr_sp;
        sbi_debug("args_buf[%lu] = %p\n", i, (void*)tmp_argv[i]);
    }
    // sbi_memcpy((void*)usr_sp_pa, args_buf, arg_len + 1);
    enc->ctx.usr_reg[CTX_INDEX_a0] = argc;
    enc->ctx.usr_reg[CTX_INDEX_a1] = usr_sp; // va to argv
    enc->ctx.usr_reg[CTX_INDEX_a3] = usr_sp;
}

static uint64_t init_enclave(size_t mem_size)
{
    uint64_t enclave_id = -1, i;
    enclave_t* enc = NULL;
    spin_lock(&enclave_lock);
    for (i = 1; i <= NUM_ENCLAVE; ++i) {
        sbi_DEBUG("[%lu] %d\n", i, enclaves[i].status);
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
    enc = &enclaves[enclave_id];
    init_enclave_context(enc);
    enc->id = enclave_id;
    enc->status = ENC_LOAD;
    SBI_INIT_LIST_HEAD(&enc->entry);
    sbi_debug("Created enclave with ID=%lx\n", enc->id);
    sbi_debug("enc->mem_regions[0].cnt = %d\n", enc->mem_regions[0].cnt);

    // Allocate initial memory
    // enc->start_pa = 0;
    enc->start_pa = alloc_partitions_for_enclave(
        enc, 0xC0000000,
        PARTITION_UP(mem_size + PAGE_SIZE) >> PARTITION_SHIFT);
    sbi_debug("Start PA = 0x%lx\n", enc->start_pa);

    // enc->ctx_csr.mepc = enc->start_pa;
    if (!enc->start_pa) {
        sbi_error("Failed to allocate section for enclave #0x%lx\n",
            enc->id);
        enc->status = ENC_FREE;
        spin_unlock(&enclave_lock);
        return EBI_ERROR;
    }
    spin_unlock(&enclave_lock);
    return enclave_id;
}

int init_sm(void)
{
    uint64_t i;
    int rc;

    for (i = 1; i <= NUM_ENCLAVE; ++i)
        enclaves[i].status = ENC_FREE;
    SPIN_LOCK_INIT(&enclave_lock);
    // SPIN_LOCK_INIT(&share_module_lock);
    // SPIN_LOCK_INIT(&nonshare_module_lock);

    init_memory_pool();

    rc = sbi_ecall_register_extension(&ecall_ebi);
    if (rc) {
        return rc;
    }

    rc = sbi_ipi_event_create(&ipi_ebi_suspend_ops);
    if (rc < 0) {
        return rc;
    }
    ipi_ebi_suspend_event = rc;
    rc = sbi_ipi_event_create(&ipi_ebi_resume_ops);
    if (rc < 0) {
        return rc;
    }
    ipi_ebi_resume_event = rc;

    device_init();
    scheduler_init();

    // extra_module_init();
    ATOMIC_INIT(&num_initializing, 0);

    sbi_debug("enclaves init successfully!\n");
    return 0;
}

/*
 * Memory layout and enclave context (partial):
 *
 *                     -----------------  HIGH ADDR
 *                     ^ < user payload >
 *                     | enc->eapp_size
 *                     v
 * enc->eapp_start => -----------------  LOW ADDR
 *                     /////////////////
 *                     -----------------  HIGH ADDR
 *                     ^ < base module >
 *                     | PAGE_UP(&_base_end - &_base_start)
 *                     v
 * enc->start_pa ===> -----------------  LOW ADDR
 *
 */
int create_enclave(struct sbi_trap_regs* regs)
{
    paddr_t payload_addr = regs->a0;
    size_t payload_size = regs->a1;
    enclave_t* enc = NULL;
    uint64_t enclave_id = 0;
    uint64_t hart_id = current_hartid();

    paddr_t base_start_addr, base_end_addr;
    paddr_t enclave_base_addr;
    size_t base_size;

    // Check payload size
    sbi_debug("User payload @0x%lx\n", payload_addr);

    base_start_addr = (uintptr_t)&_base_start;
    base_end_addr = (uintptr_t)&_base_end;
    base_size = base_end_addr - base_start_addr;

    if ((enclave_id = init_enclave(PARTITION_UP(base_size) + PARTITION_UP(payload_size))) == EBI_ERROR) {
        regs->a0 = EBI_ERROR;
        goto ret;
    }
    enc = &enclaves[enclave_id];
    regs->a0 = enclave_id;

    // Copy base moudles (M^3)
    enclave_base_addr = enc->start_pa;
    sbi_memcpy((void*)enclave_base_addr, (void*)base_start_addr,
        base_size);
    enc->eapp_start = enc->start_pa + PARTITION_UP(base_size);
    // Copy drivers
    // TODO(how to integrate with drivers?)
    // NOTE: remember to update extx->eapp_start

    // Copy payload,
    if (copy_from_user(enc->eapp_start, payload_addr, payload_size)) {
        regs->a0 = EBI_ERROR;
        goto ret;
    }
    enc->eapp_size = payload_size;

    if (enc->status != ENC_LOAD) {
        sbi_error("init page failed,  eid = %lx\n", enclave_id);
        // sbi_error("enc->status = %d, current_hart_host_ctx()->status = %d\n",
        // 	  enc->status, current_hart_host_ctx()->status);
        regs->a0 = EBI_ERROR;
        goto ret;
    }

    enc->ctx.mepc = enc->start_pa;
    sbi_debug("Entering enclave #0x%lx\n", enclave_id);
    sbi_debug("start_pa: %lx, eapp_start: %lx, regions[0]={pn:%d, cnt:%d}\n", enc->start_pa, enc->eapp_start, enc->mem_regions[0].pn, enc->mem_regions[0].cnt);

    // Copy user parameters
    // memcpy_from_user(enc->user_param, regs->a2, regs->a1);
    // sbi_debug("mepc=0x%lx\n", mepc);

    pmp_switch(enc);
    save_context(get_current_hart_host_ctx(), regs);
    restore_context(&enc->ctx, regs);
    flush_tlb();

    // sbi_debug(">>> host ctx:\n");
    // dump_csr_context(current_hart_host_ctx());
    // sbi_debug(">>> enclave ctx:\n");
    // dump_csr_context(enc);

    // #ifdef EBI_DEBUG
    // 	uintptr_t mepc_pa =
    // 		get_pa((pte_t *)((current_hart_host_ctx()->ns_satp & 0xFFFFFFFFFFF) << 12),
    // 		       current_hart_host_ctx()->ns_mepc);
    // 	sbi_debug("MEPC: va=%lx, pa=%lx\n", current_hart_host_ctx()->ns_mepc, mepc_pa);
    // 	debug_memdump(mepc_pa, 32);
    // #endif

    // Assign the enclave to a core
    enclave_on_core[hart_id] = enclave_id;
    enc->hartid = hart_id;

    base_start_addr = (uintptr_t)&_base_start;
    base_end_addr = (uintptr_t)&_base_end;
    base_size = base_end_addr - base_start_addr;

    regs->a5 = regs->a1; // a5: argc
    regs->a6 = regs->a2; // a6: argv
    // regs->a0 = enc->start_pa;
    // regs->a1 = enclave_id; // a1: id
    // regs->a2 = enc->eapp_start; // a2: mem_start
    // regs->a3 = enc->eapp_size; // a3: usr_size
    // regs->a4 = enc->start_pa + PAGE_UP(base_size); // a4: drv_list, TODO(currently is NULL)
    regs->a0 = enclave_id;
    regs->a1 = enc->start_pa;
    regs->a2 = base_size;
    regs->a3 = enc->eapp_start;
    regs->a4 = enc->eapp_size;

    // argc and argv may be unused

    // Switch runtime status
    spin_lock(&enclave_lock);
    // current_hart_host_ctx()->status = ENC_IDLE;
    enc->status = ENC_RUN;
    spin_unlock(&enclave_lock);

ret:
    return 0;
}

inline int enter_enclave(struct sbi_trap_regs* regs)
{
    // TODO(to check if eid is regs->a1)
    uint64_t eid = regs->a0;
    ulong argc = regs->a1;
    ulong* argv = (ulong*)regs->a2;
    sbi_debug("argc=%lu, argv=%p\n", argc, argv);
    enclave_t* enc = &enclaves[eid];
    load_usr_args(enc, argc, (uintptr_t*)argv);
    resume_enclave(regs->a0, regs);
    sbi_DEBUG("a0 = %lu\n", eid);
    return 0;
}

int exit_enclave(struct sbi_trap_regs* regs)
{
    uintptr_t ret_val = regs->a1;
    uint32_t hart_id = current_hartid();
    uintptr_t id = enclave_on_core[hart_id];

    sbi_DEBUG("Exit enclave %lu: hart#%u\n", id, hart_id);
    region_t regions_to_free[PMP_REGION_MAX];
    sbi_memcpy(&regions_to_free, &enclaves[id].mem_regions, sizeof(regions_to_free));
    spin_lock(&enclave_lock);
    if (enclaves[id].status != ENC_RUN) {
        sbi_error("Invalid runtime state! eid = %lx\n", id);
        spin_unlock(&enclave_lock);
        goto ret;
    }

    enclaves[id].status = ENC_FREE;
    if (enclaves[id].avail_device) {
        sbi_debug("avail_device@%p, holder=%lu\n", enclaves[id].avail_device, enclaves[id].avail_device->holder);
        enclave_t* enc;
        sbi_list_for_each_entry(enc, &enclaves[id].avail_device->waiting_list, entry)
        {
            sbi_debug("<%lu\n>", enc->id);
        }
        enclaves[id].avail_device->holder = 0;
        enclaves[id].avail_device = NULL;
    }
    sbi_list_del_init(&enclaves[id].entry);
    spin_unlock(&enclave_lock);

#ifdef EBI_DEBUG
    if (ret_val != 0) {
        sbi_error("Abnormal exit! Enclave returning %lu\n", ret_val);
    }
#endif

    // Free encalve memory, clean registers
    // enclave_mem_free(regions_to_free); // change implementation
    free_regions(regions_to_free, PMP_REGION_MAX);
    free_enclave_memory(&enclaves[id]);

    sbi_debug("Restoring context\n");
    enclave_on_core[hart_id] = 0;

    // TODO(Linux still needs PMP to prevent access)
    pmp_switch(NULL);
    restore_context(get_current_hart_host_ctx(), regs);

    // #ifdef EBI_DEBUG
    //     mtvec = csr_read(CSR_MTVEC);
    //     sbi_debug("After: mtvec=%lx\n", mtvec);
    //     uintptr_t satp = csr_read(CSR_SATP);
    //     uintptr_t mepc_pa = get_pa((pte_t*)((satp & 0xFFFFFFFFFFF) << 12), current_hart_host_ctx()->ctx_csr.mepc);
    //     sbi_debug("MEPC: va=%lx, pa=%lx\n", current_hart_host_ctx()->ctx_csr.mepc, mepc_pa);
    //     debug_memdump(mepc_pa, 32);
    // #endif

    // dump_csr_context(current_hart_host_ctx());

    // #ifdef EBI_DEBUG
    //     mtvec = csr_read(CSR_MTVEC);
    //     sbi_debug("After: mtvec=%lx\n", mtvec);
    // #endif

    // Set return value, switch runtime status
    // regs->a0 = 0;

ret:
    sbi_DEBUG("exit enclave %lu done\n", id);
    return 0;
}

int suspend_enclave(uint64_t eid, struct sbi_trap_regs* regs)
{
    enclave_t* enc = &enclaves[eid];
    // uint64_t hartid = current_hartid();
    sbi_debug("suspend enclave: %lu, mepc=0x%lx, satp=0x%lx\n", eid, regs->mepc, csr_read(satp));
    if (enc->status != ENC_RUN) {
        sbi_error("Suspend error\n");
        return EBI_ERROR;
    }

    // enclave_on_core[hartid] = 0;
    save_context(&enc->ctx, regs);

    pmp_switch(NULL);

    restore_context(get_current_hart_host_ctx(), regs);

    // csr_write(CSR_SATP, 0);
    enc->status = ENC_IDLE;
    enc->ctx.usr_reg[CTX_INDEX_a0] = eid;

    flush_tlb();
    return 0;
}

int resume_enclave(uint64_t eid, struct sbi_trap_regs* regs)
{
    enclave_t* enc = &enclaves[eid];
    uint64_t hartid = current_hartid();
    if (enc->status != ENC_IDLE && enc->status != ENC_HALT_BY_SM) {
        sbi_error("Resume %lx error: status=%d\n", eid, enc->status);
        return EBI_ERROR;
    }
    if (enc->status != ENC_HALT_BY_SM && enclave_on_core[hartid] != eid) {
        sbi_error("Current hart already occupied!\n");
        return EBI_ERROR;
    }
    // enclave_on_core[hartid] = eid;

    save_context(get_current_hart_host_ctx(), regs);

    pmp_switch(enc);
    restore_context(&enc->ctx, regs);

    sbi_debug("resume enclave %lu, mepc=0x%lx\n", eid, regs->mepc);

    enc->status = ENC_RUN;
    return 0;
}

// Message

int ebi_listen_message(
    enclave_t* enc,
    u64 sender_eid,
    vaddr_t rx_vaddr,
    usize len)
{
    int ret = 0;
    paddr_t rx_paddr;
    u64 satp = csr_read(CSR_SATP);
    pte_t* page_table_root;

    if (satp == 0) {
        sbi_error("Message can only be copied when MMU is on\n");
        while (1)
            ;
    }
    page_table_root = (pte_t*)((satp << 20) >> 8);
    rx_paddr = get_pa(page_table_root, rx_vaddr);

    if (enc->id == HOST_EID) { // host listen
        enclave_t* sender_enc = get_enclave_by_eid(sender_eid);
        ret = init_message_channel(
            &sender_enc->tx_channel, sender_eid,
            HOST_EID, rx_paddr, len);
    } else { // enclave listen, ignore sender_eid
        ret = init_message_channel(
            &enc->rx_channel, HOST_EID,
            enc->id, rx_paddr, len);
    }
    return ret;
}

int ebi_send_message(
    enclave_t* enc,
    u64 receiver_eid,
    vaddr_t tx_vaddr,
    usize len)
{
    int ret = 0;

    if (enc->id == HOST_EID) { // host send
        enclave_t* receiver_enc = get_enclave_by_eid(receiver_eid);
        ret = finish_channel(&receiver_enc->rx_channel, tx_vaddr, len);
    } else { // enclave send, ignore receiver_eid
        ret = finish_channel(&enc->tx_channel, tx_vaddr, len);
    }
    return ret;
}

int ebi_stop_listen(enclave_t* enc, u64 sender_eid)
{
    if (enc->id == HOST_EID) {
        enclave_t* sender_enc = get_enclave_by_eid(sender_eid);
        clear_channel(&sender_enc->tx_channel);
    } else {
        clear_channel(&enc->rx_channel);
    }
    return 0;
}