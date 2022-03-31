// #pragma once

// #include <types.h>

// // interfaces
// void init_enclave_desc();



// // create_enclave
// /**
//  * @brief create_enclave
//  * - allocate enclave id
//  * - allocate primary partition
//  * - go to s mode and init the enclave (page table setup)
//  */

// // enter_enclave
// /**
//  * @brief enter_enclave
//  * @param eid
//  * @param host_payload_vaddr
//  * @param argc
//  * @param argv
//  * 
//  * - allocate payload partition
//  * - copy elf into the partition
//  * - go to s mode:
//  * 		- load elf
//  * 		- setup user sp
//  * 		- ...
//  */

// // exit_enclave
// /**
//  * @brief exit_enclave
//  * @param eid
//  * @return ret
//  */

// // suspend_enclave
// /**
//  * @brief suspend_enclave
//  * @param eid
//  */

// // resume_enclave
// /**
//  * @brief resume_enclave
//  * @param eid
//  */