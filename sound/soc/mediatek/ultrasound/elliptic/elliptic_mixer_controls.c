// SPDX-License-Identifier: GPL-2.0
/*
 * Elliptic Labs ALSA mixer controls (all 50 stock KJ7 controls)
 */

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/string.h>
#include <linux/time64.h>
#include <linux/timekeeping.h>
#include <sound/control.h>
#include <sound/soc.h>

#include "elliptic_data_io.h"
#include "elliptic_device.h"
#include "elliptic_mixer_controls.h"

struct elliptic_param_msg {
	uint32_t param_id;
	uint32_t val0;
	uint32_t val1;
} __packed;

struct elliptic_system_configuration_cache_t elliptic_system_configuration_cache;
static uint8_t elliptic_system_configuration[ELLIPTIC_SYSTEM_CONFIGURATION_SIZE];
unsigned int ultrasound_enable_cache;
static unsigned int ultrasound_tx_port_cache;
static unsigned int ultrasound_rx_port_cache;
static bool triggered_engine_info;

uint8_t elliptic_engine_calibration_data_cache[ELLIPTIC_CALIBRATION_DATA_SIZE];
uint8_t elliptic_engine_calibration_v2_data_cache[ELLIPTIC_CALIBRATION_V2_DATA_SIZE];
uint8_t elliptic_engine_version_cache[ELLIPTIC_VERSION_INFO_SIZE];
uint8_t elliptic_engine_branch_cache[ELLIPTIC_BRANCH_INFO_SIZE];
uint8_t elliptic_engine_tag_cache[ELLIPTIC_TAG_INFO_SIZE];
uint8_t elliptic_engine_diagnostics_data_cache[ELLIPTIC_DIAGNOSTICS_DATA_SIZE];
uint8_t elliptic_engine_ml_data_cache[ELLIPTIC_ML_DATA_SIZE];
uint8_t elliptic_engine_sensor_data_cache[512];

static int send_param_msg(uint32_t param_id, uint32_t val0, uint32_t val1)
{
	struct elliptic_param_msg msg = {
		.param_id = param_id,
		.val0 = val0,
		.val1 = val1,
	};

	return elliptic_data_io_write(ELLIPTIC_IO_MSG_WRITE,
				      (const char *)&msg, sizeof(msg));
}

int elliptic_notify_gain_change_msg(int component_type, int gaindb)
{
	return send_param_msg(7, (uint32_t)component_type, (uint32_t)gaindb);
}

int elliptic_trigger_version_msg(void)
{
	return send_param_msg(9, 0, 0);
}

int elliptic_trigger_branch_msg(void)
{
	return send_param_msg(13, 0, 0);
}

int elliptic_trigger_tag_msg(void)
{
	return send_param_msg(36, 0, 0);
}

int elliptic_trigger_diagnostics_msg(void)
{
	return send_param_msg(15, 0, 0);
}

static const char *const ultrasound_enable_texts[] = { "Off", "On" };
static SOC_ENUM_SINGLE_EXT_DECL(elliptic_enable_enum, ultrasound_enable_texts);

static int elliptic_ultrasound_enable_get(struct snd_kcontrol *kcontrol,
					  struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = ultrasound_enable_cache;
	return 0;
}

static int elliptic_ultrasound_enable_set(struct snd_kcontrol *kcontrol,
					  struct snd_ctl_elem_value *ucontrol)
{
	uint32_t payload[4] = { 0 };

	ultrasound_enable_cache = (unsigned int)ucontrol->value.integer.value[0];

	if (ultrasound_enable_cache && !triggered_engine_info) {
		triggered_engine_info = true;
		elliptic_trigger_version_msg();
		elliptic_trigger_branch_msg();
		elliptic_trigger_tag_msg();
	}

	payload[0] = ultrasound_enable_cache ? 1 : 0;
	elliptic_data_io_write(ELLIPTIC_IO_MSG_WRITE,
			       (const char *)payload, sizeof(payload));
	return 0;
}

static int elliptic_ultrasound_rampdown_get(struct snd_kcontrol *kcontrol,
					    struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = 0;
	return 0;
}

