// SPDX-License-Identifier: GPL-2.0
/*
 * Elliptic Labs Ultrasound Proximity Sensor driver (Linux 6.12 port)
 *
 * Exposes /dev/elliptic0 (sensor event stream) and /dev/elliptic1 (debug DRAM),
 * registers SCP IPI channel 44 RX / 43 TX, creates /sys/elliptic/engine, and
 * attaches all 50 "Ultrasound *" ALSA controls to the MT6789 AFE component.
 */

#include <linux/atomic.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kdev_t.h>
#include <linux/kernel.h>
#include <linux/kfifo.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/pm_wakeup.h>
#include <linux/poll.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/version.h>
#include <linux/workqueue.h>
#include <sound/soc.h>

#include "elliptic_data_io.h"
#include "elliptic_device.h"
#include "elliptic_mixer_controls.h"
#include "elliptic_sysfs.h"

#define ELLIPTIC_ATTACH_RETRY_MS	200
#define ELLIPTIC_ATTACH_MAX_RETRIES	150

static struct elliptic_device *elliptic_devices;
static int elliptic_major;
struct class *elliptic_class;
static struct wakeup_source *elliptic_wake_source;

static atomic_t elliptic_controls_attached = ATOMIC_INIT(0);
static int elliptic_attach_retries;
static struct delayed_work elliptic_attach_work;

static unsigned char zero_pad_buffer[ELLIPTIC_MSG_BUF_SIZE];

int elliptic_data_initialize(struct elliptic_data *el_data,
			     size_t queue_size, unsigned int wakeup_timeout)
{
	int ret;

	if (!is_power_of_2(queue_size)) {
		pr_err("[ELUS] queue_size %zu is not power of 2\n", queue_size);
		return -EINVAL;
	}

	ret = kfifo_alloc(&el_data->fifo_isr, queue_size, GFP_KERNEL);
	if (ret) {
		pr_err("[ELUS] failed to allocate fifo isr (%d)\n", ret);
		return -EINVAL;
	}

	spin_lock_init(&el_data->fifo_isr_spinlock);
	mutex_init(&el_data->user_buffer_lock);
	init_waitqueue_head(&el_data->fifo_isr_not_empty);
	el_data->wakeup_timeout = wakeup_timeout;
	elliptic_data_reset_debug_counters(el_data);
	return 0;
}

void elliptic_data_cleanup(struct elliptic_data *el_data)
{
	kfifo_free(&el_data->fifo_isr);
}

void elliptic_data_reset_debug_counters(struct elliptic_data *el_data)
{
	el_data->userspace_read_total = 0;
	el_data->isr_write_total = 0;
	el_data->isr_fifo_discard = 0;
}

void elliptic_data_print_debug_counters(struct elliptic_data *el_data)
{
	pr_info("[ELUS] user space reads / isr writes : %u / %u\n",
		el_data->userspace_read_total, el_data->isr_write_total);
	if (el_data->isr_fifo_discard)
		pr_info("[ELUS] total isr fifo discarded frame count : %u\n",
			el_data->isr_fifo_discard);
}

int elliptic_data_cancel(struct elliptic_data *el_data)
{
	el_data->wakeup_timeout = 1;
	wake_up_interruptible(&el_data->fifo_isr_not_empty);
	return 0;
}

int elliptic_data_push(int device_id, const char *buffer,
		       size_t buffer_size, int padding_only)
{
	int start, end, i;
	unsigned long flags;
	struct elliptic_data *el_data;
	size_t pad_len;

	if (buffer_size > ELLIPTIC_MSG_BUF_SIZE)
		return -EINVAL;

	if (!elliptic_devices)
		return 0;

	if (device_id == ELLIPTIC_ALL_DEVICES) {
		start = 0;
		end = ELLIPTIC_NUM_DEVICES;
	} else if (device_id >= 0 && device_id < ELLIPTIC_NUM_DEVICES) {
		start = device_id;
		end = device_id + 1;
	} else {
		return -EINVAL;
	}

	pad_len = ELLIPTIC_MSG_BUF_SIZE - buffer_size;

	for (i = start; i < end; i++) {
		if (!elliptic_devices[i].opened)
			continue;

		el_data = &elliptic_devices[i].el_data;
		spin_lock_irqsave(&el_data->fifo_isr_spinlock, flags);

		if (kfifo_avail(&el_data->fifo_isr) < ELLIPTIC_MSG_BUF_SIZE) {
			unsigned int dropped = kfifo_out(&el_data->fifo_isr,
							 el_data->isr_swap_buffer,
							 ELLIPTIC_MSG_BUF_SIZE);
			(void)dropped;
			el_data->isr_fifo_discard++;
		}

		if (!padding_only && buffer_size > 0) {
			if (!kfifo_in(&el_data->fifo_isr, buffer, buffer_size)) {
				spin_unlock_irqrestore(&el_data->fifo_isr_spinlock,
						       flags);
				continue;
			}
		}

		if (pad_len > 0) {
			if (!kfifo_in(&el_data->fifo_isr, zero_pad_buffer,
				      pad_len)) {
				spin_unlock_irqrestore(&el_data->fifo_isr_spinlock,
						       flags);
				continue;
			}
		}

		el_data->isr_write_total++;
		spin_unlock_irqrestore(&el_data->fifo_isr_spinlock, flags);

		wake_up_interruptible(&el_data->fifo_isr_not_empty);
		if (elliptic_wake_source)
			pm_wakeup_ws_event(elliptic_wake_source, 500, true);
	}

	return 0;
}

