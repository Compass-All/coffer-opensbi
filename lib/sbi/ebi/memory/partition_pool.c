#include <sbi/ebi/partition_pool.h>

// tmp
paddr_t alloc_partitions_for_enclave(u64 eid)
{
	const paddr_t base = 0x14C400000UL;
	static usize count = 0;
	return base + PARTITION_SIZE * count++;
}