#pragma once

#include <types.h>
#include <sbi/sbi_trap.h>

void init_enclave_desc();
int ebi_create_handler(struct sbi_trap_regs* regs);