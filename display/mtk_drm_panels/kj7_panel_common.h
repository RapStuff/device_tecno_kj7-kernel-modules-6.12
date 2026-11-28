/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _KJ7_PANEL_COMMON_H
#define _KJ7_PANEL_COMMON_H

#include <linux/backlight.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/jiffies.h>
#include <linux/module.h>
#include <linux/of_graph.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/soc/mediatek/mtk-cmdq-ext.h>

#include <drm/drm_connector.h>
#include <drm/drm_device.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>

#include <video/mipi_display.h>

#include <linux/mtk_panel_ext.h>

#define REGFLAG_CMD       0xFFFA
#define REGFLAG_UDELAY    0xFFFB
#define REGFLAG_DELAY     0xFFFC
#define REGFLAG_END_OF_TABLE 0xFFFD

struct LCM_setting_table {
	unsigned int cmd;
	unsigned char count;
	unsigned char para_list[123];
};

static_assert(sizeof(struct LCM_setting_table) == 128);

struct kj7_panel_lcm {
	struct device *dev;
	struct drm_panel panel;
	struct backlight_device *backlight;
	struct gpio_desc *vddi_gpio;
	struct gpio_desc *dvdd_gpio;
	struct gpio_desc *vci_gpio;
	struct gpio_desc *reset_gpio;
	bool prepared;
	bool enabled;
	bool hbm_en;
	bool hbm_wait;
	int error;
};

static inline struct kj7_panel_lcm *panel_to_kj7_lcm(struct drm_panel *panel)
{
	return container_of(panel, struct kj7_panel_lcm, panel);
}

static inline struct drm_display_mode *
kj7_get_mode_by_id(struct drm_connector *connector, unsigned int mode)
{
	struct drm_display_mode *m;
	unsigned int i = 0;

	list_for_each_entry(m, &connector->modes, head) {
		if (i == mode)
			return m;
		i++;
	}
	return NULL;
}

static inline void kj7_dsi_write(struct kj7_panel_lcm *ctx,
				 const void *data, size_t len)
{
	struct mipi_dsi_device *dsi = to_mipi_dsi_device(ctx->dev);
	ssize_t ret;

	if (ctx->error < 0)
		return;

	if (((const u8 *)data)[0] > 0xaf)
		ret = mipi_dsi_generic_write(dsi, data, len);
	else
		ret = mipi_dsi_dcs_write_buffer(dsi, data, len);

	if (ret < 0) {
		dev_err(ctx->dev, "error %zd writing seq: %ph\n", ret, data);
		ctx->error = ret;
	}
}

static inline void kj7_push_table(struct kj7_panel_lcm *ctx,
				  const struct LCM_setting_table *table,
				  unsigned int count)
{
	unsigned int i;
	u8 buf[124];

	for (i = 0; i < count; i++) {
		unsigned int cmd = table[i].cmd;

		if (cmd == REGFLAG_END_OF_TABLE)
			continue;
		if (cmd == REGFLAG_UDELAY) {
			udelay(table[i].count);
			continue;
		}
		if (cmd == REGFLAG_DELAY) {
			msleep(table[i].count);
			continue;
		}

		memset(buf, 0, sizeof(buf));
		buf[0] = (u8)cmd;
		if (table[i].count > 0 && table[i].count <= 120)
			memcpy(&buf[1], table[i].para_list, table[i].count);
		kj7_dsi_write(ctx, buf, table[i].count + 1);
	}
}

static inline void kj7_push_table_cb(void *dsi, dcs_write_gce cb, void *handle,
				     const struct LCM_setting_table *table,
				     unsigned int count)
{
	unsigned int i;
	u8 buf[124];

	for (i = 0; i < count; i++) {
		unsigned int cmd = table[i].cmd;

		if (cmd == REGFLAG_UDELAY) {
			udelay(table[i].count);
			continue;
		}
		if (cmd == REGFLAG_END_OF_TABLE)
			continue;
		if (cmd == REGFLAG_DELAY) {
			msleep(table[i].count);
			continue;
		}

		memset(buf, 0, sizeof(buf));
		buf[0] = (u8)cmd;
		if (table[i].count > 0 && table[i].count <= 120)
			memcpy(&buf[1], table[i].para_list, table[i].count);
		if (cb)
			cb(dsi, handle, buf, table[i].count + 1);
	}
}

static inline int kj7_ata_check_0a_9c(struct drm_panel *panel)
{
	struct kj7_panel_lcm *ctx = panel_to_kj7_lcm(panel);
	struct mipi_dsi_device *dsi = to_mipi_dsi_device(ctx->dev);
	u8 buf[3] = { 0 };
	ssize_t ret;

	ret = mipi_dsi_dcs_read(dsi, MIPI_DCS_GET_POWER_MODE, buf, sizeof(buf));
	if (ret < 0) {
		pr_info("[LCM] %s error\n", __func__);
		return 0;
	}

	pr_info("ATA read data %x %x %x\n", buf[0], buf[1], buf[2]);
	if (buf[0] == 0x9c)
		return 1;

	pr_info("ATA expect read data is %x %x %x\n", 0x9c, 0x02, 0x00);
	return 0;
}

#endif /* _KJ7_PANEL_COMMON_H */
