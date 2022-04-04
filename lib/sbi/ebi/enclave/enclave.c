#include <sbi/ebi/enclave.h>
#include <types.h>
#include <util/register.h>
#include <sbi/riscv_locks.h>
#include <sbi/sbi_hartmask.h>
#include <sbi/ebi/ebi_debug.h>
#include <sbi/ebi/memutil.h>
#include <util/gnu_attribute.h>
#include <sbi/riscv_encoding.h>
#include <sbi/sbi_system.h>
#include <memory/memory.h>
#include <sbi/sbi_string.h>
#include <enclave/eid.h>
#include <sbi/riscv_asm.h>

typedef struct {
	u64	eid;

#define ENCLAVE_FREE	0	// not initialized. no memory occupied
#define	ENCLAVE_INIT	1	// initialized. page table set up. ready to migrate
#define ENCLAVE_RUN		2	// running
#define ENCLAVE_IDLE	3	// suspended
	u8	status;

#define HARTID_OFFLINE	-1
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
} enclave_context_t;

typedef struct {
	u64		eid;
	paddr_t smode_payload_pa_start;
	usize	smode_payload_size;
} boot_info_t;

#define NUM_ENCLAVE		180
#define NUM_CORES		8

enclave_desc_t		enclave_desc[NUM_ENCLAVE + 1];	// enclave descriptor
enclave_context_t	enclave_ctx[NUM_ENCLAVE + 1];	// enclave context. 0th not used
enclave_context_t	host_ctx[NUM_CORES];			// host context. one for each core
u64					hartid_to_eid[NUM_CORES];		// a table of eid


// invoked only once during boot
void init_enclave_desc()
{
	for (u64 i = 0; i <= NUM_ENCLAVE; i++) {
		enclave_desc[i] = (enclave_desc_t) {
			.eid 	= i,
			.status = ENCLAVE_FREE,
			.hartid = HARTID_OFFLINE
		};
		SPIN_LOCK_INIT(&enclave_desc[i].lock);
	}
}

__unused static u8 get_enclave_status(u64 eid)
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

__unused static u8 get_enclave_hartid(u64 eid)
{
	u8 hartid;

	if (eid > NUM_ENCLAVE)
		panic("invalid eid\n");

	spin_lock(&enclave_desc[eid].lock);
	hartid = enclave_desc[eid].hartid;
	spin_unlock(&enclave_desc[eid].lock);

	return hartid;
}

static void set_enclave_hartid(u64 eid, int hartid)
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

static enclave_context_t get_init_context(u64 mepc)
{
	u64 mstatus = MSTATUS_FS
		| (1UL << MSTATUS_MPP_SHIFT)	// mpp set to s mode
		| MSTATUS_SIE;

	u64 medeleg = 0; // all traps in m mode

	// temporarily zero. need to be set for interrupt isolation
	u64 mideleg = 0UL;

	u64 sstatus = SSTATUS_FS;

	enclave_context_t init_context;

	init_context.mepc		= mepc;
	init_context.mstatus 	= mstatus;
	init_context.medeleg	= medeleg;
	init_context.mideleg	= mideleg;

	init_context.sepc		= 0UL;
	init_context.sstatus	= sstatus;
	init_context.satp		= 0UL;
	init_context.stvec		= 0UL;
	init_context.sie		= 0UL;
	init_context.sscratch	= 0UL;

	sbi_memset(
		&init_context.regs,
		0,
		sizeof(init_context.regs)
	);

	return init_context;
}

// tmp
static paddr_t alloc_partitions_for_enclave()
{
	const paddr_t base = 0x14C400000UL;
	static usize count = 0;
	return base + PARTITION_SIZE * count++;
}

static usize load_smode_payload(paddr_t dest_paddr)
{
	extern u8 _base_start, _base_end; // emod_manager.bin start and end pa
	paddr_t emod_manager_copy_start = (paddr_t)&_base_start,
		emod_manager_copy_end = (paddr_t)&_base_end;
	usize emod_manager_size =
		emod_manager_copy_end - emod_manager_copy_start;

	sbi_memcpy(
		(u8 *)dest_paddr,
		(u8 *)emod_manager_copy_start,
		emod_manager_size
	);

	return emod_manager_size;
}

static enclave_context_t *get_context_by_eid(u64 eid)
{
	if (eid == HOST_EID) {
		sbi_debug("host os context\n");
		u32 hart_id = current_hartid();
 		show(hart_id);
		return &host_ctx[hart_id];
	} else {
		if (eid > NUM_ENCLAVE)
			panic("Invalid eid\n");
		sbi_debug("enclave 0x%lx context\n", eid);
		show(eid);
		return &enclave_ctx[eid];
	}
}

static void save_umode_context(u64 eid, struct sbi_trap_regs *regs)
{
	sbi_debug("Saving umode context\n");
	enclave_context_t *context = get_context_by_eid(eid);
	sbi_memcpy(
		context->regs,
		regs,
		EAPP_CTX_SIZE
	);
}

static void restore_umode_context(u64 eid, struct sbi_trap_regs *regs)
{
	sbi_debug("Restoring umode context\n");
	enclave_context_t *context = get_context_by_eid(eid);
	sbi_memcpy(
		regs,
		context->regs,
		EAPP_CTX_SIZE
	);
}

static void save_csr_context(u64 eid, struct sbi_trap_regs *regs)
{
	sbi_debug("Saving csr context\n");
	enclave_context_t *context = get_context_by_eid(eid);

	context->mepc		= regs->mepc + 4;
	context->mstatus	= regs->mstatus;
	context->medeleg	= csr_read(CSR_MEDELEG);
	context->mideleg	= csr_read(CSR_MIDELEG);

	context->sepc		= csr_read(CSR_SEPC);
	context->sstatus	= csr_read(CSR_SSTATUS);
	context->satp		= csr_read(CSR_SATP);
	context->stvec		= csr_read(CSR_STVEC);
	context->sie		= csr_read(CSR_SIE);
	context->sscratch	= csr_read(CSR_SSCRATCH);
}