ssize_t elliptic_data_pop(struct elliptic_data *el_data,
			  char __user *user_buffer, size_t buffer_size)
{
	unsigned long flags;
	unsigned int copied;
	int ret;

	if (buffer_size < ELLIPTIC_MSG_BUF_SIZE)
		return 0;

	ret = wait_event_interruptible(el_data->fifo_isr_not_empty,
				       !kfifo_is_empty(&el_data->fifo_isr) ||
				       READ_ONCE(el_data->wakeup_timeout) == 1);

	if (READ_ONCE(el_data->wakeup_timeout) == 1) {
		WRITE_ONCE(el_data->wakeup_timeout, 0);
		return 0;
	}

	if (ret == -ERESTARTSYS) {
		pr_info("[ELUS] read interrupted\n");
		return 0;
	}

	if (ret)
		return 0;

	spin_lock_irqsave(&el_data->fifo_isr_spinlock, flags);
	copied = kfifo_out(&el_data->fifo_isr, el_data->isr_swap_buffer,
			   ELLIPTIC_MSG_BUF_SIZE);
	spin_unlock_irqrestore(&el_data->fifo_isr_spinlock, flags);

	if (!copied)
		return 0;

	mutex_lock(&el_data->user_buffer_lock);
	ret = copy_to_user(user_buffer, el_data->isr_swap_buffer,
			   ELLIPTIC_MSG_BUF_SIZE);
	mutex_unlock(&el_data->user_buffer_lock);

	if (ret)
		return 0;

	el_data->userspace_read_total++;
	return ELLIPTIC_MSG_BUF_SIZE;
}

int elliptic_data_write(unsigned int message_id,
			const char *data, size_t data_size)
{
	return elliptic_data_io_write(message_id, data, data_size);
}

static int device_open(struct inode *inode, struct file *filp)
{
	unsigned int major = imajor(inode);
	unsigned int minor = iminor(inode);
	struct elliptic_device *dev;
	unsigned long flags;
	int ret;

	if (major != elliptic_major || minor >= ELLIPTIC_NUM_DEVICES) {
		pr_warn("[ELUS] no device found with minor=%u and major=%u\n",
			minor, major);
		return -ENODEV;
	}

	dev = &elliptic_devices[minor];
	filp->private_data = dev;

	if (inode->i_cdev != &dev->cdev) {
		pr_warn("[ELUS] dev pointer mismatch\n");
		return -ENODEV;
	}

	ret = down_interruptible(&dev->sem);
	if (ret) {
		pr_err("[ELUS] the device has been opened, unable to open lock\n");
		return -EINVAL;
	}

	spin_lock_irqsave(&dev->el_data.fifo_isr_spinlock, flags);
	kfifo_reset(&dev->el_data.fifo_isr);
	spin_unlock_irqrestore(&dev->el_data.fifo_isr_spinlock, flags);

	WRITE_ONCE(dev->el_data.wakeup_timeout, 0);
	elliptic_data_reset_debug_counters(&dev->el_data);

	pr_info("[ELUS] Opened device elliptic%u\n", minor);
	if (minor == 1)
		elliptic_debug_io_open();

	dev->opened = 1;
	return 0;
}

static int device_close(struct inode *inode, struct file *filp)
{
	struct elliptic_device *dev = filp->private_data;
	unsigned int minor = iminor(inode);

	if (!dev) {
		pr_err("[ELUS] device not found\n");
		return -ENODEV;
	}

	if (minor == 1)
		elliptic_debug_io_close();

	dev->opened = 0;
	elliptic_data_print_debug_counters(&dev->el_data);
	elliptic_data_cancel(&dev->el_data);
	up(&dev->sem);

	pr_info("[ELUS] Closed device elliptic%u\n", minor);
	return 0;
}

