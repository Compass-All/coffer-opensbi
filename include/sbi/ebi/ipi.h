// TODO deprecated

#ifndef EBI_IPI_H
#define EBI_IPI_H

#include <sbi/sbi_ipi.h>
// #include <sbi/sbi_types.h>

int ipi_send_ebi_halt(ulong hmask);
int ipi_send_ebi_resume(ulong hmask);
int init_ipi(void);

#endif // !EBI_IPI_H