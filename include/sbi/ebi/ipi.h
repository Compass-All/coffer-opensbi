#ifndef EBI_IPI_H
#define EBI_IPI_H

#include <sbi/sbi_ipi.h>
#include <sbi/sbi_types.h>

extern struct sbi_ipi_event_ops ipi_ebi_pause_ops;
extern uint32_t ipi_ebi_pause_event;

int ipi_send_ebi_pause(ulong hmask, ulong hbase);

#endif // !EBI_IPI_H