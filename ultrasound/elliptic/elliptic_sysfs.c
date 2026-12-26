// SPDX-License-Identifier: GPL-2.0
/*
 * Elliptic Labs sysfs interface (/sys/elliptic/engine)
 */

#include <linux/kernel.h>
#include <linux/kobject.h>
#include <linux/string.h>
#include <linux/sysfs.h>

#include "elliptic_data_io.h"
#include "elliptic_device.h"
#include "elliptic_mixer_controls.h"
#include "elliptic_sysfs.h"

static struct kobject *elliptic_sysfs_kobj;

static ssize_t calibration_show(struct kobject *kobj,
				struct kobj_attribute *attr, char *buf)
{
	struct elliptic_shared_data_block *blk =
		elliptic_get_shared_obj(ELLIPTIC_OBJ_ID_CALIBRATION_DATA);
	size_t i;
	ssize_t len = 0;

	if (!blk || !blk->buffer)
		return sysfs_emit(buf, "Calibration Data: not loaded\n");

	len += scnprintf(buf + len, PAGE_SIZE - len, "Calibration Data: ");
	for (i = 0; i < blk->size && len < PAGE_SIZE - 8; i++)
		len += scnprintf(buf + len, PAGE_SIZE - len, "0x%02x ",
				 ((uint8_t *)blk->buffer)[i]);
	len += scnprintf(buf + len, PAGE_SIZE - len, "\n");
	return len;
}

static ssize_t calibration_store(struct kobject *kobj,
				 struct kobj_attribute *attr,
				 const char *buf, size_t count)
{
	struct elliptic_shared_data_block *blk =
		elliptic_get_shared_obj(ELLIPTIC_OBJ_ID_CALIBRATION_DATA);

	if (!blk || !blk->buffer || count > blk->size)
		return -EINVAL;

	memcpy(blk->buffer, buf, count);
	return count;
}

static ssize_t calibration_v2_show(struct kobject *kobj,
				   struct kobj_attribute *attr, char *buf)
{
	struct elliptic_shared_data_block *blk =
		elliptic_get_shared_obj(ELLIPTIC_OBJ_ID_CALIBRATION_V2_DATA);
	size_t i;
	ssize_t len = 0;

	if (!blk || !blk->buffer)
		return sysfs_emit(buf, "Calibration Ext Data: not loaded\n");

	len += scnprintf(buf + len, PAGE_SIZE - len, "Calibration Ext Data: ");
	for (i = 0; i < blk->size && len < PAGE_SIZE - 8; i++)
		len += scnprintf(buf + len, PAGE_SIZE - len, "0x%02x ",
				 ((uint8_t *)blk->buffer)[i]);
	len += scnprintf(buf + len, PAGE_SIZE - len, "\n");
	return len;
}

static ssize_t calibration_v2_store(struct kobject *kobj,
				    struct kobj_attribute *attr,
				    const char *buf, size_t count)
{
	struct elliptic_shared_data_block *blk =
		elliptic_get_shared_obj(ELLIPTIC_OBJ_ID_CALIBRATION_V2_DATA);

	if (!blk || !blk->buffer || count > blk->size)
		return -EINVAL;

	memcpy(blk->buffer, buf, count);
	return count;
}

static ssize_t version_show(struct kobject *kobj,
			    struct kobj_attribute *attr, char *buf)
{
	struct elliptic_shared_data_block *blk =
		elliptic_get_shared_obj(ELLIPTIC_OBJ_ID_VERSION_INFO);
	uint32_t *v;

	if (!blk || !blk->buffer)
		return sysfs_emit(buf, "Version: unknown\n");

	v = (uint32_t *)blk->buffer;
	return sysfs_emit(buf, "%u.%u.%u.%u\n", v[0], v[1], v[2], v[3]);
}

static ssize_t branch_show(struct kobject *kobj,
			   struct kobj_attribute *attr, char *buf)
{
	struct elliptic_shared_data_block *blk =
		elliptic_get_shared_obj(ELLIPTIC_OBJ_ID_BRANCH_INFO);

	if (!blk || !blk->buffer)
		return sysfs_emit(buf, "Branch: unknown\n");

	return sysfs_emit(buf, "%.*s\n", (int)blk->size, (char *)blk->buffer);
}

static ssize_t tag_show(struct kobject *kobj,
			struct kobj_attribute *attr, char *buf)
{
	struct elliptic_shared_data_block *blk =
		elliptic_get_shared_obj(ELLIPTIC_OBJ_ID_TAG_INFO);

	if (!blk || !blk->buffer)
		return sysfs_emit(buf, "Tag: unknown\n");

	return sysfs_emit(buf, "Tag: %.*s\n", (int)blk->size,
			  (char *)blk->buffer);
}

static ssize_t diagnostics_show(struct kobject *kobj,
				struct kobj_attribute *attr, char *buf)
{
	struct elliptic_shared_data_block *blk =
		elliptic_get_shared_obj(ELLIPTIC_OBJ_ID_DIAGNOSTICS_DATA);
	uint32_t *d;
	size_t i;
	ssize_t len = 0;

	if (!blk || !blk->buffer)
		return sysfs_emit(buf, "Diagnostics: not loaded\n");

