#pragma once

#include <message/message.h>
#include <types.h>

typedef struct {
	u64 sender_eid;
	u64 receiver_eid;

	vaddr_t tx_addr;
	vaddr_t rx_addr;
	paddr_t rx_pt_root;

	usize len;

#define MESSAGE_CHANNEL_UNINIT	0
#define MESSAGE_CHANNEL_WAIT	1
	u8 status;
} message_channel_t;

int init_message_channel(message_channel_t *channel, u64 sender_eid,
	u64 receiver_eid, vaddr_t rx_addr, paddr_t rx_pt_root, usize len);
void clear_channel(message_channel_t *channel);
int finish_channel(message_channel_t *channel, vaddr_t tx_addr, usize len);