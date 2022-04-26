#pragma once
#include <types.h>

int copy_from_user(paddr_t maddr, vaddr_t uaddr, usize size);