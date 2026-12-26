/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ELLIPTIC_DATA_IO_H_
#define _ELLIPTIC_DATA_IO_H_

#include <linux/types.h>

#define ELLIPTIC_IPI_TX_CHANNEL			43
#define ELLIPTIC_IPI_RX_CHANNEL			44
#define ELLIPTIC_IPI_MSG_LEN_SLOTS		10
#define ELLIPTIC_IPI_MAX_DATA_SIZE		32

#define ELLIPTIC_SCP_MEM_ID			14
#define ELLIPTIC_DRAM_BUF_SIZE			0x8000
#define ELLIPTIC_DRAM_SLOT_SIZE			0x200
#define ELLIPTIC_DRAM_MAX_COUNTER_DIFF		0x40

#define ELLIPTIC_IO_MSG_WRITE			2
#define ELLIPTIC_IO_MSG_INIT_DEBUG		7

/* Incoming SCP -> AP parameter IDs */
#define ELLIPTIC_PARAM_ID_SENSOR_EVENT		3
#define ELLIPTIC_PARAM_ID_CALIBRATION		11
#define ELLIPTIC_PARAM_ID_VERSION		12
#define ELLIPTIC_PARAM_ID_BRANCH		14
#define ELLIPTIC_PARAM_ID_CALIBRATION_V2	15
#define ELLIPTIC_PARAM_ID_DIAGNOSTICS		17
#define ELLIPTIC_PARAM_ID_TAG			18

/* Shared data block IDs (used with elliptic_get_shared_obj) */
#define ELLIPTIC_OBJ_ID_CALIBRATION_DATA	1
#define ELLIPTIC_OBJ_ID_VERSION_INFO		2
#define ELLIPTIC_OBJ_ID_BRANCH_INFO		3
#define ELLIPTIC_OBJ_ID_CALIBRATION_V2_DATA	4
#define ELLIPTIC_OBJ_ID_DIAGNOSTICS_DATA	5
#define ELLIPTIC_OBJ_ID_TAG_INFO		6
#define ELLIPTIC_OBJ_ID_ML_DATA			7
#define ELLIPTIC_OBJ_ID_SENSOR_DATA		8

struct elliptic_ipi_host_msg {
	uint32_t header_id;
	uint32_t length;
	uint8_t data[ELLIPTIC_IPI_MAX_DATA_SIZE];
} __packed;

struct elliptic_ipi_scp_msg {
	uint32_t parameter_id;
	uint16_t ipi_counter;
	uint16_t payload_size;
	uint8_t data[ELLIPTIC_IPI_MAX_DATA_SIZE];
} __packed;

struct elliptic_shared_data_block {
	uint64_t object_id;
	uint64_t size;
	void *buffer;
};

int elliptic_data_io_initialize(void);
void elliptic_data_io_cleanup(void);
int elliptic_data_io_write(uint32_t message_id, const char *data,
			   size_t data_size);
int elliptic_debug_io_open(void);
int elliptic_debug_io_close(void);

struct elliptic_shared_data_block *elliptic_get_shared_obj(uint64_t object_id);

#endif /* _ELLIPTIC_DATA_IO_H_ */
