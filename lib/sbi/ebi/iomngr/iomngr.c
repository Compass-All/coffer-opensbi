#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/device.h>
#include <sbi/ebi/ipi.h>
#include <sbi/ebi/sm.h>
#include <sbi/sbi_list.h>
#include <types.h>
#include <util/gnu_attribute.h>

static SBI_LIST_HEAD(ready_list);

void timer_schedule(struct sbi_trap_regs* regs)
{
    ulong old_level = disable_intr();
    struct sbi_dlist *device_list = get_device_list(), *wait_list;
    device_t* m;
    enclave_t* enc;
    uint64_t enc_id;
    ulong hmask = 0;

    // TODO How to deal with host OS?
    sbi_list_for_each_entry(m, device_list, entry)
    {
        wait_list = &m->waiting_list;
        if (wait_list->next != wait_list) {
            enc = sbi_list_first_entry(wait_list, enclave_t, entry);
            // TODO PMP allow region [m->pa_start, m->pa_start + m->size) for #enc_id
            enc->avail_device = m;
            sbi_list_del_init(&enc->entry);
            sbi_list_add_tail(&enc->entry, &ready_list);
        } else {
        }
    }
    restore_intr(old_level);

    sbi_list_for_each_entry(enc, &ready_list, entry)
    {
        if (enc->id != get_eid_for_hart(current_hartid())) {
            hmask |= 1UL << enc->id;
        } else {
            resume_enclave(enc->id, regs);
        }
        ipi_send_ebi_resume(hmask);
    }
}

int match_device_for_enclave(ulong addr, struct sbi_trap_regs* regs)
{
    ulong old_level = disable_intr();
    uint64_t eid = get_eid_for_hart(current_hartid());
    enclave_t* enc = get_enclave_by_eid(eid);
    device_t* device;
    if (eid != 0 && enc->status == ENC_RUN) {
        device = find_matching_device(addr);
        if (device) {
            sbi_list_add_tail(&enc->entry, &device->waiting_list);
            suspend_enclave(eid, regs);
            enc->status = ENC_HALT_BY_SM;
        }
    }
    restore_intr(old_level);
    return 0;
}
