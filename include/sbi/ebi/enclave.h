#pragma once

#include <types.h>
#include <sbi/sbi_trap.h>

void init_enclave_desc();

int ebi_create_handler(struct sbi_trap_regs* regs);
int ebi_enter_handler(struct sbi_trap_regs* regs);
int ebi_suspend_handler(struct sbi_trap_regs* regs);
int ebi_resume_handler(struct sbi_trap_regs* regs);
int ebi_exit_handler(struct sbi_trap_regs* regs);

u8 get_enclave_status(u64 eid);
u64 get_eid_by_hartid(u32 hartid);