#include <sbi/ebi/ebi_error.h>
#include <sbi/ebi/device.h>
#include <sbi/ebi/sm.h>
#include <sbi/riscv_locks.h>

static spinlock_t device_lock;
static SBI_LIST_HEAD(device_list);
static uint64_t device_num = 0;

struct sbi_dlist* get_device_list(void)
{
    spin_lock(&device_lock);
    return &device_list;
}

void release_device_list(void)
{
    spin_unlock(&device_lock);
}

int device_register(device_t* device)
{
    device_t* d;

    if (!device) {
        return EBI_NULL_POINTER;
    }

    sbi_list_for_each_entry(d, &device_list, entry)
    {
        if (device->pa_start < d->pa_start + d->size
            && d->pa_start < device->pa_start + device->size) {
            // Overlap!
            return EBI_INVALID_VAL;
        }
    }

    device->id = device_num++;
    SBI_INIT_LIST_HEAD(&device->entry);
    SBI_INIT_LIST_HEAD(&device->waiting_list);
    sbi_list_add_tail(&device->entry, &device_list);

    return EBI_SUCCESS;
}

device_t* find_matching_device(paddr_t pa)
{
    device_t *d, *ret = NULL;
    sbi_debug("addr: %lx\n", pa);

    spin_lock(&device_lock);
    sbi_list_for_each_entry(d, &device_list, entry)
    {
        sbi_debug("[%lu] d->pa_start: %lx, d->size: %lx\n", d->id, d->pa_start, d->size);
        if (pa >= d->pa_start && pa < d->pa_start + d->size) {
            ret = d;
            break;
        }
    }
    spin_unlock(&device_lock);

    return ret;
}

////// DEBUG //////
device_t test = {
    .pa_start = 0x140000000,
    .size = 0x200000,
};
//////       //////

int device_init(void)
{
    int rc = 0;
    // TODO register device here

    rc = device_register(&test);

    SPIN_LOCK_INIT(&device_lock);
    return rc;
}