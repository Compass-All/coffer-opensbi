#ifndef EBI_MODMNGR_H
#define EBI_MODMNGR_H

#include <sbi/sbi_trap.h>

int extra_module_register(struct sbi_trap_regs* regs);

#endif // EBI_MODMNGR_H