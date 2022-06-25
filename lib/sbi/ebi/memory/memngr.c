#include <enclave/eid.h>
#include <sbi/sbi_system.h>
#include <sbi/ebi/partition_pool.h>

paddr_t alloc_partitions_for_enclave(u64 eid, usize number_of_partitions)
{

	if (eid == HOST_EID) {
		panic("Error: Not supporting alloction for host OS\n");
	}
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
    region_update_permission(current_eid);

	return 0;
}