static ssize_t device_read(struct file *filp, char __user *buff,
			   size_t length, loff_t *ppos)
{
	struct elliptic_device *dev = filp->private_data;

	if (!dev)
		return 0;

	return elliptic_data_pop(&dev->el_data, buff, length);
}

static ssize_t device_write(struct file *filp, const char __user *buff,
			    size_t length, loff_t *ppos)
{
	char kbuf[ELLIPTIC_IPI_MAX_DATA_SIZE];
	size_t copy_len;
	int ret;

	if (!buff || !length)
		return length;

	if (length > ELLIPTIC_IPI_MAX_DATA_SIZE) {
		pr_err("[ELUS] write length %zu larger than buffer\n", length);
		return 0;
	}

	copy_len = length;
	if (copy_from_user(kbuf, buff, copy_len))
		return -EFAULT;

	ret = elliptic_data_io_write(ELLIPTIC_IO_MSG_WRITE, kbuf, copy_len);
	if (ret < 0)
		return 0;

	return length;
}

static __poll_t device_poll(struct file *filp, poll_table *wait)
{
	struct elliptic_device *dev = filp->private_data;
	__poll_t mask = 0;

	if (!dev)
		return 0;

	poll_wait(filp, &dev->el_data.fifo_isr_not_empty, wait);

	if (!kfifo_is_empty(&dev->el_data.fifo_isr))
		mask |= EPOLLIN | EPOLLRDNORM;

	return mask;
}

static long device_ioctl(struct file *filp, unsigned int cmd,
			 unsigned long arg)
{
	struct elliptic_device *dev = filp->private_data;

	if (!dev)
		return -ENODEV;

	switch (cmd) {
	case IOCTL_ELLIPTIC_CANCEL_READ:
		elliptic_data_cancel(&dev->el_data);
		break;
	default:
		pr_warn("[ELUS] UNKNOWN IOCTL number=%u\n", cmd);
		break;
	}

	return 0;
}

static const struct file_operations elliptic_fops = {
	.owner = THIS_MODULE,
	.open = device_open,
	.release = device_close,
	.read = device_read,
	.write = device_write,
	.poll = device_poll,
	.unlocked_ioctl = device_ioctl,
	.compat_ioctl = device_ioctl,
};

static int elliptic_try_attach_controls(void)
{
	struct device_node *np;
	struct platform_device *pdev;
	struct snd_soc_component *comp;

	if (atomic_read(&elliptic_controls_attached))
		return 0;

	np = of_find_compatible_node(NULL, NULL, "mediatek,mt6789-sound");
	if (!np)
		return -EPROBE_DEFER;

	pdev = of_find_device_by_node(np);
	of_node_put(np);
	if (!pdev)
		return -EPROBE_DEFER;

	comp = snd_soc_lookup_component(&pdev->dev, NULL);
	if (!comp || !comp->card || !comp->card->instantiated) {
		put_device(&pdev->dev);
		return -EPROBE_DEFER;
	}

	if (atomic_cmpxchg(&elliptic_controls_attached, 0, 1) == 0) {
		unsigned int added = elliptic_add_platform_controls(comp);

		pr_info("[ELUS] attached %u Ultrasound mixer controls to %s\n",
			added, dev_name(&pdev->dev));
	}

	put_device(&pdev->dev);
	return 0;
}

static void elliptic_attach_work_fn(struct work_struct *work)
{
	if (elliptic_try_attach_controls() == 0)
		return;

	if (++elliptic_attach_retries < ELLIPTIC_ATTACH_MAX_RETRIES) {
		schedule_delayed_work(&elliptic_attach_work,
				      msecs_to_jiffies(ELLIPTIC_ATTACH_RETRY_MS));
	} else {
		pr_warn("[ELUS] timed out waiting for mt6789-audio card\n");
	}
}

static void elliptic_driver_cleanup(int devices_created)
{
	int i;

	if (elliptic_devices) {
		for (i = 0; i < devices_created; i++) {
			device_destroy(elliptic_class,
				       MKDEV(elliptic_major, i));
			cdev_del(&elliptic_devices[i].cdev);
			elliptic_data_cleanup(&elliptic_devices[i].el_data);
		}
		kfree(elliptic_devices);
		elliptic_devices = NULL;
	}

	if (elliptic_class) {
		class_destroy(elliptic_class);
		elliptic_class = NULL;
	}

	unregister_chrdev_region(MKDEV(elliptic_major, 0),
				 ELLIPTIC_NUM_DEVICES);
}

