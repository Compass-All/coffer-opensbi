#include <sbi/ebi/eval.h>
#include <sbi/sbi_console.h>
#include <sbi/ebi/ebi_debug.h>

DEF_TIMER(mem_alloc);
DEF_TIMER(lpmp);
DEF_TIMER(mem_migration);
DEF_TIMER(message);
DEF_TIMER(creation);
DEF_TIMER(execution);
DEF_TIMER(clean_up);
DEF_TIMER(total);

DEF_COUNTER(lpmp);
DEF_COUNTER(mem_migration);

__unused void init_timer(u64 eid)
{
	INIT_TIMER(mem_alloc, eid);
	INIT_TIMER(lpmp, eid);
	INIT_TIMER(mem_migration, eid);
	INIT_TIMER(message, eid);
	INIT_TIMER(execution, eid);
	INIT_TIMER(creation, eid);
	INIT_TIMER(clean_up, eid);
	INIT_TIMER(total, eid);

	INIT_COUNTER(lpmp, eid);
	INIT_COUNTER(mem_migration, eid);
}

__unused void dump_timer(u64 eid)
{
	// sbi_DEBUG(
	// 	"Enclave %lu: "
	// 	"execution: %lu,\t"
	// 	"clean_up: %lu,\t"
	// 	"message: %lu,\t"
	// 	"mem_alloc: %lu,\t"
	// 	"lpmp: %lu,\t"
	// 	"mem_migration: %lu\t",
	// 	"total: %lu\n",
	// 	eid,
	// 	GET_TIMER_VALUE(execution, eid),
	// 	GET_TIMER_VALUE(clean_up, eid),
	// 	GET_TIMER_VALUE(message, eid),
	// 	GET_TIMER_VALUE(mem_alloc, eid),
	// 	GET_TIMER_VALUE(lpmp, eid),
	// 	GET_TIMER_VALUE(mem_migration, eid),
	// 	GET_TIMER_VALUE(total, eid)
	// );
	sbi_DEBUG(
		"Enclave %lu: "
		// "%lu,"
		"%lu,"
		"%lu,"
		"%lu,"
		"%lu,"
		"%lu,"
		"%lu,"
		"%lu,"
		"%lu,"
		"%lu\n",
		eid,
		// GET_TIMER_VALUE(creation, eid),
		GET_TIMER_VALUE(execution, eid),
		GET_TIMER_VALUE(clean_up, eid),
		GET_TIMER_VALUE(message, eid),
		GET_TIMER_VALUE(mem_alloc, eid),
		GET_TIMER_VALUE(lpmp, eid),
		GET_TIMER_VALUE(mem_migration, eid),
		GET_TIMER_VALUE(total, eid),
		GET_COUNTER_VALUE(lpmp, eid),
		GET_COUNTER_VALUE(mem_migration, eid)
	);
}