/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdiutil.h 3651 2005-07-05 17:46:05Z mheffner $
 */

#ifndef __VDIUTIL_H__
#define __VDIUTIL_H__

void vdi_touch_memory_range(void *buf, int64_t len);
void vdi_release_tempwr(vdidev_t dev, struct vdi_wr *wr);
void vdi_release_tempwr_nowvbuf(vdidev_t dev, struct vdi_wr *wr);

void vdi_async_handler(VAPI_hca_hndl_t hca, VAPI_event_record_t *event,
    void *data);

#endif /* !__VDIUTIL_H__ */
