#include <sbi/ebi/memory_util.h>
#include <sbi/sbi_unpriv.h>
#include <util/gnu_attribute.h>
#include <sbi/sbi_trap.h>
#include <sbi/ebi/ebi_debug.h>

int copy_from_user(
	paddr_t maddr,
	vaddr_t uaddr,
	usize 	size
)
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
            sbi_error("Copy failed at 0x%lx\n", maddr);
            return -1;
        }
    }
    return 0;
}