static int elliptic_ultrasound_rampdown_set(struct snd_kcontrol *kcontrol,
					    struct snd_ctl_elem_value *ucontrol)
{
	if (ucontrol->value.integer.value[0]) {
		uint32_t payload[4] = { 0xffffffff, 0, 0, 0 };

		elliptic_data_io_write(ELLIPTIC_IO_MSG_WRITE,
				       (const char *)payload, sizeof(payload));
	}
	return 0;
}

static int elliptic_system_configuration_param_get(
	struct snd_kcontrol *kcontrol, struct snd_ctl_elem_value *ucontrol)
{
	struct soc_mixer_control *mc =
		(struct soc_mixer_control *)kcontrol->private_value;

	if (mc->reg != 0)
		return -EINVAL;

	if (mc->shift >= ELLIPTIC_SYS_CONFIG_PARAM_CUSTOM_BASE &&
	    mc->shift < ELLIPTIC_SYS_CONFIG_PARAM_CUSTOM_BASE +
			ELLIPTIC_SYS_CONFIG_PARAM_CUSTOM_COUNT) {
		ucontrol->value.integer.value[0] = 0;
		return 1;
	}

	switch (mc->shift) {
	case ELLIPTIC_SYS_CONFIG_PARAM_LATENCY:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.latency;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_SENSITIVITY:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.sensitivity;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_SPEAKER_SCALE:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.speaker_scaling[0];
		ucontrol->value.integer.value[1] =
			elliptic_system_configuration_cache.speaker_scaling[1];
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_MIC_INDEX:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.microphone_index;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_MODE:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.operation_mode;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_MODE_FLAGS:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.operation_mode_flags;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_LOG_LEVEL:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.log_level;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_SUSPEND:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.engine_suspend;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_INPUT:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.input_enabled;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_OUTPUT:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.output_enabled;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_EVENT:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.external_event;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_CALIB_METHOD:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.calibration_method;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_DEBUG_MODE:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.debug_mode;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_CONTEXT:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.context;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_CAPTURE:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.capture;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_TX_CHANNELS:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.tx_channels;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_LIBRARY_ID:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.library_id;
		break;
	default:
		pr_warn("[ELUS] illegal param id: %u\n", mc->shift);
		return -EINVAL;
	}

	return 1;
}

static int elliptic_system_configuration_param_put(
	struct snd_kcontrol *kcontrol, struct snd_ctl_elem_value *ucontrol)
{
	struct soc_mixer_control *mc =
		(struct soc_mixer_control *)kcontrol->private_value;
	int32_t v0 = (int32_t)ucontrol->value.integer.value[0];
	uint32_t param_id;
	uint32_t v1 = 0;

	if (mc->reg != 0)
		return -EINVAL;

	if (mc->shift >= ELLIPTIC_SYS_CONFIG_PARAM_CUSTOM_BASE &&
	    mc->shift < ELLIPTIC_SYS_CONFIG_PARAM_CUSTOM_BASE +
			ELLIPTIC_SYS_CONFIG_PARAM_CUSTOM_COUNT) {
		elliptic_system_configuration_cache
			.custom_settings[mc->shift -
					 ELLIPTIC_SYS_CONFIG_PARAM_CUSTOM_BASE] = v0;
		send_param_msg(mc->shift + 9, (uint32_t)v0, 0);
		return 0;
	}

