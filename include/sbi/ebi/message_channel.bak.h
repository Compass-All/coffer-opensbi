// deprecated


// #pragma once

// #include <types.h>

// typedef struct {
// 	u64 sender_eid;
// 	u64 receiver_eid;

// 	vaddr_t tx_vaddr;
// 	paddr_t rx_paddr;

// 	usize len;

// #define MESSAGE_CHANNEL_UNINIT	0
// #define MESSAGE_CHANNEL_WAIT	1
// 	u8 status;
// } message_channel_t;

// int init_message_channel(message_channel_t *channel, u64 sender_eid,
// 	u64 receiver_eid, paddr_t rx_paddr, usize len);
// void clear_channel(message_channel_t *channel);
// int finish_channel(message_channel_t *channel, vaddr_t tx_vaddr, usize len);