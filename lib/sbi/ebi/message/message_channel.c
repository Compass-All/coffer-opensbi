#include <types.h>
#include <sbi/ebi/message_channel.h>
#include <sbi/ebi/enclave.h>
#include <sbi/ebi/ebi_debug.h>
#include <sbi/sbi_system.h>
#include <sbi/ebi/memory_util.h>
#include <sbi/riscv_asm.h>
#include <memory/page_table.h>
#include <enclave/eid.h>

typedef struct {
	vaddr_t tx_vaddr;
	paddr_t rx_paddr;

	usize len;

#define MESSAGE_CHANNEL_IDLE	0
#define MESSAGE_CHANNEL_INUSE	1
	u8 status;
} message_channel_t;

#define CHANNEL_TYPE_TX	0
#define CHANNEL_TYPE_RX	1

static message_channel_t rx_channel[NUM_ENCLAVE + 1];
static message_channel_t tx_channel[NUM_ENCLAVE + 1];

static message_channel_t *get_message_channel(u64 eid, u8	type)
{
	if (eid > NUM_ENCLAVE)
		panic("Invalid eid\n");

	message_channel_t *channel = NULL;

	if (type == CHANNEL_TYPE_RX) {
		channel = &rx_channel[eid];
	} else if (type == CHANNEL_TYPE_TX) {
		channel = &tx_channel[eid];
	} else
		panic("Invalid channel type\n");
	
	return channel;
}

static void start_message_channel(
	u64		eid,
	u8		type,
	paddr_t rx_paddr,
	usize	len
)
{
	message_channel_t *channel = get_message_channel(eid, type);

	show(eid); show(type); show(rx_paddr); show(len);

	if (channel->status != MESSAGE_CHANNEL_IDLE) {
		sbi_error("channel already in use\n");
		return;
	}

	channel->rx_paddr	= rx_paddr;
	channel->len		= len;
	channel->status		= MESSAGE_CHANNEL_INUSE;
}

static int copy_message(message_channel_t *channel)
{
	int ret = copy_from_user(
		channel->rx_paddr,
		channel->tx_vaddr,
		channel->len
	);

	show(channel->len);

	return ret;
}
static void reset_channel(message_channel_t *channel)
{
	channel->tx_vaddr	= 0;
	channel->rx_paddr 	= 0;
	channel->len 		= 0;
	channel->status		= MESSAGE_CHANNEL_IDLE;
}

static void finish_message_channel(
	u64		eid,
	u8		type,
	vaddr_t	tx_vaddr,
	usize	len
)
{
	message_channel_t *channel = get_message_channel(eid, type);

	show(eid); show(type); show(tx_vaddr); show(len);

	if (channel->status != MESSAGE_CHANNEL_INUSE) {
		sbi_error("channel not started\n");
		return;
	}

	if (len > channel->len) {
		sbi_error("message longer than expected!\n");
		return;
	}

	channel->tx_vaddr	= tx_vaddr;
	channel->len		= len;

	int ret = copy_message(channel);
	if (ret)
		panic("Message copy error\n");

	reset_channel(channel);
}

// tmp
static pte_t* get_pte(pte_t* root, uintptr_t va)
{
#define MASK_OFFSET 0xfff
#define MASK_L0 0x1ff000
#define MASK_L1 0x3fe00000
#define MASK_L2 0x7fc0000000
    uintptr_t layer_offset[] = { (va & MASK_L2) >> 30, (va & MASK_L1) >> 21,
        (va & MASK_L0) >> 12 };
    pte_t* tmp_entry;
	// show(layer_offset[0]);
	// show(layer_offset[1]);
	// show(layer_offset[2]);
    int i;
    for (i = 0; i < 3; ++i) {
        tmp_entry = &root[layer_offset[i]];
		// show(i);
		// show(tmp_entry);
		// if (tmp_entry) {
		// 	show(tmp_entry->v);
		// 	show(tmp_entry->r);
		// 	show(tmp_entry->w);
		// 	show(tmp_entry->x);
		// 	show(tmp_entry->u);
		// 	show(tmp_entry->g);
		// 	show(tmp_entry->a);
		// 	show(tmp_entry->d);
		// 	show(tmp_entry->ppn);
		// }
		if (!tmp_entry || !tmp_entry->v) {
            return NULL;
        }
        if ((tmp_entry->r | tmp_entry->w | tmp_entry->x)) {
            return tmp_entry;
        }
        root = (pte_t*)((uintptr_t)tmp_entry->ppn << PAGE_SHIFT);
    }
    return NULL;
}

// tmp
// static 
paddr_t get_pa(pte_t *table_root, vaddr_t va)
{
	sv39_vaddr_t vaddr = va_to_sv39(va);
	pte_t* pte = get_pte(table_root, va);
	if (!pte)
		return 0;
	return (pte->ppn << PAGE_SHIFT) + vaddr.offset;
}

static int check_privilege_mode()
{
	u64 mstatus = csr_read(CSR_MSTATUS);
	u64 mpp 	= (mstatus & (0b11UL << MSTATUS_MPP_SHIFT))
					>> MSTATUS_MPP_SHIFT;

	show(mpp);

	if (mpp != 1UL)
		panic("Message channel cannot be started in U mode enclave\n");

	return 0;
}

int ebi_listen_message_handler(struct sbi_trap_regs* regs)
{
	u64		eid			= regs->a0;
	vaddr_t rx_vaddr	= regs->a1;
	usize	len			= regs->a2;
	paddr_t rx_paddr;

	u64 current_eid = get_current_eid();

	if (current_eid != HOST_EID)
		check_privilege_mode();

	u8 type;
	if (current_eid == HOST_EID) {
		type = CHANNEL_TYPE_TX;
	} else {
		type = CHANNEL_TYPE_RX;
		eid = current_eid;
	}

	u64 satp = csr_read(CSR_SATP);
	pte_t *page_table_root = (pte_t *)((satp << 20) >> 8);
	if (satp == 0)
		panic("Message can only be copied when MMU is on\n");
    rx_paddr = get_pa(page_table_root, rx_vaddr);

	start_message_channel(
		eid,
		type,
		rx_paddr,
		len
	);

	return 0;
}

int ebi_send_message_handler(struct sbi_trap_regs* regs)
{
	u64 	eid			= regs->a0;
	vaddr_t tx_vaddr	= regs->a1;
	usize	len			= regs->a2;

	u64 current_eid = get_current_eid();

	u8 type;
	if (current_eid == HOST_EID) {
		type = CHANNEL_TYPE_RX;
	} else {
		type = CHANNEL_TYPE_TX;
		eid = current_eid;
	}

	finish_message_channel(
		eid,
		type,
		tx_vaddr,
		len
	);

	return 0;
}

int ebi_stop_listen_handler(struct sbi_trap_regs* regs)
{
	u64 eid = regs->a0;

	u64 current_eid = get_current_eid();

	message_channel_t *channel;
	if (current_eid == HOST_EID)
		channel = get_message_channel(eid, CHANNEL_TYPE_TX);
	else 
		channel = get_message_channel(current_eid, CHANNEL_TYPE_RX);

	reset_channel(channel);

	return 0;
}