/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _KJ7_MEDIATEK_DRM_H
#define _KJ7_MEDIATEK_DRM_H

#include <uapi/drm/drm.h>

#ifndef MTK_SUBMIT_NO_IMPLICIT
#define MTK_SUBMIT_NO_IMPLICIT   0x0
#define MTK_SUBMIT_IN_FENCE      0x1
#define MTK_SUBMIT_OUT_FENCE     0x2
#endif

struct msync_level_table {
	unsigned int level_id;
	unsigned int level_fps;
	unsigned int max_fps;
	unsigned int min_fps;
};

struct msync_parameter_table {
	unsigned int msync_max_fps;
	unsigned int msync_min_fps;
	unsigned int msync_level_num;
	struct msync_level_table *level_tb;
};

#endif /* _KJ7_MEDIATEK_DRM_H */
