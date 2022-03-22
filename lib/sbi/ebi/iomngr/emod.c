#include <sbi/ebi/ebi_error.h>
#include <sbi/ebi/emod.h>
#include <sbi/ebi/sm.h>

static SBI_LIST_HEAD(emod_list);

struct sbi_dlist* get_emod_list(void)
{
    return &emod_list;
}

int emod_register(emod_t* emod)
{
    emod_t* m;

    if (!emod) {
        return EBI_NULL_POINTER;
    }

    sbi_list_for_each_entry(m, &emod_list, entry)
    {
        if (emod->emod_pa_start < m->emod_pa_start + m->emod_size
            && m->emod_pa_start < emod->emod_pa_start + emod->emod_size) {
            // Overlap!
            return EBI_INVALID_VAL;
        }
    }

    SBI_INIT_LIST_HEAD(&emod->entry);
    SBI_INIT_LIST_HEAD(&emod->waiting_list);
    sbi_list_add_tail(&emod->entry, &emod_list);

    return EBI_SUCCESS;
}

emod_t* find_matching_emod(ulong addr)
{
    emod_t *m, *ret = NULL;

    sbi_list_for_each_entry(m, &emod_list, entry)
    {
        if (addr >= m->emod_pa_start && addr < m->emod_pa_start + m->emod_size) {
            ret = m;
            break;
        }
    }

    return ret;
}

int emod_init(void)
{
    int rc;
    rc = 0; // TODO register emod here
    return rc;
}