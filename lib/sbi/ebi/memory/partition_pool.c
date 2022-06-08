#include <sbi/ebi/partition_pool.h>
#include <sbi/ebi/enclave.h>
#include <sbi/riscv_asm.h>
#include <enclave/eid.h>
#include <sbi/sbi_system.h>
#include <sbi/ebi/ebi_debug.h>
#include <sbi/sbi_string.h>
#include <memory/page_table.h>
#include <sbi/sbi_console.h>

// tmp
paddr_t alloc_partitions_for_enclave(u64 eid, usize number_of_partitions)
{
	const paddr_t base = 0x140000000UL;
	static usize count = 0;

	paddr_t ret = base + PARTITION_SIZE * count;
	count += number_of_partitions;

	show(number_of_partitions);
	show(count);
	show(ret);

	static int cleared = 0;
	if (!cleared) {
		sbi_memset(
			(void *)base,
			0,
			0x200000 * 210
		);

		cleared = 1;
	}

	// sbi_memset(
	// 	(void *)ret,
	// 	0,
	// 	PARTITION_SIZE * number_of_partitions
	// );

	flush_tlb();

	return ret;
}

int ebi_mem_alloc_handler(struct sbi_trap_regs *regs)
{
	usize number_of_partitions = regs->a1;

	u64 current_eid = get_current_eid();

	if (current_eid == HOST_EID)
		panic("Error: host memory allocation currently not supported\n");

	regs->a1 = alloc_partitions_for_enclave(
		current_eid,
		number_of_partitions
	);

	return 0;
}