	switch (mc->shift) {
	case ELLIPTIC_SYS_CONFIG_PARAM_LATENCY:
		elliptic_system_configuration_cache.latency = v0;
		param_id = 3;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_SENSITIVITY:
		elliptic_system_configuration_cache.sensitivity = v0;
		param_id = 2;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_SPEAKER_SCALE:
		elliptic_system_configuration_cache.speaker_scaling[0] = v0;
		v1 = (uint32_t)ucontrol->value.integer.value[1];
		elliptic_system_configuration_cache.speaker_scaling[1] = (int32_t)v1;
		param_id = 1;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_MIC_INDEX:
		elliptic_system_configuration_cache.microphone_index = v0;
		param_id = 4;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_MODE:
		elliptic_system_configuration_cache.operation_mode = v0;
		param_id = 5;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_MODE_FLAGS:
		elliptic_system_configuration_cache.operation_mode_flags = v0;
		param_id = 6;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_LOG_LEVEL:
		elliptic_system_configuration_cache.log_level = v0;
		param_id = 12;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_SUSPEND:
		elliptic_system_configuration_cache.engine_suspend = v0;
		param_id = 32;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_INPUT:
		elliptic_system_configuration_cache.input_enabled = v0;
		param_id = 33;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_OUTPUT:
		elliptic_system_configuration_cache.output_enabled = v0;
		param_id = 34;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_EVENT:
		elliptic_system_configuration_cache.external_event = v0;
		param_id = 35;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_CALIB_METHOD: {
		struct timespec64 ts;

		elliptic_system_configuration_cache.calibration_method = v0;
		ktime_get_real_ts64(&ts);
		v1 = (uint32_t)ts.tv_sec;
		param_id = 37;
		break;
	}
	case ELLIPTIC_SYS_CONFIG_PARAM_DEBUG_MODE:
		elliptic_system_configuration_cache.debug_mode = v0;
		param_id = 38;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_CONTEXT:
		elliptic_system_configuration_cache.context = v0;
		param_id = 40;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_CAPTURE:
		elliptic_system_configuration_cache.capture = v0;
		param_id = 41;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_TX_CHANNELS:
		elliptic_system_configuration_cache.tx_channels = v0;
		param_id = 42;
		break;
	case ELLIPTIC_SYS_CONFIG_PARAM_LIBRARY_ID:
		elliptic_system_configuration_cache.library_id = v0;
		param_id = 43;
		break;
	default:
		return -EINVAL;
	}

	send_param_msg(param_id, (uint32_t)v0, v1);
	return 0;
}

static int elliptic_calibration_param_get(struct snd_kcontrol *kcontrol,
					  struct snd_ctl_elem_value *ucontrol)
{
	struct soc_mixer_control *mc =
		(struct soc_mixer_control *)kcontrol->private_value;

	if (mc->reg != 1)
		return -EINVAL;

	switch (mc->shift) {
	case ELLIPTIC_CALIB_PARAM_STATE:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.calibration_state;
		break;
	case ELLIPTIC_CALIB_PARAM_PROFILE:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.calibration_profile;
		break;
	case ELLIPTIC_CALIB_PARAM_GAIN:
		ucontrol->value.integer.value[0] =
			elliptic_system_configuration_cache.ultrasound_gain;
		break;
	default:
		return -EINVAL;
	}

	return 1;
}

static int elliptic_calibration_param_put(struct snd_kcontrol *kcontrol,
					  struct snd_ctl_elem_value *ucontrol)
{
	struct soc_mixer_control *mc =
		(struct soc_mixer_control *)kcontrol->private_value;
	int32_t v0 = (int32_t)ucontrol->value.integer.value[0];
	uint32_t param_id;

	if (mc->reg != 1)
		return -EINVAL;

	switch (mc->shift) {
	case ELLIPTIC_CALIB_PARAM_STATE:
		elliptic_system_configuration_cache.calibration_state = v0;
		param_id = 8;
		break;
	case ELLIPTIC_CALIB_PARAM_PROFILE:
		elliptic_system_configuration_cache.calibration_profile = v0;
		param_id = 10;
		break;
	case ELLIPTIC_CALIB_PARAM_GAIN:
		elliptic_system_configuration_cache.ultrasound_gain = v0;
		param_id = 11;
		break;
	default:
		return -EINVAL;
	}

	send_param_msg(param_id, (uint32_t)v0, 0);
	return 0;
}

static int elliptic_system_configuration_get(struct snd_kcontrol *kcontrol,
					     struct snd_ctl_elem_value *ucontrol)
{
	memcpy(ucontrol->value.bytes.data, elliptic_system_configuration,
	       ELLIPTIC_SYSTEM_CONFIGURATION_SIZE);
	return 0;
}

static int elliptic_system_configuration_put(struct snd_kcontrol *kcontrol,
					     struct snd_ctl_elem_value *ucontrol)
{
	memcpy(elliptic_system_configuration, ucontrol->value.bytes.data,
	       ELLIPTIC_SYSTEM_CONFIGURATION_SIZE);
	return elliptic_data_io_write(ELLIPTIC_IO_MSG_WRITE,
				      elliptic_system_configuration,
				      ELLIPTIC_SYSTEM_CONFIGURATION_SIZE);
}

