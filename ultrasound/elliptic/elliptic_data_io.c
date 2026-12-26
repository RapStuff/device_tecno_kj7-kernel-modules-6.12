// SPDX-License-Identifier: GPL-2.0
/*
 * Elliptic Labs SCP IPI & shared DRAM transport (Linux 6.12 port)
 */

#include <linux/delay.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/kfifo.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <linux/types.h>

#include "elliptic_data_io.h"
#include "elliptic_device.h"
#include "elliptic_mixer_controls.h"

/* Minimal ABI declarations matching MTK 6.12 scp.ko & mtk_tinysys_ipi.ko */
struct mtk_ipi_device;
typedef int (*mtk_mbox_pin_cb_t)(unsigned int ipi_id, void *prdata,
				 void *data, unsigned int len);

extern struct mtk_ipi_device scp_ipidev;
extern int mtk_ipi_register(struct mtk_ipi_device *ipidev, int ipi_id,
			    mtk_mbox_pin_cb_t cb, void *prdata, void *msg);
extern int mtk_ipi_unregister(struct mtk_ipi_device *ipidev, int ipi_id);
extern int mtk_ipi_send(struct mtk_ipi_device *ipidev, int ipi_id,
			int opt, void *data, int len, int timeout);
extern phys_addr_t scp_get_reserve_mem_phys(unsigned int id);
extern phys_addr_t scp_get_reserve_mem_virt(unsigned int id);
extern phys_addr_t scp_get_reserve_mem_size(unsigned int id);

#define ELLIPTIC_IPI_FIFO_SIZE		320 /* 8 * 40 bytes */
#define ELLIPTIC_IPI_SEND_RETRIES	1000
#define MTK_IPI_SEND_WAIT		0
#define MTK_IPI_PIN_BUSY		(-6)

struct elliptic_debug_segment {
	uint64_t phys_addr;
	uint64_t virt_addr;
	uint64_t size;
	uint32_t active;
	uint32_t reserved;
} __packed;

static struct elliptic_debug_segment debug_segment;
static struct elliptic_ipi_host_msg host_message;
static DEFINE_MUTEX(host_msg_lock);

static struct elliptic_ipi_scp_msg usnd_ipi_receive;
static struct kfifo elliptic_ipi_handler_data;
static DEFINE_SPINLOCK(ipi_fifo_lock);
static struct tasklet_struct elliptic_ipi_tasklet;
static atomic_t ipi_tasklet_running = ATOMIC_INIT(0);
static uint16_t current_ipi_counter;
static unsigned char dram_temp_buffer[ELLIPTIC_DRAM_BUF_SIZE];

static struct elliptic_shared_data_block shared_data_blocks[] = {
	{ ELLIPTIC_OBJ_ID_CALIBRATION_DATA,
	  ELLIPTIC_CALIBRATION_DATA_SIZE,
	  elliptic_engine_calibration_data_cache },
	{ ELLIPTIC_OBJ_ID_VERSION_INFO,
	  ELLIPTIC_VERSION_INFO_SIZE,
	  elliptic_engine_version_cache },
	{ ELLIPTIC_OBJ_ID_BRANCH_INFO,
	  ELLIPTIC_BRANCH_INFO_SIZE,
	  elliptic_engine_branch_cache },
	{ ELLIPTIC_OBJ_ID_CALIBRATION_V2_DATA,
	  ELLIPTIC_CALIBRATION_V2_DATA_SIZE,
	  elliptic_engine_calibration_v2_data_cache },
	{ ELLIPTIC_OBJ_ID_DIAGNOSTICS_DATA,
	  ELLIPTIC_DIAGNOSTICS_DATA_SIZE,
	  elliptic_engine_diagnostics_data_cache },
	{ ELLIPTIC_OBJ_ID_TAG_INFO,
	  ELLIPTIC_TAG_INFO_SIZE,
	  elliptic_engine_tag_cache },
	{ ELLIPTIC_OBJ_ID_ML_DATA,
	  ELLIPTIC_ML_DATA_SIZE,
	  elliptic_engine_ml_data_cache },
	{ ELLIPTIC_OBJ_ID_SENSOR_DATA,
	  sizeof(elliptic_engine_sensor_data_cache),
	  elliptic_engine_sensor_data_cache },
};

