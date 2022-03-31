// // TODO: Consider page migration!!!

// #include <sbi/ebi/message_channel.h>
// #include <sbi/ebi/ebi_debug.h>
// #include <sbi/ebi/ebi_error.h>
// #include <sbi/ebi/sm.h>
// #include <sbi/ebi/memutil.h>
// #include <sbi/sbi_string.h>
// #include <sbi/riscv_asm.h>

// static void show_message_channel(message_channel_t *channel)
// {
// 	if (!channel) {
// 		sbi_error("Null Pointer: channel!\n");
// 		return;
// 	}

// 	sbi_debug("Channel status: %s\n",
// 		(channel->status == MESSAGE_CHANNEL_UNINIT) ? 
// 		"UNINIT" :
// 		"WAIT"
// 	);
// 	sbi_debug("Channel sender: 0x%lx\n", channel->sender_eid);
// 	sbi_debug("Channel receiver: 0x%lx\n", channel->receiver_eid);
// 	sbi_debug("Channel tx_vaddr: 0x%lx\n", channel->tx_vaddr);
// 	sbi_debug("Channel rx_paddr: 0x%lx\n", channel->rx_paddr);
// 	sbi_debug("Channel len: 0x%lx\n", channel->len);
// }

// int init_message_channel(
// 	message_channel_t *channel,
// 	u64 sender_eid,
// 	u64 receiver_eid,
// 	paddr_t rx_paddr,
// 	usize len
// )
// {
// 	if (!channel) {
// 		sbi_error("Null Pointer: channel!\n");
// 		return EBI_NULL_POINTER;
// 	}

// 	if (channel->status != MESSAGE_CHANNEL_UNINIT) {
// 		sbi_error("Channel already initialized!\n");
// 		show_message_channel(channel);
// 	}

// 	channel->sender_eid = sender_eid;
// 	channel->receiver_eid = receiver_eid;
// 	channel->rx_paddr = rx_paddr;
// 	channel->len = len;
// 	channel->status = MESSAGE_CHANNEL_WAIT;

// 	sbi_debug("Message Channel initialized!\n"
// 		"Enclave 0x%lx is listening to 0x%lx!\n",
// 		receiver_eid, sender_eid);
// 	show_message_channel(channel);

// 	return EBI_SUCCESS;
// }

// // TODO: Check PADDR Sanity
// // tx_vaddr of sender to rx_paddr of receiver
// static int copy_message(message_channel_t *channel)
// {
// 	copy_from_user(
// 		channel->rx_paddr,
// 		channel->tx_vaddr,
// 		channel->len
// 	);

// 	sbi_debug("Message Copied! len = 0x%lx\n", channel->len);

// 	return EBI_SUCCESS;
// }

// // caller should make sure channel is not NULL !
// void clear_channel(message_channel_t *channel)
// {
// 	channel->sender_eid = 0;
// 	channel->receiver_eid = 0;
// 	channel->tx_vaddr = 0;
// 	channel->rx_paddr = 0;
// 	channel->len = 0;
// 	channel->status = MESSAGE_CHANNEL_UNINIT;
// }

// int finish_channel(
// 	message_channel_t *channel,
// 	vaddr_t tx_vaddr,
// 	usize len
// )
// {
// 	int ret = 0;

// 	if (!channel) {
// 		sbi_error("Null Pointer: channel!\n");
// 		return EBI_NULL_POINTER;
// 	}

// 	if (channel->status != MESSAGE_CHANNEL_WAIT) {
// 		sbi_error("Channel not initialized!\n");
// 		return EBI_FAILED;
// 	}

// 	// sent message is longer than expected
// 	if (len > channel->len) {
// 		sbi_error("Message longer than expected\n");
// 		clear_channel(channel);
// 		return EBI_OVERFLOW;
// 	}
// 	channel->len = len;
// 	channel->tx_vaddr = tx_vaddr;

// 	sbi_debug("Message Channel ready to finish!\n"
// 		"Enclave 0x%lx is sending to 0x%lx!\n",
// 		channel->sender_eid, channel->receiver_eid);
// 	show_message_channel(channel);
// 	ret = copy_message(channel);

// 	clear_channel(channel);

// 	return ret;
// }
