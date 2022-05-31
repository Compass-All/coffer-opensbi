#include <enclave/eid.h>
#include <memory/memory.h>
#include <memory/page_table.h>
#include <sbi/ebi/ebi_debug.h>
#include <sbi/ebi/enclave.h>
#include <sbi/ebi/iomngr.h>
#include <sbi/ebi/ipi.h>
#include <sbi/ebi/pmp.h>
#include <sbi/ebi/tklock.h>
#include <sbi/riscv_atomic.h>
#include <sbi/riscv_locks.h>
#include <sbi/sbi_list.h>
#include <sbi/sbi_string.h>
#include <sbi/sbi_system.h>
#include <sbi/sbi_timer.h>
#include <types.h>
#include <util/gnu_attribute.h>

typedef struct {
    u64 id;

    paddr_t pa_start;
    size_t size;

    volatile u64 holder;
    atomic_t num_waiting;

    struct sbi_dlist entry;
    // struct sbi_dlist waiting_list;

    tklock_t lock;
} device_t;

static spinlock_t device_lock;
static SBI_LIST_HEAD(device_list);
static uint64_t device_num = 0;

static device_t* enc_holding_device[NUM_ENCLAVE + 1];

static struct sbi_dlist* get_device_list(void)
{
    spin_lock(&device_lock);
    return &device_list;
}

static void release_device_list(void)
{
    spin_unlock(&device_lock);
}

static void hold_device(u64 eid, device_t* d)
{
    atomic_add_return(&d->num_waiting, 1);
    tklock_fetch(&d->lock);
    atomic_sub_return(&d->num_waiting, 1);
    d->holder = eid;
    enc_holding_device[eid] = d;
}

static void release_device(u64 eid)
{
    device_t* d = enc_holding_device[eid];
    enc_holding_device[eid] = NULL;
    d->holder = HOST_EID;
    tklock_release(&d->lock);
}

void clear_device(u64 eid)
{
    get_device_list();
    if (enc_holding_device[eid]) {
        release_device(eid);
    }
    pmp_disable(NUM_REGIONS);
    release_device_list();
}

static int device_register(device_t* device)
{
    device_t* d;

    if (!device) {
        return EBI_ERROR;
    }

    sbi_list_for_each_entry(d, &device_list, entry)
    {
        if (device->pa_start < d->pa_start + d->size
            && d->pa_start < device->pa_start + device->size) {
            // Overlap!
            return EBI_ERROR;
        }
    }

    device->id = device_num++;
    atomic_write(&device->num_waiting, 0);
    SBI_INIT_LIST_HEAD(&device->entry);
    // SBI_INIT_LIST_HEAD(&device->waiting_list);
    sbi_list_add_tail(&device->entry, &device_list);
    tklock_init(&device->lock);

    return EBI_OK;
}

static device_t* find_matching_device(paddr_t pa)
{
    device_t *d, *ret = NULL;
    // sbi_debug("addr: %lx\n", pa);

    spin_lock(&device_lock);
    sbi_list_for_each_entry(d, &device_list, entry)
    {
        // sbi_debug("[%lu] d->pa_start: %lx, d->size: %lx\n", d->id, d->pa_start, d->size);
        if (pa >= d->pa_start && pa < d->pa_start + d->size) {
            ret = d;
            break;
        }
    }
    spin_unlock(&device_lock);

    return ret;
}

void device_update_permission(u64 eid)
{
    volatile device_t* d;
    if (eid != get_current_eid()) {
        show(eid);
        panic("Cannot update device permission for offline enclave!\n");
    }
    d = enc_holding_device[eid];
    if (d) {
        sbi_DEBUG("Enc #%lu holding device #%lu\n", eid, d->id);
        // sbi_DEBUG("Device #%lu holder #%lu\n", d->id, d->holder);
        // if (d->holder != eid) {
        //     panic("EID not match!\n");
        // }
        pmp_enable(NUM_REGIONS, d->pa_start, d->size);
    } else {
        if (eid)
            sbi_DEBUG("Enc #%lu not holding device\n", eid);
        pmp_disable(NUM_REGIONS);
    }
}

////// DEBUG //////
device_t test = {
    .pa_start = 0x140000000,
    .size = 0x200000,
};

device_t uart = {
    .pa_start = 0x10011000,
    .size = 0x400,
};
//////       //////