struct elliptic_shared_data_block *elliptic_get_shared_obj(uint64_t object_id)
{
	size_t i;

	for (i = 0; i < ARRAY_SIZE(shared_data_blocks); i++) {
		if (shared_data_blocks[i].object_id == object_id)
			return &shared_data_blocks[i];
	}
	return NULL;
}

static void elliptic_copy_shared_obj(uint64_t object_id, const char *name,
				     const void *src, uint16_t size)
{
	struct elliptic_shared_data_block *blk;

	blk = elliptic_get_shared_obj(object_id);
	if (!blk || !blk->buffer || size > blk->size)
		return;

	memcpy(blk->buffer, src, size);
	pr_info("[ELUS] updated %s (%u bytes)\n", name, size);
}

static void elliptic_dispatch_msg(const char *src_name,
				  const struct elliptic_ipi_scp_msg *msg,
				  const uint8_t *payload,
				  uint16_t payload_size)
{
	pr_debug("[ELUS] Got data via %s, counter:%u parameter_id:%u len:%u\n",
		 src_name, msg->ipi_counter, msg->parameter_id, payload_size);

	switch (msg->parameter_id) {
	case ELLIPTIC_PARAM_ID_SENSOR_EVENT:
		if (elliptic_data_push(ELLIPTIC_ALL_DEVICES, payload,
				       payload_size, 0) != 0)
			pr_err("[ELUS] failed to push sensor event\n");
		break;
	case ELLIPTIC_PARAM_ID_CALIBRATION:
		if (payload_size == ELLIPTIC_CALIBRATION_DATA_SIZE)
			elliptic_copy_shared_obj(
				ELLIPTIC_OBJ_ID_CALIBRATION_DATA,
				"calib_data", payload, payload_size);
		break;
	case ELLIPTIC_PARAM_ID_VERSION:
		if (payload_size == ELLIPTIC_VERSION_INFO_SIZE)
			elliptic_copy_shared_obj(
				ELLIPTIC_OBJ_ID_VERSION_INFO,
				"engine_version", payload, payload_size);
		break;
	case ELLIPTIC_PARAM_ID_BRANCH:
		if (payload_size == 0x20)
			elliptic_copy_shared_obj(
				ELLIPTIC_OBJ_ID_BRANCH_INFO,
				"build_branch", payload, payload_size);
		break;
	case ELLIPTIC_PARAM_ID_CALIBRATION_V2:
		if (payload_size == ELLIPTIC_CALIBRATION_V2_DATA_SIZE)
			elliptic_copy_shared_obj(
				ELLIPTIC_OBJ_ID_CALIBRATION_V2_DATA,
				"calib_v2_data", payload, payload_size);
		break;
	case ELLIPTIC_PARAM_ID_DIAGNOSTICS:
		if (payload_size == ELLIPTIC_DIAGNOSTICS_DATA_SIZE)
			elliptic_copy_shared_obj(
				ELLIPTIC_OBJ_ID_DIAGNOSTICS_DATA,
				"diag_data", payload, payload_size);
		break;
	case ELLIPTIC_PARAM_ID_TAG:
		if (payload_size == 0x20)
			elliptic_copy_shared_obj(
				ELLIPTIC_OBJ_ID_TAG_INFO,
				"tag", payload, payload_size);
		break;
	default:
		pr_debug("[ELUS] unhandled parameter_id=%u counter=%u\n",
			 msg->parameter_id, current_ipi_counter);
		break;
	}
}

