#include <sbi/ebi/ipi.h>
#include <sbi/ebi/sm.h>
#include <sbi/riscv_asm.h>

uint32_t ipi_ebi_suspend_event = SBI_IPI_EVENT_MAX;
uint32_t ipi_ebi_resume_event = SBI_IPI_EVENT_MAX;

static void process_ipi_ebi_suspend(struct sbi_scratch* scratch, struct sbi_trap_regs* regs)
{
    uint64_t hartid = current_hartid();
    uint64_t eid = get_eid_for_hart(hartid);
    enclave_t* enc = get_enclave_by_eid(eid);
    sbi_debug("Hart #%lu received IPI_EBI_SUSPEND\n", hartid);
    if (regs && eid && enc->status == ENC_RUN) {
        sbi_debug("SM suspending Enc #%lu\n", eid);
        suspend_enclave(eid, regs);
        // regs->mepc += 4;
        // set_eid_for_hart(hartid, eid);
        enc->status = ENC_HALT_BY_SM;
    }
}

static void process_ipi_ebi_resume(struct sbi_scratch* scratch, struct sbi_trap_regs* regs)
{
    uint64_t hartid = current_hartid();
    uint64_t eid = get_eid_for_hart(hartid);
    enclave_t* enc = get_enclave_by_eid(eid);
    sbi_debug("Hart #%lu received IPI_EBI_RESUME\n", hartid);
    sbi_debug("eid: %lu, status: %u\n", eid, enc->status);
    if (regs && eid && enc->status == ENC_HALT_BY_SM) {
        resume_enclave(eid, regs);
    }
}

int ipi_send_ebi_suspend(ulong hmask)
{
    sbi_debug("Hart %u sending IPI_EBI_SUSPEND w/ hmask=%lx\n", current_hartid(), hmask);
    return sbi_ipi_send_many(hmask, 0, ipi_ebi_suspend_event, NULL);
}

int ipi_send_ebi_resume(ulong hmask)
{
    return sbi_ipi_send_many(hmask, 0, ipi_ebi_resume_event, NULL);
}

struct sbi_ipi_event_ops ipi_ebi_suspend_ops = {
    .name = "IPI_EBI_SUSPEND",
    .process = process_ipi_ebi_suspend,
};

struct sbi_ipi_event_ops ipi_ebi_resume_ops = {
    .name = "IPI_EBI_RESUME",
    .process = process_ipi_ebi_resume,
};