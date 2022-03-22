#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/emod.h>
#include <sbi/ebi/ipi.h>
#include <sbi/ebi/sm.h>
#include <sbi/sbi_list.h>
#include <types.h>
#include <util/gnu_attribute.h>

static SBI_LIST_HEAD(ready_list);

void timer_schedule(struct sbi_trap_regs* regs)
{
    ulong old_level = disable_intr();
    struct sbi_dlist *emod_list = get_emod_list(), *wait_list;
    emod_t* m;
    enclave_t* enc;
    __unused uint64_t enc_id;
    __unused ulong hmask = 0;

    sbi_list_for_each_entry(m, emod_list, entry)
    {
        wait_list = &m->waiting_list;
        if (wait_list->next != wait_list) {
            enc = sbi_list_first_entry(wait_list, enclave_t, entry);
            enc_id = enc->id;
            // TODO PMP allow region [m->emod_pa_start, m->emod_pa_start + m->emod_size) for #enc_id
            // How to resume the enclave?
            sbi_list_del_init(&enc->entry);
            sbi_list_add_tail(&enc->entry, &ready_list);
        }
    }
    restore_intr(old_level);

    sbi_list_for_each_entry(enc, &ready_list, entry)
    {
        // if (enc->id != get_eid_for_hart(current_hartid())) {
        //     hmask |= 1UL << enc->id;
        // } else {
        //     resume_enclave(enc->id, regs);
        // }
    }
}

int match_emod_for_enclave(ulong addr, struct sbi_trap_regs* regs)
{
    ulong old_level = disable_intr();
    uint64_t eid = get_eid_for_hart(current_hartid());
    enclave_t* enc = get_enclave_by_eid(eid);
    emod_t* emod;
    if (eid != 0 && enc->status == ENC_RUN) {
        emod = find_matching_emod(addr);
        if (emod) {
            sbi_list_add_tail(&enc->entry, &emod->waiting_list);
            suspend_enclave(eid, regs);
            enc->status = ENC_HALT_BY_SM;
        }
    }
    restore_intr(old_level);
    return 0;
}
