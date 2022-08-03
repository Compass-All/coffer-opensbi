#include <enclave/eid.h>
#include <memory/memory.h>
#include <sbi/ebi/ebi_debug.h>
#include <sbi/ebi/enclave.h>
#include <sbi/ebi/partition_pool.h>
#include <sbi/ebi/pmp.h>
#include <sbi/riscv_asm.h>
#include <sbi/riscv_encoding.h>
#include <sbi/sbi_system.h>

/** Logical PMP
This C file aims to provide the following capabilities:
 1. generate logical PMP configurations according to
	enclave memory regions
 2. maintain enclave logical PMP contexts
 3. invoke low level PMP setters
*/

