#include <sbi/ebi/ipi.h>
#include <sbi/ebi/sm.h>
#include <sbi/riscv_asm.h>
#include <sbi/sbi_scratch.h>

uint32_t ipi_ebi_pause_event = SBI_IPI_EVENT_MAX;

static void process_ipi_ebi_pause(struct sbi_scratch* scratch)
{
    sbi_debug("Hart #%d received IPI_EBI_PAUSE\n", current_hartid());
    wfi();
    sbi_debug("Hart #%d after wfi\n", current_hartid());
}

int ipi_send_ebi_pause(ulong hmask, ulong hbase)
{
    return sbi_ipi_send_many(hmask, hbase, ipi_ebi_pause_event, NULL);
}

struct sbi_ipi_event_ops ipi_ebi_pause_ops = {
    .name = "IPI_EBI_PAUSE",
    .process = process_ipi_ebi_pause,
};