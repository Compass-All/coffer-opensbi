#ifndef EBI_EMOD_H
#define EBI_EMOD_H

#include <sbi/sbi_list.h>
#include <types.h>

typedef struct {
    paddr_t emod_pa_start;
    size_t emod_size;

    uint64_t holder;

    struct sbi_dlist entry;
    struct sbi_dlist waiting_list;
} emod_t;

struct sbi_dlist* get_emod_list(void);
int emod_register(emod_t* emod);
emod_t* find_matching_emod(ulong addr);
int emod_init(void);

#endif