#pragma once

#include <types.h>

void enclave_add_region(usize eid, paddr_t pa, usize size);
int enclave_hit_region(usize eid, paddr_t pa);
void enclave_migrate_region(usize eid, paddr_t src_pa, paddr_t dst_pa);
void free_enclave_regions(usize eid);
void init_regions();