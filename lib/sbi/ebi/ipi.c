#include <sbi/ebi/ebi_debug.h>
#include <sbi/ebi/enclave.h>
#include <sbi/ebi/iomngr.h>
#include <sbi/ebi/ipi.h>
#include <sbi/riscv_asm.h>
#include <util/gnu_attribute.h>
#include <sbi/ebi/pmp.h>
#include <sbi/sbi_timer.h>

static inline void flush_tlb()
{
	asm volatile("sfence.vma");
}

#define EBI_DEFINE_IPI_EVENT(event_name)                              \
    static uint32_t ipi_ebi_##event_name##_event = SBI_IPI_EVENT_MAX; \
    static void process_ipi_ebi_##event_name(struct sbi_scratch* scratch, struct sbi_trap_regs* regs)

#define EBI_DEFINE_IPI_OPS(ops_name, event_name)                   \
    static struct sbi_ipi_event_ops ipi_ebi_##event_name##_ops = { \
        .name = ops_name,                                          \
        .process = process_ipi_ebi_##event_name,                   \
    };

#define EBI_DEFINE_IPI_FUNC(event_name)                                         \
    int ipi_send_ebi_##event_name(ulong hmask)                                  \
    {                                                                           \
        return sbi_ipi_send_many(hmask, 0, ipi_ebi_##event_name##_event, NULL); \
    }

EBI_DEFINE_IPI_EVENT(postboot_init)
{
    sbi_debug("Hart #%u received ipi_ebi_postboot_init\n", current_hartid());
    // sbi_timer_set_delta(50000);
    pmp_switch(get_current_eid());
	asm volatile("sfence.vma");
}

EBI_DEFINE_IPI_EVENT(halt)
{
    __unused uint64_t hartid = current_hartid();
    sbi_debug("Hart #%lu received ipi_ebi_halt\n", hartid);
    ebi_sm_halt(regs);
}

EBI_DEFINE_IPI_EVENT(resume)
{
    sbi_debug("Hart #%u received ipi_ebi_resume\n", current_hartid());
    ebi_sm_resume(regs);
}

EBI_DEFINE_IPI_EVENT(update_pmp)
{
    // sbi_debug("Hart #%u received ipi_`ebi_update_pmp\n", current_hartid());
    device_update_permission(get_current_eid());
    flush_tlb();
}

EBI_DEFINE_IPI_FUNC(postboot_init)
EBI_DEFINE_IPI_FUNC(halt)
EBI_DEFINE_IPI_FUNC(resume)
EBI_DEFINE_IPI_FUNC(update_pmp)

EBI_DEFINE_IPI_OPS("IPI_EBI_POSTBOOT_INIT", postboot_init)
EBI_DEFINE_IPI_OPS("IPI_EBI_HALT", halt)
EBI_DEFINE_IPI_OPS("IPI_EBI_RESUME", resume)
EBI_DEFINE_IPI_OPS("IPI_EBI_UPDATE_PMP", update_pmp)

int init_ipi(void)
{
    int rc = 0;
#define EBI_CREATE_IPI_EVENT(rc, event_name)                      \
    do {                                                          \
        (rc) = sbi_ipi_event_create(&ipi_ebi_##event_name##_ops); \
        if ((rc) < 0)                                             \
            return rc;                                            \
        ipi_ebi_##event_name##_event = (rc);                      \
    } while (0)

    EBI_CREATE_IPI_EVENT(rc, postboot_init);
    EBI_CREATE_IPI_EVENT(rc, halt);
    EBI_CREATE_IPI_EVENT(rc, resume);
    EBI_CREATE_IPI_EVENT(rc, update_pmp);

    sbi_debug("send postboot_init\n");
    ipi_send_ebi_postboot_init(-1);

    return 0;
}