static int elliptic_calibration_data_get(struct snd_kcontrol *kcontrol,
					 struct snd_ctl_elem_value *ucontrol)
{
	memcpy(ucontrol->value.bytes.data,
	       elliptic_engine_calibration_data_cache,
	       ELLIPTIC_CALIBRATION_DATA_SIZE);
	return 0;
}

static int elliptic_calibration_data_put(struct snd_kcontrol *kcontrol,
					 struct snd_ctl_elem_value *ucontrol)
{
	memcpy(elliptic_engine_calibration_data_cache,
	       ucontrol->value.bytes.data,
	       ELLIPTIC_CALIBRATION_DATA_SIZE);
	return elliptic_data_io_write(ELLIPTIC_IO_MSG_WRITE,
				      elliptic_engine_calibration_data_cache,
				      ELLIPTIC_CALIBRATION_DATA_SIZE);
}

static int elliptic_calibration_v2_data_get(struct snd_kcontrol *kcontrol,
					    struct snd_ctl_elem_value *ucontrol)
{
	struct elliptic_shared_data_block *blk =
		elliptic_get_shared_obj(ELLIPTIC_OBJ_ID_CALIBRATION_V2_DATA);

	if (!blk || !blk->buffer)
		return -EINVAL;

	memcpy(ucontrol->value.bytes.data, blk->buffer,
	       ELLIPTIC_CALIBRATION_V2_DATA_SIZE);
	return 0;
}

static int elliptic_calibration_v2_data_put(struct snd_kcontrol *kcontrol,
					    struct snd_ctl_elem_value *ucontrol)
{
	memcpy(elliptic_engine_calibration_v2_data_cache,
	       ucontrol->value.bytes.data,
	       ELLIPTIC_CALIBRATION_V2_DATA_SIZE);
	return elliptic_data_io_write(ELLIPTIC_IO_MSG_WRITE,
				      elliptic_engine_calibration_v2_data_cache,
				      ELLIPTIC_CALIBRATION_V2_DATA_SIZE);
}

static int elliptic_version_data_get(struct snd_kcontrol *kcontrol,
				     struct snd_ctl_elem_value *ucontrol)
{
	memcpy(ucontrol->value.bytes.data, elliptic_engine_version_cache,
	       ELLIPTIC_VERSION_INFO_SIZE);
	return 0;
}

static int elliptic_version_data_put(struct snd_kcontrol *kcontrol,
				     struct snd_ctl_elem_value *ucontrol)
{
	return 0;
}

static int elliptic_branch_data_get(struct snd_kcontrol *kcontrol,
				    struct snd_ctl_elem_value *ucontrol)
{
	memcpy(ucontrol->value.bytes.data, elliptic_engine_branch_cache,
	       ELLIPTIC_BRANCH_INFO_SIZE);
	return 0;
}

static int elliptic_branch_data_put(struct snd_kcontrol *kcontrol,
				    struct snd_ctl_elem_value *ucontrol)
{
	return 0;
}

static int elliptic_tag_data_get(struct snd_kcontrol *kcontrol,
				 struct snd_ctl_elem_value *ucontrol)
{
	memcpy(ucontrol->value.bytes.data, elliptic_engine_tag_cache,
	       ELLIPTIC_TAG_INFO_SIZE);
	return 0;
}

static int elliptic_tag_data_put(struct snd_kcontrol *kcontrol,
				 struct snd_ctl_elem_value *ucontrol)
{
	return 0;
}

static int elliptic_diagnostics_data_get(struct snd_kcontrol *kcontrol,
					 struct snd_ctl_elem_value *ucontrol)
{
	memcpy(ucontrol->value.bytes.data,
	       elliptic_engine_diagnostics_data_cache,
	       ELLIPTIC_DIAGNOSTICS_DATA_SIZE);
	return 0;
}

static int elliptic_diagnostics_data_put(struct snd_kcontrol *kcontrol,
					 struct snd_ctl_elem_value *ucontrol)
{
	return 0;
}

static int elliptic_ultrasound_diagnostics_get(
	struct snd_kcontrol *kcontrol, struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = 0;
	return 0;
}

static int elliptic_ultrasound_request_diagnostics(
	struct snd_kcontrol *kcontrol, struct snd_ctl_elem_value *ucontrol)
{
	if (ucontrol->value.integer.value[0])
		elliptic_trigger_diagnostics_msg();
	return 0;
}

