/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: vdismsg.h 4380 2005-08-25 22:40:55Z mheffner $
 */
#ifndef __VDISMSG_H__
#define __VDISMSG_H__

vdi_return_t vdi_post_recv(vdidev_t dev, comm_t comm, struct vdi_wr *wr);
vdi_return_t vdi_post_send_fast(vdidev_t dev, comm_t comm, struct vdi_wr *wr,
    VAPI_sr_desc_t *sr);
vdi_return_t vdi_post_send(vdidev_t dev, comm_t comm, struct vdi_wr *wr,
    u_int32_t numwrs);

vdi_return_t vdi_smsg_send(vdidev_t dev, struct vdi_msg_request *mreq);
vdi_return_t vdi_smsg_recv(vdidev_t dev, struct vdi_msg_request *mreq);
vdi_return_t vdi_smsg_send_poll(vdidev_t dev, comm_t comm, int block);
vdi_return_t vdi_smsg_recv_poll(vdidev_t dev, struct vdi_msg_request *pendreq);

vdi_return_t vdi_smsg_sync_buffers(vdidev_t dev, comm_t comm);

vdi_return_t vdi_smsg_cancel(vdidev_t dev, struct vdi_msg_request *mreq);

vdi_return_t vdi_smsg_make_progress(vdidev_t dev);

vdi_return_t vdi_smsg_probe(vdidev_t dev, struct vdi_msg_request *mreq);

#include "vdismsgpak.h"

/* Match message requests. (XXX: flush out) */
#define VDI_MSGREQ_MATCH(req1, req2)					\
	(((req1)->tag == (req2)->tag) || (req1)->tag == VDI_TAG_ANY ||	\
	    (req2)->tag == VDI_TAG_ANY)

#endif /* !__VDISMSG_H__ */
