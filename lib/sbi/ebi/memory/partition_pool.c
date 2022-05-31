#include <sbi/ebi/partition_pool.h>
#include <sbi/ebi/enclave.h>
#include <sbi/riscv_asm.h>
#include <enclave/eid.h>
#include <sbi/sbi_system.h>
#include <sbi/ebi/ebi_debug.h>
#include <sbi/sbi_string.h>
#include <memory/page_table.h>
#include <types.h>
#include <memory/memory.h>
#include <sbi/ebi/pmp.h>

typedef struct {
	paddr_t pa[NUM_REGIONS];
	usize size[NUM_REGIONS];
	int cnt;
} region_t;

static region_t mem_regions[NUM_ENCLAVE + 1];

void enclave_memory_init(u64 eid)
{
	sbi_memset(&mem_regions[eid], 0, sizeof(region_t));
}

// tmp
paddr_t alloc_partitions_for_enclave(u64 eid, usize number_of_partitions)
{
	const paddr_t base = 0x140000000UL + PARTITION_SIZE; // TODO tmp
	static usize count = 0;

	paddr_t ret = base + PARTITION_SIZE * count;
	count += number_of_partitions;

	// show(number_of_partitions);
	// show(count);

	static int cleared = 0;
	if (!cleared) {
		sbi_memset(
			(void *)base,
			0,
			0x30000000
			// 0x800000
		);

		cleared = 1;
	}

	// sbi_memset(
	// 	(void *)ret,
	// 	0,
	// 	PARTITION_SIZE * number_of_partitions
	// );

	// show(mem_regions[eid].cnt);
	if (mem_regions[eid].cnt >= NUM_REGIONS) {
		panic("Too much partitions!\n");
	}
	mem_regions[eid].pa[mem_regions[eid].cnt] = ret;
	mem_regions[eid].size[mem_regions[eid].cnt++] = number_of_partitions * PARTITION_SIZE;
	// sbi_DEBUG("Enc #%lu: cnt=%d, pa=0x%lx, size=0x%lx\n", eid, mem_regions[eid].cnt-1, mem_regions[eid].pa[mem_regions[eid].cnt-1], mem_regions[eid].size[mem_regions[eid].cnt-1]);

	flush_tlb();

	return ret;
}

void partition_update_permission(u64 eid)
{
	int i;
	// show(mem_regions[eid].cnt);
	for (i = 0; i < mem_regions[eid].cnt; i++) {
		// show(i);
		// show(mem_regions[eid].pa[i]);
		// show(mem_regions[eid].size[i]);
		pmp_enable(i, mem_regions[eid].pa[i], mem_regions[eid].size[i]);
	}
}

int init_partition_pool(void)
{
	sbi_memset(mem_regions, 0, (NUM_ENCLAVE + 1) * sizeof(region_t));
	return 0;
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
    partition_update_permission(current_eid);

	return 0;
}