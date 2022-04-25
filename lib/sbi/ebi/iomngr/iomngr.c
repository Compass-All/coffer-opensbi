#include <memory/page_table.h>
#include <sbi/ebi/device.h>
#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/ipi.h>
#include <sbi/ebi/sm.h>
#include <sbi/sbi_list.h>
#include <types.h>
#include <util/gnu_attribute.h>

static struct sbi_dlist hostos_entry[NUM_CORES];

void timer_schedule(struct sbi_trap_regs* regs)
{
    ulong old_level = disable_intr();
    struct sbi_dlist *device_list = get_device_list(), *wait_list;
    device_t* d;
    enclave_t *enc, *prev_holder;
    ulong hmask = 0;

    // TODO How to deal with host OS?
    sbi_list_for_each_entry(d, device_list, entry)
    {
        wait_list = &d->waiting_list;
        if (wait_list->next != wait_list) {
            enc = sbi_list_first_entry(wait_list, enclave_t, entry);
            if (d->holder) {
                sbi_DEBUG("Enc #%lu releasing device #%lu\n", enc->id, d->id);
                prev_holder = get_enclave_by_eid(d->holder);
                prev_holder->avail_device = NULL;
            }
            sbi_DEBUG("Enc #%lu holding device #%lu\n", enc->id, d->id);
            enc->avail_device = d;
            d->holder = enc->id;
            sbi_list_del_init(&enc->entry);

            if (enc->id != get_eid_for_hart(current_hartid())) {
                hmask |= 1UL << enc->hartid;
            } else {
                resume_enclave(enc->id, regs);
            }
        } else {
            d->holder = 0;
        }
    }
    restore_intr(old_level);
    release_device_list();

    ipi_send_ebi_resume(hmask);
}

paddr_t get_pa(pte_t* root, vaddr_t va); // FIXME temporary version

int match_device_for_enclave(vaddr_t va, struct sbi_trap_regs* regs)
{
    ulong old_level = disable_intr();
    uint64_t hartid = current_hartid();
    uint64_t eid = get_eid_for_hart(hartid);
    enclave_t* enc = get_enclave_by_eid(eid);
    context_t* context;
    paddr_t pa;
    int rc = 0;
    // sbi_debug("stvec: %lx, mepc: %lx\n", csr_read(stvec), regs->mepc);
    device_t* device;
    // get_device_list();
    if (eid && enc->status == ENC_RUN) {
        context = &enc->ctx;
        sbi_debug("Current enclave #%lu on hart #%u, status=%d\n", eid, current_hartid(), enc->status);
        pa = get_pa((pte_t*)((context->satp & 0xFFFFFFFFFFF) << 12), va);
        sbi_debug("Checkpoint\n");
        device = find_matching_device(pa);
        if (device) {
            sbi_debug("Enc #%lu waiting for device #%lu, mepc=0x%lx\n", eid, device->id, regs->mepc);
            if (enc->entry.next != &enc->entry) {
                sbi_error("!!!!!!!!!!!!!!!!!!!!!!!!!!!\n");
            }
            sbi_list_add_tail(&enc->entry, &device->waiting_list);

            sbi_list_for_each_entry(enc, &device->waiting_list, entry)
            {
                sbi_debug("<%lu\n>", enc->id);
            }
            suspend_enclave(eid, regs);
            enc->status = ENC_HALT_BY_SM;
            rc = 1;
        }
    } else {
        // In host OS context
        context = get_current_hart_host_ctx();
        pa = get_pa((pte_t*)((context->satp & 0xFFFFFFFFFFF) << 12), va);
        device = find_matching_device(pa);
        if (device) {
            sbi_DEBUG("Unhandled\n");
            // sbi_list_add_tail(&hostos_entry[hartid], &device->waiting_list);
            // if (eid && enc->status != ENC_HALT_BY_SM) {
            //     resume_enclave(eid, regs);
            // } else {
            //     regs->mepc -= 4;
            // }
        }
    }
    // release_device_list();
    restore_intr(old_level);
    return rc;
}

int scheduler_init(void)
{
    for (uint64_t i = 0; i < NUM_CORES; ++i) {
        SBI_INIT_LIST_HEAD(&hostos_entry[i]);
    }
    return 0;
}