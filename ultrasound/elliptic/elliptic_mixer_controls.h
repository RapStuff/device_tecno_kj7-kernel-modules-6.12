/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ELLIPTIC_MIXER_CONTROLS_H_
#define _ELLIPTIC_MIXER_CONTROLS_H_

#include <sound/soc.h>

#define ELLIPTIC_SYSTEM_CONFIGURATION_SIZE	96
#define ELLIPTIC_CALIBRATION_DATA_SIZE		64
#define ELLIPTIC_CALIBRATION_V2_DATA_SIZE	448
#define ELLIPTIC_VERSION_INFO_SIZE		16
#define ELLIPTIC_BRANCH_INFO_SIZE		128
#define ELLIPTIC_TAG_INFO_SIZE			128
#define ELLIPTIC_DIAGNOSTICS_DATA_SIZE		448
#define ELLIPTIC_ML_DATA_SIZE			432
#define ELLIPTIC_SENSOR_DATA_SIZE		68

#define ELLIPTIC_SYS_CONFIG_PARAM_LATENCY	0
#define ELLIPTIC_SYS_CONFIG_PARAM_SENSITIVITY	1
#define ELLIPTIC_SYS_CONFIG_PARAM_SPEAKER_SCALE	2
#define ELLIPTIC_SYS_CONFIG_PARAM_MIC_INDEX	3
#define ELLIPTIC_SYS_CONFIG_PARAM_MODE		4
#define ELLIPTIC_SYS_CONFIG_PARAM_MODE_FLAGS	5
#define ELLIPTIC_SYS_CONFIG_PARAM_LOG_LEVEL	6
#define ELLIPTIC_SYS_CONFIG_PARAM_CUSTOM_BASE	7
#define ELLIPTIC_SYS_CONFIG_PARAM_CUSTOM_COUNT	16
#define ELLIPTIC_SYS_CONFIG_PARAM_SUSPEND	23
#define ELLIPTIC_SYS_CONFIG_PARAM_INPUT		24
#define ELLIPTIC_SYS_CONFIG_PARAM_OUTPUT	25
#define ELLIPTIC_SYS_CONFIG_PARAM_EVENT		26
#define ELLIPTIC_SYS_CONFIG_PARAM_CALIB_METHOD	27
#define ELLIPTIC_SYS_CONFIG_PARAM_DEBUG_MODE	28
#define ELLIPTIC_SYS_CONFIG_PARAM_CONTEXT	30
#define ELLIPTIC_SYS_CONFIG_PARAM_CAPTURE	31
#define ELLIPTIC_SYS_CONFIG_PARAM_TX_CHANNELS	32
#define ELLIPTIC_SYS_CONFIG_PARAM_LIBRARY_ID	33

#define ELLIPTIC_CALIB_PARAM_STATE		0
#define ELLIPTIC_CALIB_PARAM_PROFILE		1
#define ELLIPTIC_CALIB_PARAM_GAIN		2

struct elliptic_system_configuration_cache_t {
	int32_t speaker_scaling[2];
	int32_t sensitivity;
	int32_t latency;
	int32_t microphone_index;
	int32_t operation_mode;
	int32_t operation_mode_flags;
	int32_t component_gain_change;
	int32_t calibration_state;
	int32_t engine_suspend;
	int32_t calibration_profile;
	int32_t ultrasound_gain;
	int32_t log_level;
	int32_t custom_settings[ELLIPTIC_SYS_CONFIG_PARAM_CUSTOM_COUNT];
	int32_t input_enabled;
	int32_t output_enabled;
	int32_t external_event;
	int32_t calibration_method;
	int32_t debug_mode;
	int32_t context;
	int32_t capture;
	int32_t tx_channels;
	int32_t library_id;
};

extern struct elliptic_system_configuration_cache_t
	elliptic_system_configuration_cache;
extern unsigned int ultrasound_enable_cache;

extern uint8_t elliptic_engine_calibration_data_cache[ELLIPTIC_CALIBRATION_DATA_SIZE];
extern uint8_t elliptic_engine_calibration_v2_data_cache[ELLIPTIC_CALIBRATION_V2_DATA_SIZE];
extern uint8_t elliptic_engine_version_cache[ELLIPTIC_VERSION_INFO_SIZE];
extern uint8_t elliptic_engine_branch_cache[ELLIPTIC_BRANCH_INFO_SIZE];
extern uint8_t elliptic_engine_tag_cache[ELLIPTIC_TAG_INFO_SIZE];
extern uint8_t elliptic_engine_diagnostics_data_cache[ELLIPTIC_DIAGNOSTICS_DATA_SIZE];
extern uint8_t elliptic_engine_ml_data_cache[ELLIPTIC_ML_DATA_SIZE];
extern uint8_t elliptic_engine_sensor_data_cache[512];

unsigned int elliptic_add_platform_controls(struct snd_soc_component *component);
int elliptic_notify_gain_change_msg(int component_type, int gaindb);
int elliptic_trigger_version_msg(void);
int elliptic_trigger_branch_msg(void);
int elliptic_trigger_tag_msg(void);
int elliptic_trigger_diagnostics_msg(void);

#endif /* _ELLIPTIC_MIXER_CONTROLS_H_ */
