// #include <sbi/ebi/ipi.h>
// #include <sbi/ebi/sm.h>
// #include <sbi/riscv_asm.h>

// uint32_t ipi_ebi_suspend_event = SBI_IPI_EVENT_MAX;
// uint32_t ipi_ebi_resume_event = SBI_IPI_EVENT_MAX;

// static void process_ipi_ebi_suspend(struct sbi_scratch* scratch, struct sbi_trap_regs* regs)
// {
//     uintptr_t hartid = current_hartid();
//     uintptr_t eid = enclave_on_core[hartid];
//     enclave_ctx_t* ectx = &enclaves[eid];
//     sbi_debug("Hart #%lu received IPI_EBI_SUSPEND\n", hartid);
//     if (regs && eid && ectx->status == ENC_RUN) {
//         sbi_debug("SM suspending Enc #%lu\n", eid);
//         suspend_enclave(eid, regs);
//         regs->mepc += 4;
//         enclave_on_core[hartid] = eid;
//         ectx->status = ENC_HALT_BY_SM;
//     }
// }

// static void process_ipi_ebi_resume(struct sbi_scratch* scratch, struct sbi_trap_regs* regs)
// {
//     uintptr_t hartid = current_hartid();
//     uintptr_t eid = enclave_on_core[hartid];
//     enclave_ctx_t* ectx = &enclaves[eid];
//     sbi_debug("Hart #%lu received IPI_EBI_RESUME\n", hartid);
//     if (regs && eid && ectx->status == ENC_HALT_BY_SM) {
//         resume_enclave(eid, regs);
//     }
// }

// int ipi_send_ebi_suspend(void)
// {
//     sbi_debug("Hart %u sending IPI_EBI_SUSPEND w/ hmask=%lx\n", current_hartid(), ~(1UL << current_hartid()));
//     return sbi_ipi_send_many(~(1UL << current_hartid()), 0, ipi_ebi_suspend_event, NULL);
// }

// int ipi_send_ebi_resume(void)
// {
//     return sbi_ipi_send_many(~(1UL << current_hartid()), 0, ipi_ebi_resume_event, NULL);
// }

// struct sbi_ipi_event_ops ipi_ebi_suspend_ops = {
//     .name = "IPI_EBI_SUSPEND",
//     .process = process_ipi_ebi_suspend,
// };

// struct sbi_ipi_event_ops ipi_ebi_resume_ops = {
//     .name = "IPI_EBI_RESUME",
//     .process = process_ipi_ebi_resume,
// };