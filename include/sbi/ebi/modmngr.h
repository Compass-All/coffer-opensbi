#ifndef EBI_MODMNGR_H
#define EBI_MODMNGR_H

#include <sbi/sbi_trap.h>

#define NUM_NONSHARE_MODULE	1
#define NUM_SHARE_MODULE	0

#define NONSHARE_MODULE_UART	0

int extra_module_register(struct sbi_trap_regs* regs);
int lookup_module_table(uint64_t eid, struct sbi_trap_regs* regs);

#endif // EBI_MODMNGR_H