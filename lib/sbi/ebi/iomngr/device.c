#include <sbi/ebi/ebi_error.h>
#include <sbi/ebi/device.h>
#include <sbi/ebi/sm.h>

static SBI_LIST_HEAD(device_list);

struct sbi_dlist* get_device_list(void)
{
    return &device_list;
}

int device_register(device_t* device)
{
    device_t* m;

    if (!device) {
        return EBI_NULL_POINTER;
    }

    sbi_list_for_each_entry(m, &device_list, entry)
    {
        if (device->pa_start < m->pa_start + m->size
            && m->pa_start < device->pa_start + device->size) {
            // Overlap!
            return EBI_INVALID_VAL;
        }
    }

    SBI_INIT_LIST_HEAD(&device->entry);
    SBI_INIT_LIST_HEAD(&device->waiting_list);
    sbi_list_add_tail(&device->entry, &device_list);

    return EBI_SUCCESS;
}

device_t* find_matching_device(ulong addr)
{
    device_t *m, *ret = NULL;

    sbi_list_for_each_entry(m, &device_list, entry)
    {
        if (addr >= m->pa_start && addr < m->pa_start + m->size) {
            ret = m;
            break;
        }
    }

    return ret;
}

int device_init(void)
{
    int rc;
    rc = 0; // TODO register device here
    return rc;
}