#include <sbi/ebi/message/message_channel.h>
#include <sbi/ebi/enclave/enclave.h>
#include <types.h>

typedef struct {
	u64 sender_eid;
	u64 receiver_eid;

	vaddr_t tx_vaddr;
	paddr_t rx_paddr;

	usize len;

#define MESSAGE_CHANNEL_UNINIT	0
#define MESSAGE_CHANNEL_WAIT	1
	u8 status;
} message_channel_t;

static message_channel_t rx_channel[NUM_ENCLAVE];
static message_channel_t tx_channel[NUM_ENCLAVE];