static void elliptic_data_io_ipi_handle_task(struct tasklet_struct *t)
{
	struct elliptic_ipi_scp_msg ipi_msg;
	unsigned long flags;
	unsigned int copied;
	uint16_t target_cnt, diff;
	size_t dram_len;
	bool dram_valid;

	atomic_set(&ipi_tasklet_running, 1);

	for (;;) {
		spin_lock_irqsave(&ipi_fifo_lock, flags);
		copied = kfifo_out(&elliptic_ipi_handler_data, &ipi_msg,
				   sizeof(ipi_msg));
		spin_unlock_irqrestore(&ipi_fifo_lock, flags);

		if (copied == 0)
			break;

		if (copied != sizeof(ipi_msg)) {
			pr_err("[ELUS] unexpected IPI fifo size %u\n", copied);
			continue;
		}

		target_cnt = ipi_msg.ipi_counter;
		diff = (uint16_t)(target_cnt - current_ipi_counter);
		if (diff > ELLIPTIC_DRAM_MAX_COUNTER_DIFF) {
			pr_info("[ELUS] Offset mismatch between SCP and AP kernel, current_ipi_counter: %u, target_ipi_message_count: %u!\n",
				current_ipi_counter, target_cnt);
			current_ipi_counter = target_cnt -
					      ELLIPTIC_DRAM_MAX_COUNTER_DIFF;
		}

		dram_valid = debug_segment.active &&
			     debug_segment.virt_addr &&
			     debug_segment.size >= ELLIPTIC_DRAM_BUF_SIZE;
		if (dram_valid) {
			dram_len = ELLIPTIC_DRAM_BUF_SIZE;
			memcpy_fromio(dram_temp_buffer,
				      (void __iomem *)(uintptr_t)debug_segment.virt_addr,
				      dram_len);
		} else {
			dram_len = 0;
		}

		while (current_ipi_counter != target_cnt) {
			bool handled = false;
			size_t off;

			current_ipi_counter++;

			if (dram_valid) {
				for (off = 0; off + sizeof(struct elliptic_ipi_scp_msg) <= dram_len;
				     off += ELLIPTIC_DRAM_SLOT_SIZE) {
					const struct elliptic_ipi_scp_msg *slot =
						(const struct elliptic_ipi_scp_msg *)(dram_temp_buffer + off);

					if (slot->ipi_counter == current_ipi_counter &&
					    off + 8 + slot->payload_size <= dram_len) {
						elliptic_dispatch_msg("dram", slot,
								      slot->data,
								      slot->payload_size);
						handled = true;
						break;
					}
				}
			}

			if (!handled && current_ipi_counter == target_cnt) {
				uint16_t sz = ipi_msg.payload_size;

				if (sz > ELLIPTIC_IPI_MAX_DATA_SIZE)
					sz = ELLIPTIC_IPI_MAX_DATA_SIZE;
				elliptic_dispatch_msg("ipi", &ipi_msg,
						      ipi_msg.data, sz);
				handled = true;
			}
		}
	}

	atomic_set(&ipi_tasklet_running, 0);
}

static int elliptic_data_io_ipi_handler(unsigned int id, void *prdata,
					void *data, unsigned int len)
{
	unsigned long flags;
	unsigned int pushed;

	if (!data || len == 0)
		return 0;

	spin_lock_irqsave(&ipi_fifo_lock, flags);
	pushed = kfifo_in(&elliptic_ipi_handler_data, data,
			  min_t(unsigned int, len, sizeof(struct elliptic_ipi_scp_msg)));
	spin_unlock_irqrestore(&ipi_fifo_lock, flags);

	if (pushed != sizeof(struct elliptic_ipi_scp_msg))
		pr_err("[ELUS] IPI handler push message error, size=%u\n",
		       pushed);

	if (!atomic_read(&ipi_tasklet_running))
		tasklet_hi_schedule(&elliptic_ipi_tasklet);

	return 0;
}

