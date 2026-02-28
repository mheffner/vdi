/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdifc.h 3235 2005-06-01 21:31:52Z mheffner $
 */

#ifndef __VDIFC_H__
#define __VDIFC_H__

#define VDI_SMSG_FC_UPDATE_CREDITS(r, cr)			\
do {								\
	(r)->send.credits += (cr);				\
	(cr) = 0;						\
} while(0)

#define VDI_SMSG_FC_GET_CREDITS(r)				\
	(r)->recv.credits

#define VDI_SMSG_FC_CLEAR_CREDITS(r)				\
	(r)->recv.credits = 0


vdi_return_t vdi_send_fc_update(vdidev_t dev, comm_t comm,
    struct vdi_pba_region *pba);

#endif /* !__VDIFC_H__ */
