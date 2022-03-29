#include <sbi/ebi/enclave.h>
#include <types.h>
#include <util/register.h>
#include <sbi/riscv_locks.h>
#include <sbi/sbi_hartmask.h>
#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/memutil.h>
#include <util/gnu_attribute.h>
#include <sbi/ebi/sm.h>

typedef struct {
	u64	eid;

#define ENCLAVE_FREE	0	// not initialized. no memory occupied
#define	ENCLAVE_INIT	1	// initialized. page table set up. ready to migrate
#define ENCLAVE_RUN		2	// running
#define ENCLAVE_IDLE	3	// suspended
	u8	status;

#define HARTID_OFF_CORE	-1
	int	hartid;
	spinlock_t lock;
} enclave_desc_t;

typedef struct {
	// m mode csr
	u64	mepc;
	u64	mstatus;
	u64 medeleg;
	u64 mideleg;

	// s mode csr
	u64 sepc;
	u64 sstatus;
	u64 satp;
	u64 stvec;
	u64 sie;
	u64 sscratch;

	// general purpose registers
	u64 regs[CTX_INDEX_MAX];
} enclave_ctx_t;

#define NUM_ENCLAVE		180
#define NUM_CORES		8

enclave_desc_t	enclave_desc[NUM_ENCLAVE + 1];	// enclave descriptor
enclave_ctx_t	enclave_ctx[NUM_ENCLAVE + 1];	// enclave context. 0th not used
enclave_ctx_t	host_ctx[NUM_CORES];			// host context. one for each core
u64				enclave_on_core[NUM_CORES];		// a table of eid


// invoked only once during boot
__unused void init_enclave_desc()
{
	for (u64 i = 0; i <= NUM_ENCLAVE; i++) {
		enclave_desc[i] = (enclave_desc_t) {
			.eid 	= i,
			.status = ENCLAVE_FREE,
			.hartid = HARTID_OFF_CORE
		};
		SPIN_LOCK_INIT(&enclave_desc.lock);
	}
}

static u8 get_enclave_status(u64 eid)
{
	u8 status;

	if (eid > NUM_ENCLAVE)
		panic("invalid eid\n");

	spin_lock(&enclave_desc[eid].lock);
	status = enclave_desc[eid].status;
	spin_unlock(&enclave_desc[eid].lock);

	return status;
}

static void set_enclave_status(u64 eid, u8 status)
{
	if (eid > NUM_ENCLAVE)
		panic("invalid eid\n");
	
	spin_lock(&enclave_desc[eid].lock);
	enclave_desc[eid].status = status;
	spin_unlock(&enclave_desc[eid].lock);	
}

static u8 get_enclave_hartid(u64 eid)
{
	u8 hartid;

	if (eid > NUM_ENCLAVE)
		panic("invalid eid\n");

	spin_lock(&enclave_desc[eid].lock);
	hartid = enclave_desc[eid].hartid;
	spin_unlock(&enclave_desc[eid].lock);

	return hartid;
}

static void set_enclave_hartid(u64 eid, u8 hartid)
{
	if (eid > NUM_ENCLAVE)
		panic("invalid eid\n");
	
	spin_lock(&enclave_desc[eid].lock);
	enclave_desc[eid].hartid = hartid;
	spin_unlock(&enclave_desc[eid].lock);	
}

// return 0 if not found
static u64 allocate_free_eid()
{
	u64 free_eid = 0;

	for (u64 i = 1; i <= NUM_ENCLAVE; i++) {
		// note: do not use getter or setter here.
		// since we need to get and set within the same critical section
		spin_lock(&enclave_desc[i].lock);
		if (enclave_desc[i].status == ENCLAVE_FREE) {
			sbi_debug("Free eid: 0x%lx\n", i);
			free_eid = i;
			enclave_desc[i].status = ENCLAVE_INIT;
			spin_unlock(&enclave_desc[i].lock);
			break;
		}
		spin_unlock(&enclave_desc[i].lock);
	}

	if (free_eid == 0)
		sbi_error("No free enclave!\n");

	return free_eid;
}

__unused static u64 create_enclave()
{
	u64 eid = allocate_free_eid();
	extern u8 _base_start, _base_end; // emod_manager.bin start and end pa
	paddr_t emod_manager_copy_start = (paddr_t)&_base_start,
		emod_manager_copy_end = (paddr_t)&_base_end;
	usize emod_manager_size = emod_manager_copy_end - emod_manager_copy_start;
	paddr_t enclave_pa_start;

	if (eid == 0) {
		sbi_error("no free enclave\n");
		return 0;
	}

	
}