static int elliptic_ultrasound_tx_port_get(struct snd_kcontrol *kcontrol,
					   struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = ultrasound_tx_port_cache;
	return 0;
}

static int elliptic_ultrasound_tx_port_set(struct snd_kcontrol *kcontrol,
					   struct snd_ctl_elem_value *ucontrol)
{
	ultrasound_tx_port_cache = (unsigned int)ucontrol->value.integer.value[0];
	return 0;
}

static int elliptic_ultrasound_rx_port_get(struct snd_kcontrol *kcontrol,
					   struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = ultrasound_rx_port_cache;
	return 0;
}

static int elliptic_ultrasound_rx_port_set(struct snd_kcontrol *kcontrol,
					   struct snd_ctl_elem_value *ucontrol)
{
	ultrasound_rx_port_cache = (unsigned int)ucontrol->value.integer.value[0];
	return 0;
}

static int elliptic_ml_data_get(struct snd_kcontrol *kcontrol,
				struct snd_ctl_elem_value *ucontrol)
{
	memcpy(ucontrol->value.bytes.data, elliptic_engine_ml_data_cache,
	       ELLIPTIC_ML_DATA_SIZE);
	return 0;
}

static int elliptic_ml_data_put(struct snd_kcontrol *kcontrol,
				struct snd_ctl_elem_value *ucontrol)
{
	memcpy(elliptic_engine_ml_data_cache, ucontrol->value.bytes.data,
	       ELLIPTIC_ML_DATA_SIZE);
	return 0;
}

static int elliptic_sensor_data_get(struct snd_kcontrol *kcontrol,
				    struct snd_ctl_elem_value *ucontrol)
{
	memcpy(ucontrol->value.bytes.data, elliptic_engine_sensor_data_cache,
	       ELLIPTIC_SENSOR_DATA_SIZE);
	return 0;
}

static int elliptic_sensor_data_put(struct snd_kcontrol *kcontrol,
				    struct snd_ctl_elem_value *ucontrol)
{
	memcpy(elliptic_engine_sensor_data_cache, ucontrol->value.bytes.data,
	       ELLIPTIC_SENSOR_DATA_SIZE);
	return 0;
}

