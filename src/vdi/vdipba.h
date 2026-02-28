/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdipba.h 3539 2005-06-22 21:18:50Z mheffner $
 */

#ifndef __VDIPBA_H__
#define __VDIPBA_H__

struct vdi_pba_recv_buffer {
	struct vdi_smsg_pak_frhdr	*fr;
	int				 _idx;
	comm_t				 comm;
};

typedef int (*recv_cmpbuf)(vdidev_t, comm_t, struct vdi_smsg_pak_frhdr *,
    void *);

/* Test whether there are enough credits available to post to the
 * PBA. This leaves room for a flow control packet by always leaving a
 * single slot open.
 */
#define VDI_PBA_CANSEND(p)	((p)->send.credits > 1)

vdi_return_t vdi_pba_init_recv_buffers(vdidev_t dev, comm_t comm);
vdi_return_t vdi_pba_build_send_buffers(vdidev_t dev, comm_t comm,
    struct vdi_smsg_pak_msghdr *msg);
vdi_return_t vdi_pba_get_send_wr(vdidev_t dev, comm_t comm,
    struct vdi_pba_region *pba, struct vdi_wr *wr, int block);
vdi_return_t vdi_pba_get_send_wr_fast(vdidev_t dev, comm_t comm,
    struct vdi_pba_region *pba, int block);
vdi_return_t vdi_pba_find_recv_buffer(vdidev_t dev, comm_t comm,
    recv_cmpbuf cmprbuf, void *data, struct vdi_pba_recv_buffer *buf,
    struct vdi_pba_region *pba, int block);
vdi_return_t vdi_pba_reap_credits(vdidev_t dev, comm_t comm,
    struct vdi_pba_region *pba, int block);
vdi_return_t vdi_pba_release_recv_buffer(vdidev_t dev, comm_t comm,
    struct vdi_pba_recv_buffer *buf, struct vdi_pba_region *pba);
vdi_return_t vdi_pba_sync_buffers(vdidev_t dev, comm_t comm);
vdi_return_t vdi_pba_uninit_comm(vdidev_t dev, comm_t comm);

static inline int
vdi_pba_validate_recv_buffer(volatile struct vdi_smsg_pak_frhdr *fr)
{

	/* First, check to see that the header flag has been
	 * written. The header flag is set to zero when we release the
	 * buffer, so this should indicate that a write has been
	 * started to this memory region.
	 *
	 * Second, check whether the tail flag has been written by
	 * comparing it with the value of the head flag.
	 */

	return (fr->hflag != 0 &&
	    fr->hflag == *(volatile uint32_t *)(fr->data + fr->size));
}


#endif /* !__VDIPBA_H__ */
