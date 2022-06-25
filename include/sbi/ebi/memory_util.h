#pragma once
#include <types.h>
#include <memory/page_table.h>
#include <sbi/sbi_trap.h>

int copy_from_user(paddr_t maddr, vaddr_t uaddr, usize size);
paddr_t get_pa(pte_t *table_root, vaddr_t va);
int ebi_mem_alloc_handler(struct sbi_trap_regs *regs);

static inline void flush_tlb()
{
	asm volatile("sfence.vma");
}