static void restore_csr_context(u64 eid, struct sbi_trap_regs *regs)
{
	sbi_debug("Restoring csr context\n");
	enclave_context_t *context = get_context_by_eid(eid);

	regs->mepc		= context->mepc - 4;
	regs->mstatus	= context->mstatus;
	csr_write(CSR_MEDELEG, 	context->medeleg);
	csr_write(CSR_MIDELEG, 	context->mideleg);

	csr_write(CSR_SEPC, 	context->sepc);
	csr_write(CSR_SSTATUS, 	context->sstatus);
	csr_write(CSR_SATP, 	context->satp);
	csr_write(CSR_STVEC, 	context->stvec);
	csr_write(CSR_SIE, 		context->sie);
	csr_write(CSR_SSCRATCH, context->sscratch);
}

// debug
__unused void dump_enclave_context(u64 eid)
{
	enclave_context_t *context = get_context_by_eid(eid);

	show(eid);

	sbi_debug("csr context:\n");
	show(context->mepc);
	show(context->mstatus);
	show(context->medeleg);
	show(context->mideleg);

	show(context->sepc);
	show(context->sstatus);
	show(context->satp);
	show(context->stvec);
	show(context->sie);
	show(context->sscratch);

#ifdef EBI_DEBUG
	sbi_printf("register dump:\n");
	for (int i = 1; i < CTX_INDEX_MAX; i++) {
		sbi_printf("x%d:\t0x%016lx\t", i, context->regs[i]);

		if (i % 3 == 0)
			sbi_printf("\n");
	}
	sbi_printf("\n");
#endif
}

static void save_context(u64 eid, struct sbi_trap_regs *regs)
{
	save_umode_context(eid, regs);
	save_csr_context(eid, regs);

	dump_enclave_context(eid);
}

static void restore_context(u64 eid, struct sbi_trap_regs *regs)
{
	restore_umode_context(eid, regs);
	restore_csr_context(eid, regs);

	dump_enclave_context(eid);
}

static void enclave_switch(
	u64 last_eid,
	u64 next_eid,
	struct sbi_trap_regs *regs)
{
	u32 hart_id = current_hartid();

	save_context(last_eid, regs);
	restore_context(next_eid, regs);

	// pmp_switch();

	// TODO: consider multi-core cases
	hartid_to_eid[hart_id] = next_eid;

	if (last_eid != HOST_EID)
		set_enclave_hartid(last_eid, HARTID_OFFLINE);
	if (next_eid != HOST_EID)
		set_enclave_hartid(next_eid, hart_id);
}

// debug, tmp
__unused static void hexdump(paddr_t addr, usize len)
{
#ifdef EBI_DEBUG
	const u8 group_size = 4;
	u32 *ptr = (u32 *)addr;
	for (int i = 0; i < len; i += group_size * sizeof(u32),
		ptr += group_size) {

		sbi_printf("%p:\t", ptr);
		for (int j = 0; j < group_size - 1; j++)
			sbi_printf("0x%08x\t", ptr[j]);
		sbi_printf("0x%08x\n", ptr[group_size - 1]);
	}
#endif
}

/** allocate eid, allocate primary partition
 * load s mode payload (emod_manager),
 * set initial context
*/
static boot_info_t create_enclave()
{
	u64 eid = allocate_free_eid();
	paddr_t enclave_pa_start;
	usize	smode_payload_size;
	enclave_context_t *context;

	if (eid == 0)
		panic("no free enclave!\n");

	show(eid);

	enclave_pa_start = alloc_partitions_for_enclave();
	show(enclave_pa_start);

	smode_payload_size = load_smode_payload(enclave_pa_start);

	context = get_context_by_eid(eid);
	*context = get_init_context(enclave_pa_start);

	set_enclave_status(eid, ENCLAVE_INIT);

	return (boot_info_t) {
		.eid 					= eid,
		.smode_payload_pa_start	= enclave_pa_start,
		.smode_payload_size		= smode_payload_size
	};
}

static void enter_enclave(u64 eid)
{
	return;
}

static void suspend_enclave(u64 eid)
{
	set_enclave_status(eid, ENCLAVE_IDLE);
}

static void resume_enclave(u64 eid)
{
	set_enclave_status(eid, ENCLAVE_RUN);
}

int ebi_create_handler(struct sbi_trap_regs* regs)
{
	u32 hartid = current_hartid();
	u64 current_eid = hartid_to_eid[hartid];

	if (current_eid != HOST_EID)
		panic("Error: enclaves must be created from host!\n");

	boot_info_t boot_info = create_enclave();
	show(boot_info.eid);

	enclave_switch(HOST_EID, boot_info.eid, regs);

	regs->a0 = boot_info.eid;
	regs->a1 = boot_info.smode_payload_pa_start;
	regs->a2 = boot_info.smode_payload_size;

	return 0;
}

/**
 * a0: eid
 * a1: argc
 * a2: argv
 */
int ebi_enter_handler(struct sbi_trap_regs* regs)
{

	return 0;
}

int ebi_suspend_handler(struct sbi_trap_regs* regs)
{
	u32 hartid = current_hartid();
	u64 current_eid = hartid_to_eid[hartid];

	if (current_eid == HOST_EID)
		panic("Error: host cannot be suspended!\n");

	suspend_enclave(current_eid);
	enclave_switch(current_eid, HOST_EID, regs);

	return 0;
}

int ebi_resume_handler(struct sbi_trap_regs* regs)
{
	return 0;
}