int init_device(void)
{
    int rc = 0;

    u64* sifive_mtimecmp = (void*)0x02004000;
    for (int i = 0; i < 4; i++) {
        show(sifive_mtimecmp[i]);
        sifive_mtimecmp[i] = 5000;
    }

    sbi_memset(enc_holding_device, 0, sizeof(enc_holding_device));
    // TODO register device here

    rc = device_register(&test);
    if (rc) {
        return rc;
    }

    rc = device_register(&uart);
    if (rc) {
        return rc;
    }

    SPIN_LOCK_INIT(&device_lock);
    return rc;
}

typedef struct {
    u64 eid;
    u8 status;
    int hartid;
    spinlock_t lock;
    // struct sbi_dlist entry;
} enclave_desc_t;

void timer_schedule(struct sbi_trap_regs* regs)
{
    // ulong old_level = disable_intr();
    struct sbi_dlist* device_list = get_device_list();
    // __unused struct sbi_dlist* enc_entry;
    // volatile struct sbi_dlist* wait_list;
    device_t* d;
    // u64 eid;
    // ulong hmask = 0;

    // TODO How to deal with host OS?
    sbi_list_for_each_entry(d, device_list, entry)
    {
        // wait_list = &d->waiting_list;
        // if (wait_list->next != wait_list) {
        if (atomic_read(&d->num_waiting) != 0) {
            // sbi_DEBUG("checkpoint\n");
            // show(d->holder);
            // enc_entry = wait_list->next;
            // if (d->holder) {
            // show(sbi_list_entry(enc_entry, enclave_desc_t, entry)->eid);
            sbi_DEBUG("Enc #%lu releasing device #%lu\n", d->holder, d->id);
            // }
            release_device(d->holder);
            flush_tlb();
            // d->holder = HOST_EID;
            // eid = get_eid_by_entry(enc_entry);
            // show(eid);
            // hold_device(eid, d);
            // d->holder = eid;
            // sbi_list_del_init(enc_entry);
            // if (wait_list->next == wait_list) {
            //     sbi_debug("list empty\n");
            // }

            // if (eid == HOST_EID) {

            // } else
            // if (eid != get_current_eid()) {
            //     hmask |= 1UL << get_hartid_by_entry(enc_entry);
            // } else {
            //     ebi_sm_resume(regs);
            // }
            // show(hmask);
            // tklock_release(&d->lock);
            // } else {
            //     d->holder = HOST_EID;
            // } else {
            //     if (d->holder != HOST_EID) {
            //         release_device(d->holder);
            //         // flush_tlb();
            //         d->holder = HOST_EID;
            //     }
        }
    }
    // restore_intr(old_level);
    release_device_list();

    ipi_send_ebi_update_pmp(-1);
    // if (hmask)
    //     ipi_send_ebi_resume(hmask);
}

paddr_t get_pa(pte_t* root, vaddr_t va); // FIXME temporary version

static void* get_pt_root(void)
{
    return (void*)((csr_read(satp) & 0xFFFFFFFFFFF) << 12);
}

int match_device_for_enclave(vaddr_t va, struct sbi_trap_regs* regs)
{
    // ulong old_level = disable_intr();
    u64 eid = get_current_eid();
    // struct sbi_dlist* enc_entry;
    paddr_t pa;
    int rc = 0;
    device_t* device;
    // if (eid != HOST_EID) {
    // show(current_hartid());
    sbi_debug("Checkpoint eid=%lu va=0x%lx\n", eid, va);
    // show(regs->mepc);
    // if (eid == HOST_EID && va == 0xace00000)
    //     panic("wtf?\n");
    // show(csr_read(satp));
    // show(get_pt_root());
    flush_tlb();
    pa = get_pa(get_pt_root(), va);
    sbi_DEBUG("Checkpoint pa=0x%lx\n", pa);
    // pmp_dump();
    device = find_matching_device(pa);
    if (device) {
        sbi_DEBUG("#%lu waiting for device %lu, current holder: %lu\n", eid, device->id, device->holder);
        // enc_entry = get_entry(eid);
        // sbi_list_add_tail(enc_entry, &device->waiting_list);
        // ebi_sm_halt(regs);
        // tklock_fetch(&device->lock);
        // device->holder = eid;
        hold_device(eid, device);
        // sbi_list_del_init(enc_entry);
        sbi_DEBUG("#%lu holds device %lu\n", eid, device->id);
        //     if (device->waiting_list.next == &device->waiting_list) {
        //         sbi_debug("list empty\n");
        //     }
        device_update_permission(eid);
        rc = 1;
    }
    // sbi_DEBUG("rc: %d\n", rc);
    // } else {
    //     // FIXME temporary solution
    //     // Let host OS wait until ??????
    //     regs->mepc -= 4;
    //     rc = 1;
    // }
    // restore_intr(old_level);
    return rc;
}