static int __init elliptic_driver_init(void)
{
	dev_t dev = 0;
	int ret, i;
	struct device *device;

	ret = alloc_chrdev_region(&dev, 0, ELLIPTIC_NUM_DEVICES,
				  ELLIPTIC_DEVICENAME);
	if (ret < 0) {
		pr_err("[ELUS] Failed to allocate cdev region (%d)\n", ret);
		return ret;
	}
	elliptic_major = MAJOR(dev);

	elliptic_class = class_create(ELLIPTIC_DEVICENAME);
	if (IS_ERR(elliptic_class)) {
		ret = PTR_ERR(elliptic_class);
		elliptic_class = NULL;
		pr_err("[ELUS] Class creation failed (%d)\n", ret);
		unregister_chrdev_region(MKDEV(elliptic_major, 0),
					 ELLIPTIC_NUM_DEVICES);
		return ret;
	}

	ret = elliptic_initialize_sysfs();
	if (ret) {
		class_destroy(elliptic_class);
		elliptic_class = NULL;
		unregister_chrdev_region(MKDEV(elliptic_major, 0),
					 ELLIPTIC_NUM_DEVICES);
		return ret;
	}

	elliptic_devices = kcalloc(ELLIPTIC_NUM_DEVICES,
				   sizeof(*elliptic_devices), GFP_KERNEL);
	if (!elliptic_devices) {
		ret = -ENOMEM;
		goto err_sysfs;
	}

	for (i = 0; i < ELLIPTIC_NUM_DEVICES; i++) {
		struct elliptic_device *edev = &elliptic_devices[i];
		dev_t devno = MKDEV(elliptic_major, i);

		ret = elliptic_data_initialize(&edev->el_data,
					       ELLIPTIC_FIFO_SIZE, 0);
		if (ret)
			goto err_devices;

		sema_init(&edev->sem, 1);
		cdev_init(&edev->cdev, &elliptic_fops);
		edev->cdev.owner = THIS_MODULE;

		ret = cdev_add(&edev->cdev, devno, 1);
		if (ret) {
			elliptic_data_cleanup(&edev->el_data);
			goto err_devices;
		}

		device = device_create(elliptic_class, NULL, devno, NULL,
				       "%s%d", ELLIPTIC_DEVICENAME, i);
		if (IS_ERR(device)) {
			ret = PTR_ERR(device);
			cdev_del(&edev->cdev);
			elliptic_data_cleanup(&edev->el_data);
			goto err_devices;
		}
	}

	elliptic_wake_source = wakeup_source_register(NULL,
						      "elliptic_wake_source");
	if (!elliptic_wake_source)
		pr_err("[ELUS] failed to register wake source\n");

	ret = elliptic_data_io_initialize();
	if (ret) {
		pr_err("[ELUS] failed to initialize data io (%d)\n", ret);
		goto err_wake;
	}

	INIT_DELAYED_WORK(&elliptic_attach_work, elliptic_attach_work_fn);
	if (elliptic_try_attach_controls() != 0)
		schedule_delayed_work(&elliptic_attach_work,
				      msecs_to_jiffies(ELLIPTIC_ATTACH_RETRY_MS));

	pr_info("[ELUS] initialized major=%d devices=%d\n",
		elliptic_major, ELLIPTIC_NUM_DEVICES);
	return 0;

err_wake:
	if (elliptic_wake_source) {
		wakeup_source_unregister(elliptic_wake_source);
		elliptic_wake_source = NULL;
	}
	i = ELLIPTIC_NUM_DEVICES;
err_devices:
	elliptic_driver_cleanup(i);
	elliptic_cleanup_sysfs();
	return ret;

err_sysfs:
	elliptic_cleanup_sysfs();
	class_destroy(elliptic_class);
	elliptic_class = NULL;
	unregister_chrdev_region(MKDEV(elliptic_major, 0),
				 ELLIPTIC_NUM_DEVICES);
	return ret;
}

static void __exit elliptic_driver_exit(void)
{
	cancel_delayed_work_sync(&elliptic_attach_work);
	elliptic_data_io_cleanup();
	if (elliptic_wake_source) {
		wakeup_source_unregister(elliptic_wake_source);
		elliptic_wake_source = NULL;
	}
	elliptic_cleanup_sysfs();
	elliptic_driver_cleanup(ELLIPTIC_NUM_DEVICES);
	pr_info("[ELUS] unloaded\n");
}

module_init(elliptic_driver_init);
module_exit(elliptic_driver_exit);

MODULE_AUTHOR("Elliptic Labs");
MODULE_DESCRIPTION("Providing Interface to UPS data");
MODULE_LICENSE("GPL");