static const struct snd_kcontrol_new ultrasound_filter_mixer_controls[] = {
	SOC_ENUM_EXT("Ultrasound Enable", elliptic_enable_enum,
		     elliptic_ultrasound_enable_get,
		     elliptic_ultrasound_enable_set),
	SOC_ENUM_EXT("Ultrasound RampDown", elliptic_enable_enum,
		     elliptic_ultrasound_rampdown_get,
		     elliptic_ultrasound_rampdown_set),
	SOC_SINGLE_EXT("Ultrasound Latency", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_LATENCY, 10000, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Sensitivity", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_SENSITIVITY, 1000000, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_DOUBLE_EXT("Ultrasound Speaker Scaling", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_SPEAKER_SCALE, 0, 1000000, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Microphone Index", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_MIC_INDEX, 20, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Mode", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_MODE, 255, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Mode Flags", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_MODE_FLAGS, 256, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Calibration Profile", 1,
		       ELLIPTIC_CALIB_PARAM_PROFILE, 256, 0,
		       elliptic_calibration_param_get,
		       elliptic_calibration_param_put),
	SOC_SINGLE_EXT("Ultrasound Gain", 1,
		       ELLIPTIC_CALIB_PARAM_GAIN, 256, 0,
		       elliptic_calibration_param_get,
		       elliptic_calibration_param_put),
	SOC_SINGLE_EXT("Ultrasound Calibration State", 1,
		       ELLIPTIC_CALIB_PARAM_STATE, 256, 0,
		       elliptic_calibration_param_get,
		       elliptic_calibration_param_put),
	SND_SOC_BYTES_EXT("Ultrasound System Configuration",
			  ELLIPTIC_SYSTEM_CONFIGURATION_SIZE,
			  elliptic_system_configuration_get,
			  elliptic_system_configuration_put),
	SND_SOC_BYTES_EXT("Ultrasound Calibration Data",
			  ELLIPTIC_CALIBRATION_DATA_SIZE,
			  elliptic_calibration_data_get,
			  elliptic_calibration_data_put),
	SND_SOC_BYTES_EXT("Ultrasound Version",
			  ELLIPTIC_VERSION_INFO_SIZE,
			  elliptic_version_data_get,
			  elliptic_version_data_put),
	SND_SOC_BYTES_EXT("Ultrasound Branch",
			  ELLIPTIC_BRANCH_INFO_SIZE,
			  elliptic_branch_data_get,
			  elliptic_branch_data_put),
	SND_SOC_BYTES_EXT("Ultrasound Tag",
			  ELLIPTIC_TAG_INFO_SIZE,
			  elliptic_tag_data_get,
			  elliptic_tag_data_put),
	SOC_SINGLE_EXT("Ultrasound Log Level", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_LOG_LEVEL, 7, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SND_SOC_BYTES_EXT("Ultrasound Calibration Ext Data",
			  ELLIPTIC_CALIBRATION_V2_DATA_SIZE,
			  elliptic_calibration_v2_data_get,
			  elliptic_calibration_v2_data_put),
	SND_SOC_BYTES_EXT("Ultrasound Diagnostics Data",
			  ELLIPTIC_DIAGNOSTICS_DATA_SIZE,
			  elliptic_diagnostics_data_get,
			  elliptic_diagnostics_data_put),
	SOC_ENUM_EXT("Ultrasound Diagnostics Request", elliptic_enable_enum,
		     elliptic_ultrasound_diagnostics_get,
		     elliptic_ultrasound_request_diagnostics),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 0", 0, 7, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 1", 0, 8, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 2", 0, 9, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 3", 0, 10, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 4", 0, 11, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 5", 0, 12, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 6", 0, 13, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 7", 0, 14, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 8", 0, 15, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 9", 0, 16, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 10", 0, 17, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 11", 0, 18, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 12", 0, 19, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 13", 0, 20, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 14", 0, 21, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Custom Setting 15", 0, 22, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_ENUM_EXT("Ultrasound Tx Port", elliptic_enable_enum,
		     elliptic_ultrasound_tx_port_get,
		     elliptic_ultrasound_tx_port_set),
	SOC_ENUM_EXT("Ultrasound Rx Port", elliptic_enable_enum,
		     elliptic_ultrasound_rx_port_get,
		     elliptic_ultrasound_rx_port_set),
	SOC_SINGLE_EXT("Ultrasound Suspend", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_SUSPEND, 1, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Input", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_INPUT, 1, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Output", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_OUTPUT, 1, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Event", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_EVENT, 256, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Calibration Method", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_CALIB_METHOD, 256, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SND_SOC_BYTES_EXT("Ultrasound ML",
			  ELLIPTIC_ML_DATA_SIZE,
			  elliptic_ml_data_get,
			  elliptic_ml_data_put),
	SOC_SINGLE_EXT("Ultrasound Debug Mode", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_DEBUG_MODE, 256, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Context", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_CONTEXT, INT_MAX, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SND_SOC_BYTES_EXT("Ultrasound Sensor Data",
			  ELLIPTIC_SENSOR_DATA_SIZE,
			  elliptic_sensor_data_get,
			  elliptic_sensor_data_put),
	SOC_SINGLE_EXT("Ultrasound Capture", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_CAPTURE, 256, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Tx Channels", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_TX_CHANNELS, 16, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
	SOC_SINGLE_EXT("Ultrasound Library Id", 0,
		       ELLIPTIC_SYS_CONFIG_PARAM_LIBRARY_ID, 256, 0,
		       elliptic_system_configuration_param_get,
		       elliptic_system_configuration_param_put),
};

unsigned int elliptic_add_platform_controls(struct snd_soc_component *component)
{
	if (!component) {
		pr_err("[ELUS] Invalid mixer control component\n");
		return ARRAY_SIZE(ultrasound_filter_mixer_controls);
	}

	snd_soc_add_component_controls(
		component, ultrasound_filter_mixer_controls,
		ARRAY_SIZE(ultrasound_filter_mixer_controls));
	return ARRAY_SIZE(ultrasound_filter_mixer_controls);
}
EXPORT_SYMBOL_GPL(elliptic_add_platform_controls);
