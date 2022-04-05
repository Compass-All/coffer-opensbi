#include <sbi/ebi/sm.h>
#include <sbi/ebi/enclave.h>
#include <sbi/sbi_ecall.h>
#include <sbi/sbi_ipi.h>
#include <sbi/ebi/ebi_debug.h>

int init_sm()
{
	int rc;

	init_enclave_desc();

	// init_memory_pool();

    rc = sbi_ecall_register_extension(&ecall_ebi);
    if (rc) {
        return rc;
    }

    // rc = sbi_ipi_event_create(&ipi_ebi_suspend_ops);
    // if (rc < 0) {
    //     return rc;
    // }
    // ipi_ebi_suspend_event = rc;

    // rc = sbi_ipi_event_create(&ipi_ebi_resume_ops);
    // if (rc < 0) {
    //     return rc;
    // }
    // ipi_ebi_resume_event = rc;

    sbi_debug("enclaves init successfully!\n");

	return 0;
}