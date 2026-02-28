/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdiutil.c 3519 2005-06-21 18:38:15Z mheffner $");

#include <unistd.h>

#include "vdipriv.h"
#include "vdilog.h"
#include "vdivbuf.h"
#include "vdiutil.h"

#define VDI_PAGESIZE	4096

void
vdi_touch_memory_range(void *buf, int64_t len)
{
	char *data = (char *)buf;
	char c;
	int64_t i;

	for (i = 0; i < len; i += VDI_PAGESIZE/2) {
		memcpy(&c, data + i, sizeof(c));
		memcpy(data + i, &c, sizeof(c));
	}

	/* touch last byte that might be at the edge of a new page */
	memcpy(&c, data + len - 1, sizeof(c));
	memcpy(data + len - 1, &c, sizeof(c));
}

void
vdi_release_tempwr(vdidev_t dev, struct vdi_wr *wr)
{

	vdi_vbuf_release_vbuf(dev, dev->wvzones, wr->pak.buf);
	vdi_vbuf_release_vbuf(dev, dev->vzones, wr);
}

void
vdi_release_tempwr_nowvbuf(vdidev_t dev, struct vdi_wr *wr)
{

	vdi_vbuf_release_vbuf(dev, dev->vzones, wr);
}

void
vdi_async_handler(VAPI_hca_hndl_t hca __argunused, VAPI_event_record_t *event,
    void *data)
{
	vdidev_t dev;

	dev = (vdidev_t)data;

	if (event != NULL)
		VDI_LOG("ASYNC event of type: %s",
		    VAPI_event_record_sym(event->type));
	else
		VDI_LOG("ASYNC event with NULL event");
}
