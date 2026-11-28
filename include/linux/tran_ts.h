/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _TRAN_TS_H_
#define _TRAN_TS_H_

#include <linux/types.h>
#include <linux/fs.h>

struct tran_ts_core {
	u8 pad0[0x10];
	unsigned int gesture_enable;
};

struct ts_controller_ops {
	int (*init)(void);
	void (*suspend)(void);
	void (*resume)(void);
	int (*set_ts_mode)(unsigned int mode, unsigned int val);
	u8 (*get_firmware_version)(void);
	u8 (*get_base_version)(void);
	u8 (*get_config_version)(void);
	int (*tp_selftest)(void);
	int (*get_selftest_data)(char *buf);
	int (*selftest_open)(struct inode *inode, struct file *file);
	int (*gesture_enable)(int enable);
};

struct ts_controller_ext_ops {
	void (*tp_reset_level)(int level);
	void *reserved;
	int (*probe)(struct tran_ts_core *core);
	int (*remove)(struct tran_ts_core *core);
};

struct ts_controller {
	const char *ic_name;
	const char *vendor_name;
	void *gesture_map;
	unsigned long reserved0;
	const char *const *support_list;
	unsigned long reserved1;
	const struct ts_controller_ops *ops;
	const struct ts_controller_ext_ops *ext_ops;
	struct tran_ts_core *tran_ts;
};

int register_ts_controller(struct ts_controller *controller);
int unregister_ts_controller(struct ts_controller *controller);

#endif /* _TRAN_TS_H_ */
