/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __MTK_CMDQ_EXT_H__
#define __MTK_CMDQ_EXT_H__

#include <linux/types.h>

struct cmdq_pkt;

#define CMDQ_GPR_R03 3
#define CMDQ_MS_TO_TICK(ms) ((ms) * 26000)

int cmdq_pkt_sleep(struct cmdq_pkt *pkt, u32 tick, u16 gpr);

#endif
