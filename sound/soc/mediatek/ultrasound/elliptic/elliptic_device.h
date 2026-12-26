/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ELLIPTIC_DEVICE_H_
#define _ELLIPTIC_DEVICE_H_

#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/kfifo.h>
#include <linux/mutex.h>
#include <linux/semaphore.h>
#include <linux/spinlock.h>
#include <linux/types.h>
#include <linux/wait.h>

#define ELLIPTIC_NUM_DEVICES			2
#define ELLIPTIC_DEVICENAME			"elliptic"
#define ELLIPTIC_MSG_BUF_SIZE			512
#define ELLIPTIC_FIFO_SIZE			(ELLIPTIC_MSG_BUF_SIZE * 16)
#define ELLIPTIC_ALL_DEVICES			(-1)
#define ELLIPTIC_SYSFS_ENGINE_FOLDER		"engine"
#define ELLIPTIC_SYSFS_ROOT_FOLDER		"elliptic"

#define IOCTL_ELLIPTIC_CANCEL_READ		0xc502

struct elliptic_data {
	struct kfifo fifo_isr;
	spinlock_t fifo_isr_spinlock;
	wait_queue_head_t fifo_isr_not_empty;
	struct mutex user_buffer_lock;
	unsigned char isr_swap_buffer[ELLIPTIC_MSG_BUF_SIZE];
	unsigned int wakeup_timeout;
	unsigned int userspace_read_total;
	unsigned int isr_write_total;
	unsigned int isr_fifo_discard;
};

struct elliptic_device {
	int opened;
	struct cdev cdev;
	struct semaphore sem;
	struct elliptic_data el_data;
};

extern struct class *elliptic_class;

int elliptic_data_initialize(struct elliptic_data *el_data,
			     size_t queue_size, unsigned int wakeup_timeout);
void elliptic_data_cleanup(struct elliptic_data *el_data);
int elliptic_data_push(int device_id, const char *buffer,
		       size_t buffer_size, int padding_only);
ssize_t elliptic_data_pop(struct elliptic_data *el_data,
			  char __user *user_buffer, size_t buffer_size);
int elliptic_data_cancel(struct elliptic_data *el_data);
int elliptic_data_write(unsigned int message_id,
			const char *data, size_t data_size);

void elliptic_data_reset_debug_counters(struct elliptic_data *el_data);
void elliptic_data_print_debug_counters(struct elliptic_data *el_data);

#endif /* _ELLIPTIC_DEVICE_H_ */