int elliptic_data_io_write(uint32_t message_id, const char *data,
			   size_t data_size)
{
	int retry, ret = 0;

	if (data_size > ELLIPTIC_IPI_MAX_DATA_SIZE) {
		pr_err("[ELUS] %s(%u) failed to send (%zu > %u)\n",
		       __func__, message_id, data_size,
		       ELLIPTIC_IPI_MAX_DATA_SIZE);
		return -1;
	}

	mutex_lock(&host_msg_lock);
	memset(&host_message, 0, sizeof(host_message));
	host_message.header_id = message_id;
	host_message.length = (uint32_t)data_size;
	if (data && data_size > 0)
		memcpy(host_message.data, data, data_size);

	for (retry = 0; retry < ELLIPTIC_IPI_SEND_RETRIES; retry++) {
		ret = mtk_ipi_send(&scp_ipidev, ELLIPTIC_IPI_TX_CHANNEL,
				   MTK_IPI_SEND_WAIT, &host_message,
				   ELLIPTIC_IPI_MSG_LEN_SLOTS, 0);
		if (ret != 1 && ret != MTK_IPI_PIN_BUSY)
			break;
		if ((retry % 100) == 0)
			usleep_range(1000, 2000);
	}
	mutex_unlock(&host_msg_lock);

	if (retry == ELLIPTIC_IPI_SEND_RETRIES)
		pr_err("[ELUS] %s retry fail\n", __func__);

	if (ret != 0)
		pr_err("[ELUS] %s failed to send %d\n", __func__, ret);

	return 0;
}

int elliptic_debug_io_open(void)
{
	pr_info("[ELUS] %s()\n", __func__);

	if (!debug_segment.active) {
		phys_addr_t pa = scp_get_reserve_mem_phys(ELLIPTIC_SCP_MEM_ID);
		phys_addr_t va = scp_get_reserve_mem_virt(ELLIPTIC_SCP_MEM_ID);
		phys_addr_t sz = scp_get_reserve_mem_size(ELLIPTIC_SCP_MEM_ID);

		if (!pa || !va || sz < ELLIPTIC_DRAM_BUF_SIZE) {
			pr_err("[ELUS] invalid SCP reserve mem %d: pa=%pa va=%llx sz=%pa\n",
			       ELLIPTIC_SCP_MEM_ID, &pa,
			       (unsigned long long)va, &sz);
			return -ENOMEM;
		}

		debug_segment.phys_addr = (uint64_t)pa;
		debug_segment.virt_addr = (uint64_t)va;
		debug_segment.size = (uint64_t)sz;
		debug_segment.active = 1;
		debug_segment.reserved = 0;
	}

	return elliptic_data_io_write(ELLIPTIC_IO_MSG_INIT_DEBUG,
				      (const char *)&debug_segment,
				      sizeof(debug_segment));
}

int elliptic_debug_io_close(void)
{
	pr_info("[ELUS] %s()\n", __func__);
	return 0;
}

int elliptic_data_io_initialize(void)
{
	int ret;

	current_ipi_counter = 0;
	atomic_set(&ipi_tasklet_running, 0);

	ret = kfifo_alloc(&elliptic_ipi_handler_data,
			  roundup_pow_of_two(ELLIPTIC_IPI_FIFO_SIZE),
			  GFP_KERNEL);
	if (ret) {
		pr_err("[ELUS] failed to allocate ipi msg fifo (%d)\n", ret);
		return -EINVAL;
	}

	tasklet_setup(&elliptic_ipi_tasklet, elliptic_data_io_ipi_handle_task);

	ret = mtk_ipi_register(&scp_ipidev, ELLIPTIC_IPI_RX_CHANNEL,
			       elliptic_data_io_ipi_handler, NULL,
			       &usnd_ipi_receive);
	if (ret) {
		pr_err("[ELUS] failed to register scp ipi (%d)\n", ret);
		tasklet_kill(&elliptic_ipi_tasklet);
		kfifo_free(&elliptic_ipi_handler_data);
		return -1;
	}

	pr_info("[ELUS] registered SCP IPI RX chan=%d TX chan=%d\n",
		ELLIPTIC_IPI_RX_CHANNEL, ELLIPTIC_IPI_TX_CHANNEL);
	return 0;
}

void elliptic_data_io_cleanup(void)
{
	mtk_ipi_unregister(&scp_ipidev, ELLIPTIC_IPI_RX_CHANNEL);
	tasklet_kill(&elliptic_ipi_tasklet);
	kfifo_free(&elliptic_ipi_handler_data);
}
