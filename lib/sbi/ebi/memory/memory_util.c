#include <enclave/eid.h>
#include <sbi/ebi/ebi_debug.h>
#include <sbi/ebi/memory_util.h>
#include <sbi/sbi_unpriv.h>
#include <util/gnu_attribute.h>

static pte_t* get_pte(pte_t* root, uintptr_t va)
{
#define MASK_OFFSET 0xfff
#define MASK_L0 0x1ff000
#define MASK_L1 0x3fe00000
#define MASK_L2 0x7fc0000000
    uintptr_t layer_offset[] = { (va & MASK_L2) >> 30, (va & MASK_L1) >> 21,
        (va & MASK_L0) >> 12 };
    pte_t* tmp_entry;
    int i;
    for (i = 0; i < 3; ++i) {
        tmp_entry = &root[layer_offset[i]];
        if (!tmp_entry || !tmp_entry->v) {
            return NULL;
        }
        if ((tmp_entry->r | tmp_entry->w | tmp_entry->x)) {
            return tmp_entry;
        }
        root = (pte_t*)((uintptr_t)tmp_entry->ppn << PAGE_SHIFT);
    }
    return NULL;
}

int copy_from_user(
    paddr_t maddr,
    vaddr_t uaddr,
    usize size)
{
    __unused struct sbi_trap_info _;
    while (size > 0) {
        if (size >= 8) {
            *(uint64_t*)maddr = sbi_load_u64((uint64_t*)uaddr, &_);
            maddr += 8;
            uaddr += 8;
            size -= 8;
        } else if (size >= 4) {
            *(uint32_t*)maddr = sbi_load_u32((uint32_t*)uaddr, &_);
            maddr += 4;
            uaddr += 4;
            size -= 4;
        } else if (size >= 2) {
            *(uint16_t*)maddr = sbi_load_u16((uint16_t*)uaddr, &_);
            maddr += 2;
            uaddr += 2;
            size -= 2;
        } else {
            *(uint8_t*)maddr = sbi_load_u8((uint8_t*)uaddr, &_);
            ++maddr;
            ++uaddr;
            --size;
        }
        if (_.cause) {
            sbi_error("Copy failed at 0x%lx, cause = 0x%lx\n", maddr, _.cause);
            return -1;
        }
    }
    return 0;
}

void* get_pt_root(void)
{
    return (void*)((csr_read(satp) & 0xFFFFFFFFFFF) << 12);
}

paddr_t get_pa(pte_t* table_root, vaddr_t va)
{
    sv39_vaddr_t vaddr = va_to_sv39(va);
    pte_t* pte = get_pte(table_root, va);
    if (!pte)
        return 0;
    return (pte->ppn << PAGE_SHIFT) + vaddr.offset;
}