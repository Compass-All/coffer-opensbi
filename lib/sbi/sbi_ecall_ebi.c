#include <ebi_ecall.h>
#include <sbi/ebi/memutil.h>
#include <sbi/ebi/pmp.h>
#include <sbi/ebi/sm.h>
#include <sbi/ebi/modmngr.h>
#include <sbi/riscv_asm.h>
#include <sbi/sbi_console.h>
#include <sbi/sbi_ecall.h>
#include <sbi/sbi_ecall_interface.h>
#include <sbi/sbi_error.h>
#include <sbi/sbi_trap.h>
#include <sbi/sbi_version.h>
#include <sbi/ebi/message_channel.h>
#include <driver/driver.h>

extern char _base_start, _base_end;
extern char _enclave_start, _enclave_end;

static int hartid_to_eid(int hartid)
{
    return enclave_on_core[hartid];
}

static int sbi_ecall_ebi_handler(unsigned long extid, unsigned long funcid,
    struct sbi_trap_regs* regs,
    unsigned long* out_val,
    struct sbi_trap_info* out_trap)
{
    int ret = 0;
    ulong core = current_hartid();
    int eid = hartid_to_eid(core);
    enclave_ctx_t* ectx = &enclaves[eid];
    uintptr_t va, pa, n_partitions;

    switch (funcid) {
    case SBI_EXT_EBI_CREATE:
        sbi_debug("SBI_EXT_EBI_CREATE\n");
        sbi_debug("extid = %lu, funcid = 0x%lx, args[0] = 0x%lx, args[1] = 0x%lx, core = %lu\n",
            extid, funcid, regs->a0, regs->a1, core);
        ret = create_enclave(regs);
        // sbi_debug("after create_enclave\n");
        // sbi_debug("regs->a1 = %lx\n", regs->a1);
        // sbi_debug("regs->a2 = %lx\n", regs->a2);
        // sbi_debug("regs->a3 = %lx\n", regs->a3);
        // sbi_debug("regs->a4 = %lx\n", regs->a4);
        // sbi_debug("regs->a5 = %lx\n", regs->a5);
        // sbi_debug("regs->a6 = %lx\n", regs->a6);
        // sbi_debug("mepc=%lx, mstatus=%lx\n", csr_read(CSR_MEPC),
        // 	  csr_read(CSR_MSTATUS));
        break;

    case SBI_EXT_EBI_ENTER:
        sbi_debug("enter\n");
        enter_enclave(regs);
        sbi_debug("back from enter_enclave\n");
        // sbi_debug("id = %lu, into->pa: 0x%lx\n", regs->a1, regs->a0);
        break;

    case SBI_EXT_EBI_EXIT:
        sbi_debug("enclave %lu exit\n", regs->a0);
        exit_enclave(regs);
        break;

    case SBI_EXT_EBI_SUSPEND:
        sbi_debug("suspend enclave %u\n", eid);
        ret = suspend_enclave(eid, regs);
        break;

    case SBI_EXT_EBI_RESUME:
        sbi_debug("resume enclave %lu\n", regs->a0);
        if (eid != 0) {
            sbi_error("should call resume from Linux\n");
            break;
        }
        // TODO(resume enclave on current core?)
        resume_enclave(regs->a0, regs);
        break;

    case SBI_EXT_EBI_MEM_ALLOC:
        sbi_debug("SBI_EXT_EBI_MEM_ALLOC\n");
        va = regs->a0;
        n_partitions = regs->a1;
        sbi_debug("n_partitions=%lu\n", n_partitions);
        // pa should be passed to enclave by regs
        pa = alloc_partitions_for_enclave(ectx, va, n_partitions);
        if (pa) {
            sbi_debug("pa: 0x%lx\n", pa);
            regs->a1 = pa;
            regs->a2 = PARTITION_SIZE * n_partitions;
            pmp_update(ectx);
        } else {
            sbi_error("allocation failed\n");
            regs->a1 = 0;
            regs->a2 = 0;
            ret = SBI_ERR_FAILED;
        }
        break;

    case SBI_EXT_EBI_MAP_REGISTER:
        sbi_debug("SBI_EXT_EBI_MAP_REGISTER\n");
        if (!regs->a0) {
            sbi_error("Invalid ecall, check input\n");
            ret = SBI_ERR_INVALID_PARAM;
            return ret;
        }
        addr_record_t *record = (addr_record_t *)regs->a0;
        ectx->pt_root_addr = record->pt_root_addr;
        ectx->inverse_map_addr = record->inverse_map_addr;
        ectx->lmap_offset_addr = record->lmap_offset_addr;
        ectx->module_table_addr = record->module_table_addr;
        break;

    case SBI_EXT_EBI_PUTS:
        sbi_printf("%s", (char*)regs->a0);
        break;

    case SBI_EXT_EBI_LISTEN_MESSAGE:
        ret = ebi_listen_message(ectx, regs->a0,
            (vaddr_t)regs->a1, (usize)regs->a2);
        break;
    
    case SBI_EXT_EBI_SEND_MESSAGE:
        ret = ebi_send_message(ectx, regs->a0,
            (vaddr_t)regs->a1, (usize)regs->a2);
        
        break;

    case SBI_EXT_EBI_STOP_LISTEN:
        ret = ebi_stop_listen(ectx, regs->a0);
        break;

	case SBI_EXT_EBI_MODULE_REGISTER:
		if (eid != 0) {
			sbi_error("Please register in the host OS\n");
			ret = SBI_ERR_INVALID_MODULE_REGISTER;
		}
		ret = extra_module_register(regs);
		break;
    
    case SBI_EXT_EBI_GET_TIME:
        regs->a0 = csr_read(CSR_TIME); // cannot use ret (type int)
        break;

    case 499:
        sbi_debug(
            "499 debug\n"
            "a0: 0x%lx\t""a1: 0x%lx\t""a2: 0x%lx\t""a3: 0x%lx\n",
            regs->a0, regs->a1, regs->a2, regs->a3
        );
        break;

    default:
        sbi_error("Unknown extension ID: %lu\n", funcid);
        ret = SBI_ERR_NOT_SUPPORTED;
    }

    return ret;
}

typedef int (*handler_t)(unsigned long extid, unsigned long funcid,
    struct sbi_trap_regs* regs, unsigned long* out_val,
    struct sbi_trap_info* out_trap);
struct sbi_ecall_extension ecall_ebi = {
    .extid_start = SBI_EXT_EBI,
    .extid_end = SBI_EXT_EBI,
    .handle = (handler_t)sbi_ecall_ebi_handler,
};
