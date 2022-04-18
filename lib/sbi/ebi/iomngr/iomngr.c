#include <memory/page_table.h>
#include <sbi/ebi/device.h>
#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/ipi.h>
#include <sbi/ebi/sm.h>
#include <sbi/sbi_list.h>
#include <types.h>
#include <util/gnu_attribute.h>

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
    uint64_t eid = get_eid_for_hart(current_hartid());
    enclave_t* enc = get_enclave_by_eid(eid);
    paddr_t pa = get_pa((pte_t*)((enc->ctx.satp & 0xFFFFFFFFFFF) << 12), va);
    sbi_debug("Current enclave #%lu on hart #%u, status=%d\n", eid, current_hartid(), enc->status);
    // sbi_debug("stvec: %lx, mepc: %lx\n", csr_read(stvec), regs->mepc);
    device_t* device;
    if (eid) {
        if (enc->status == ENC_RUN) {
            sbi_debug("Checkpoint\n");
            device = find_matching_device(pa);
            if (device) {
                sbi_debug("Enc #%lu waiting for device #%lu, mepc=0x%lx\n", eid, device->id, regs->mepc);
                sbi_list_add_tail(&enc->entry, &device->waiting_list);
                suspend_enclave(eid, regs);
                enc->status = ENC_HALT_BY_SM;
            }
        }
    } else {
        device = find_matching_device(pa);
        if (device) {
            sbi_DEBUG("Host waiting for device #%lu, need to be served first");
        }
    }
    restore_intr(old_level);
    return 0;
}
