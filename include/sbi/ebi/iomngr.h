#ifndef EBI_IOMNGR_H
#define EBI_IOMNGR_H

#include <sbi/sbi_trap.h>
#include <types.h>

int device_init(void);
void device_grant_permission(u64 eid);
void timer_schedule(struct sbi_trap_regs* regs);
int match_device_for_enclave(ulong addr, struct sbi_trap_regs* regs);

#endif