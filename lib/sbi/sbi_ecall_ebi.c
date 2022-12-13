#include <sbi/ebi/ebi_debug.h>
#include <ebi_ecall.h>
#include <sbi/riscv_asm.h>
#include <sbi/sbi_console.h>
#include <sbi/sbi_ecall.h>
#include <sbi/sbi_ecall_interface.h>
#include <sbi/sbi_error.h>
#include <sbi/sbi_trap.h>
#include <sbi/sbi_version.h>
#include <sbi/sbi_system.h>
#include <sbi/ebi/enclave.h>
#include <sbi/ebi/partition_pool.h>
#include <sbi/ebi/message_channel.h>
#include <sbi/ebi/pmp.h>
#include <sbi/ebi/ipi.h>
#include <sbi/ebi/memngr.h>
#include <sbi/ebi/region.h>
#include <sbi/ebi/eval.h>

static int sbi_ecall_ebi_handler(
    unsigned long           extid,
    unsigned long           funcid,
    struct sbi_trap_regs*   regs,
    unsigned long*          out_val,
    struct sbi_trap_info*   out_trap
)
{
    static bool first_time = true;
    int ret = 0;
    __unused u64 eid = get_current_eid();
    show(funcid);
    show(get_current_mpp());

    if (unlikely(first_time)) {
        ipi_send_ebi_postboot_init(-1);
        first_time = false;
    }

    regs->mepc += 4;

    switch (funcid) {
    case SBI_EXT_EBI_RESET:
        sbi_debug("SBI_EXT_EBI_RESET\n");
        ret = ebi_reset_handler(regs);
        break;

    case SBI_EXT_EBI_CREATE:
        sbi_debug("SBI_EXT_EBI_CREATE\n");
        ret = ebi_create_handler(regs);
        break;

    case SBI_EXT_EBI_ENTER:
        sbi_debug("SBI_EXT_EBI_ENTER\n");
        ret = ebi_enter_handler(regs);
        break;

    case SBI_EXT_EBI_EXIT:
        sbi_debug("SBI_EXT_EBI_EXIT\n");
        ret = ebi_exit_handler(regs);
        break;

    case SBI_EXT_EBI_SUSPEND:
        sbi_debug("SBI_EXT_EBI_SUSPEND\n");
        ret = ebi_suspend_handler(regs);
        break;

    case SBI_EXT_EBI_RESUME:
        sbi_debug("SBI_EXT_EBI_RESUME\n");
        ret = ebi_resume_handler(regs);
        break;

    case SBI_EXT_EBI_MEM_ALLOC:
        sbi_debug("SBI_EXT_EBI_MEM_ALLOC\n");
        START_TIMER(mem_alloc, eid);
        ret = ebi_mem_alloc_handler(regs);
        STOP_TIMER(mem_alloc, eid);
        break;

    case SBI_EXT_EBI_ADDR_RECORD:
        sbi_debug("SBI_EXT_EBI_ADDR_RECORD\n");
        ret = ebi_addr_record_handler(regs);
        break;

    case SBI_EXT_EBI_LISTEN_MESSAGE:
        sbi_debug("SBI_EXT_EBI_LISTEN_MESSAGE\n");
        ret = ebi_listen_message_handler(regs);
        break;
    
    case SBI_EXT_EBI_SEND_MESSAGE:
        sbi_debug("SBI_EXT_EBI_SEND_MESSAGE\n");
        ret = ebi_send_message_handler(regs);
        break;

    case SBI_EXT_EBI_STOP_LISTEN:
        sbi_debug("SBI_EXT_EBI_STOP_LISTEN\n");
        ret = ebi_stop_listen_handler(regs);
        break;

    case SBI_EXT_EBI_DEBUG_DUMP_STATUS:
    	// stop_other_harts();
        ret = dump_enclave_status();
        // resume_other_harts();
        break;
    
    case SBI_EXT_EBI_DEBUG_DUMP_OWNERSHIP:
    	// stop_other_harts();
        dump_partition_ownership();
        // resume_other_harts();
        break;
    
    case SBI_EXT_EBI_DEBUG_DUMP_PMP:
    	// stop_other_harts();
        __pmp_dump();
        // resume_other_harts();
        break;

    case SBI_EXT_EBI_DEBUG_DUMP_REGION:
        // stop_other_harts();
        dump_region();
        // resume_other_harts();
        break;

    case 0x1234:
        regs->a0 = (u64)current_hartid();
        break;

    case 0x12345:
        // sbi_DEBUG(
        //     "Enclave %lu: "
        //     "interrupt: %lu,\t"
        //     "syscall: %lu,\t"
        //     "module: %lu\n",
        //     get_current_eid(),
        //     regs->a0,
        //     regs->a1,
        //     regs->a2
        // );
        sbi_DEBUG(
            "Enclave %lu: "
            "%lu,"
            "%lu,"
            "%lu\n",
            get_current_eid(),
            regs->a0,
            regs->a1,
            regs->a2
        );
        break;

    case SBI_EXT_EBI_GET_EID:
        regs->a0 = (u64)get_current_eid();
        break;

	default:
		sbi_error("Unknown extension ID: %lu\n", funcid);
		ret = SBI_ERR_NOT_SUPPORTED;
	}

    regs->mepc -= 4;

    return ret;
}

typedef int (*handler_t) (
    unsigned long           extid,
    unsigned long           funcid,
    struct sbi_trap_regs    *regs,
    unsigned long           *out_val,
    struct sbi_trap_info    *out_trap
);

struct sbi_ecall_extension ecall_ebi = {
    .extid_start    = SBI_EXT_EBI,
    .extid_end      = SBI_EXT_EBI,
    .handle         = (handler_t)sbi_ecall_ebi_handler,
};
