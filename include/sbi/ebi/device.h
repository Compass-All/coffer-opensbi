#ifndef EBI_DEVICE_H
#define EBI_DEVICE_H

#include <sbi/sbi_list.h>
#include <types.h>

typedef struct {
    uint64_t id;

    paddr_t pa_start;
    size_t size;

    volatile uint64_t holder;

    struct sbi_dlist entry;
    struct sbi_dlist waiting_list;
} device_t;

struct sbi_dlist* get_device_list(void);
void release_device_list(void);
int device_register(device_t* device);
device_t* find_matching_device(paddr_t pa);
int device_init(void);

#endif