	d = (uint32_t *)blk->buffer;
	len += scnprintf(buf + len, PAGE_SIZE - len, "Diagnostics:\n");
	for (i = 0; i < blk->size / sizeof(uint32_t) && len < PAGE_SIZE - 16; i++)
		len += scnprintf(buf + len, PAGE_SIZE - len, "0x%08x ", d[i]);
	len += scnprintf(buf + len, PAGE_SIZE - len, "\n");
	return len;
}

static ssize_t diagnostics_store(struct kobject *kobj,
				 struct kobj_attribute *attr,
				 const char *buf, size_t count)
{
	elliptic_trigger_diagnostics_msg();
	return count;
}

static ssize_t state_show(struct kobject *kobj,
			  struct kobj_attribute *attr, char *buf)
{
	return sysfs_emit(buf,
			  "    es:%u\n    cs:%d\n    cp:%d\n    ug:%d\n    ll:%d\n",
			  ultrasound_enable_cache,
			  elliptic_system_configuration_cache.calibration_state,
			  elliptic_system_configuration_cache.calibration_profile,
			  elliptic_system_configuration_cache.ultrasound_gain,
			  elliptic_system_configuration_cache.log_level);
}

static ssize_t ml_show(struct kobject *kobj,
		       struct kobj_attribute *attr, char *buf)
{
	struct elliptic_shared_data_block *blk =
		elliptic_get_shared_obj(ELLIPTIC_OBJ_ID_ML_DATA);
	size_t i;
	ssize_t len = 0;

	if (!blk || !blk->buffer)
		return sysfs_emit(buf, "ML Data: not loaded\n");

	len += scnprintf(buf + len, PAGE_SIZE - len, "ML Data: ");
	for (i = 0; i < blk->size && len < PAGE_SIZE - 8; i++)
		len += scnprintf(buf + len, PAGE_SIZE - len, "0x%02x ",
				 ((uint8_t *)blk->buffer)[i]);
	len += scnprintf(buf + len, PAGE_SIZE - len, "\n");
	return len;
}

static ssize_t ml_store(struct kobject *kobj,
			struct kobj_attribute *attr,
			const char *buf, size_t count)
{
	struct elliptic_shared_data_block *blk =
		elliptic_get_shared_obj(ELLIPTIC_OBJ_ID_ML_DATA);

	if (!blk || !blk->buffer || count > blk->size)
		return -EINVAL;

	memcpy(blk->buffer, buf, count);
	return count;
}

static ssize_t opmode_show(struct kobject *kobj,
			   struct kobj_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n",
			  elliptic_system_configuration_cache.operation_mode);
}

static ssize_t opmode_flags_show(struct kobject *kobj,
				 struct kobj_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n",
			  elliptic_system_configuration_cache.operation_mode_flags);
}

static struct kobj_attribute calibration_attr =
	__ATTR(calibration, 0664, calibration_show, calibration_store);
static struct kobj_attribute calibration_v2_attr =
	__ATTR(calibration_v2, 0664, calibration_v2_show, calibration_v2_store);
static struct kobj_attribute version_attr =
	__ATTR_RO(version);
static struct kobj_attribute branch_attr =
	__ATTR_RO(branch);
static struct kobj_attribute tag_attr =
	__ATTR_RO(tag);
static struct kobj_attribute diagnostics_attr =
	__ATTR(diagnostics, 0664, diagnostics_show, diagnostics_store);
static struct kobj_attribute state_attr =
	__ATTR_RO(state);
static struct kobj_attribute ml_attr =
	__ATTR(ml, 0664, ml_show, ml_store);
static struct kobj_attribute opmode_attr =
	__ATTR_RO(opmode);
static struct kobj_attribute opmode_flags_attr =
	__ATTR_RO(opmode_flags);

static struct attribute *elliptic_attrs[] = {
	&calibration_attr.attr,
	&calibration_v2_attr.attr,
	&version_attr.attr,
	&branch_attr.attr,
	&tag_attr.attr,
	&diagnostics_attr.attr,
	&state_attr.attr,
	&ml_attr.attr,
	&opmode_attr.attr,
	&opmode_flags_attr.attr,
	NULL,
};

static const struct attribute_group elliptic_attr_group = {
	.name = ELLIPTIC_SYSFS_ENGINE_FOLDER,
	.attrs = elliptic_attrs,
};

int elliptic_initialize_sysfs(void)
{
	int ret;

	elliptic_sysfs_kobj = kobject_create_and_add(ELLIPTIC_SYSFS_ROOT_FOLDER,
						     kernel_kobj->parent);
	if (!elliptic_sysfs_kobj) {
		pr_err("[ELUS] failed to create sysfs kobject\n");
		return -ENOMEM;
	}

	ret = sysfs_create_group(elliptic_sysfs_kobj, &elliptic_attr_group);
	if (ret) {
		pr_err("[ELUS] failed to create sysfs group (%d)\n", ret);
		kobject_put(elliptic_sysfs_kobj);
		elliptic_sysfs_kobj = NULL;
		return ret;
	}

	return 0;
}

void elliptic_cleanup_sysfs(void)
{
	if (elliptic_sysfs_kobj) {
		sysfs_remove_group(elliptic_sysfs_kobj, &elliptic_attr_group);
		kobject_put(elliptic_sysfs_kobj);
		elliptic_sysfs_kobj = NULL;
	}
}
