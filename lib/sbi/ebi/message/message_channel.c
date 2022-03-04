#include <sbi/ebi/message_channel.h>
#include <message/message.h>
#include <sbi/ebi/ebi_common.h>
#include <sbi/ebi/ebi_error.h>
#include <sbi/ebi/sm.h>
#include <sbi/ebi/memutil.h>
#include <sbi/sbi_string.h>
#include <sbi/riscv_asm.h>

// deprecated, to be replaced
static paddr_t get_pa(pte_t* root, vaddr_t va)
{
    uintptr_t l[] = { (va & MASK_L2) >> 30, (va & MASK_L1) >> 21,
        (va & MASK_L0) >> 12 };
    pte_t tmp_entry;
    uintptr_t tmp;
    int i = 0;
    while (1) {
        tmp_entry = root[l[i]];
        if (!tmp_entry.pte_v) {
            // sbi_error("Invalid\n");
            return 0;
        }
        if ((tmp_entry.pte_r | tmp_entry.pte_w | tmp_entry.pte_x)) {
            break;
        }
        tmp = tmp_entry.ppn << 12;
        root = (pte_t*)(tmp);
        i++;
    }
    if (i == 2)
        return (tmp_entry.ppn << 12) | (va & 0xfff);
    else if (i == 1)
        return (tmp_entry.ppn >> 9) << 21 | (va & 0x1fffff);
    else {
        return 0;
    }
}

static void show_message_channel(message_channel_t *channel)
{
	if (!channel) {
		sbi_error("Null Pointer: channel!\n");
		return;
	}

	sbi_debug("Channel status: %s\n",
		(channel->status == MESSAGE_CHANNEL_UNINIT) ? 
		"UNINIT" :
		"WAIT"
	);
	sbi_debug("Channel sender: 0x%lx\n", channel->sender_eid);
	sbi_debug("Channel receiver: 0x%lx\n", channel->receiver_eid);
	sbi_debug("Channel tx_addr: 0x%lx\n", channel->tx_addr);
	sbi_debug("Channel rx_addr: 0x%lx\n", channel->rx_addr);
	sbi_debug("Channel rx_pt_root: 0x%lx\n", channel->rx_pt_root);
	sbi_debug("Channel len: 0x%lx\n", channel->len);
}

int init_message_channel(
	message_channel_t *channel,
	u64 sender_eid,
	u64 receiver_eid,
	vaddr_t rx_addr,
	paddr_t rx_pt_root,
	usize len
)
{
	if (!channel) {
		sbi_error("Null Pointer: channel!\n");
		return EBI_NULL_POINTER;
	}

	if (channel->status != MESSAGE_CHANNEL_UNINIT) {
		sbi_error("Channel already initialized!\n");
		show_message_channel(channel);
	}

	channel->sender_eid = sender_eid;
	channel->receiver_eid = receiver_eid;
	channel->rx_addr = rx_addr;
	channel->rx_pt_root = rx_pt_root;
	channel->len = len;
	channel->status = MESSAGE_CHANNEL_WAIT;

	sbi_debug("Message Channel initialized!\n");
	show_message_channel(channel);

	return EBI_SUCCESS;
}

// TODO: Check PADDR Sanity
static int copy_message(message_channel_t *channel)
{
	// copy from user with tx_addr
	// copy to pa of rx_addr

	// test with va == pa, to be completed!
	paddr_t rx_paddr;
	if (channel->rx_pt_root)
		rx_paddr = get_pa((pte_t *)channel->rx_pt_root, channel->rx_addr);
	else
		rx_paddr = (paddr_t)channel->rx_addr;

	if (csr_read(CSR_SATP)) { // MMU on
		copy_from_user(rx_paddr, channel->tx_addr, channel->len);
	} else { // MMU off
		sbi_memcpy((void *)rx_paddr, (void *)channel->tx_addr, channel->len);
	}

	sbi_debug("Message Copied!\n");

	return EBI_SUCCESS;
}

// caller should make sure channel is not NULL !
void clear_channel(message_channel_t *channel)
{
	channel->sender_eid = 0;
	channel->receiver_eid = 0;
	channel->tx_addr = 0;
	channel->rx_addr = 0;
	channel->rx_pt_root = 0;
	channel->len = 0;
	channel->status = MESSAGE_CHANNEL_UNINIT;
}

int finish_channel(
	message_channel_t *channel,
	vaddr_t tx_addr,
	usize len
)
{
	int ret = 0;

	if (!channel) {
		sbi_error("Null Pointer: channel!\n");
		return EBI_NULL_POINTER;
	}

	if (channel->status != MESSAGE_CHANNEL_WAIT) {
		sbi_error("Channel not initialized!\n");
		return EBI_FAILED;
	}

	// sent message is longer than expected
	if (len > channel->len) {
		sbi_error("Message longer than expected\n");
		clear_channel(channel);
		return EBI_OVERFLOW;
	}
	channel->len = len;
	channel->tx_addr = tx_addr;

	ret = copy_message(channel);
	if (ret == 0)
		ret = channel->len; // return message length

	clear_channel(channel);

	return ret;
}
