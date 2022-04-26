#include <sbi/ebi/ipi.h>
#include <sbi/ebi/enclave.h>
#include <sbi/ebi/ebi_debug.h>
#include <sbi/riscv_asm.h>

static uint32_t ipi_ebi_halt_event = SBI_IPI_EVENT_MAX;
static uint32_t ipi_ebi_resume_event = SBI_IPI_EVENT_MAX;

static void process_ipi_ebi_halt(struct sbi_scratch* scratch, struct sbi_trap_regs* regs)
{
    uint64_t hartid = current_hartid();
    // uint64_t eid = get_eid_for_hart(hartid);

    sbi_debug("Hart #%lu received ipi_ebi_halt\n", hartid);
    ebi_sm_halt(regs);
    // enclave_t* enc = get_enclave_by_eid(eid);
    // if (regs && eid && enc->status == ENC_RUN) {
    //     sbi_debug("SM suspending Enc #%lu\n", eid);
    //     suspend_enclave(eid, regs);
    //     // regs->mepc += 4;
    //     // set_eid_for_hart(hartid, eid);
    //     enc->status = ENC_HALT_BY_SM;
    // }
}

static void process_ipi_ebi_resume(struct sbi_scratch* scratch, struct sbi_trap_regs* regs)
{
    // uint64_t hartid = current_hartid();
    ebi_sm_resume(regs);
    // uint64_t eid = get_eid_for_hart(hartid);
    // enclave_t* enc = get_enclave_by_eid(eid);
    // sbi_debug("Hart #%lu received IPI_EBI_RESUME\n", hartid);
    // sbi_debug("eid: %lu, status: %u\n", eid, enc->status);
    // if (regs && eid && enc->status == ENC_HALT_BY_SM) {
    //     resume_enclave(eid, regs);
    // }
}

int ipi_send_ebi_halt(ulong hmask)
{
    sbi_debug("Hart %u sending ipi_ebi_halt w/ hmask=%lx\n", current_hartid(), hmask);
    return sbi_ipi_send_many(hmask, 0, ipi_ebi_halt_event, NULL);
}

int ipi_send_ebi_resume(ulong hmask)
{
    return sbi_ipi_send_many(hmask, 0, ipi_ebi_resume_event, NULL);
}

static struct sbi_ipi_event_ops ipi_ebi_halt_ops = {
    .name = "IPI_EBI_HALT",
    .process = process_ipi_ebi_halt,
};

static struct sbi_ipi_event_ops ipi_ebi_resume_ops = {
    .name = "IPI_EBI_RESUME",
    .process = process_ipi_ebi_resume,
};

int init_ipi(void)
{
    int rc = 0;

    rc = sbi_ipi_event_create(&ipi_ebi_halt_ops);
    if (rc < 0) {
        return rc;
    }
    ipi_ebi_halt_event = rc;

    rc = sbi_ipi_event_create(&ipi_ebi_resume_ops);
    if (rc < 0) {
        return rc;
    }
    ipi_ebi_resume_event = rc;

    return 0;
}