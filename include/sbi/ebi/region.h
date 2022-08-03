#pragma once

#include <types.h>
#include <util/gnu_attribute.h>

typedef struct {
	paddr_t pa;
	usize	size;
} region_info_t;

void enclave_add_region(usize eid, paddr_t pa, usize size);
int enclave_hit_region(usize eid, paddr_t pa);
void enclave_migrate_region(usize eid, paddr_t src_pa, paddr_t dst_pa);
void free_enclave_regions(usize eid);
region_info_t lookup_region(usize eid, usize cnt);
usize get_enclave_region_num(usize eid);
region_info_t get_smallest_region(usize eid);
void init_regions();

__unused void dump_region(usize eid);