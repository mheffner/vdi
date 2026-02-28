/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: vdimpmsg.h 4428 2005-09-12 21:15:51Z mheffner $
 */
#ifndef __VDIMPMSG_H__
#define __VDIMPMSG_H__

/* bring in vdi_smsg_pak_mpmsg_part */
#include "vdismsgpak.h"

/* ... and bitmap_t */
#include "bitmap.h"

struct vdi_mpmsg_rpart {
	VAPI_rkey_t		 rkey;
	int64_t			 addr;
};

struct vdi_mpmsg_lpart {
	char		 	 ref;	/* reference counter */
	int64_t			 addr;	/* address for SMP */
	struct vdi_mem_hnd	 mrhnd;	/* memory handle */
};

/* Multipart message structure */
struct vdi_mpmsg {
	int64_t		 chnksize;	/* max chunk size */
	int		 cparts;	/* # of completed parts, those that
					 * have been ACK'd by CQE entry or
					 * ACK'd via MPMSG pak. Transfer
					 * is completed when cparts == total
					 * parts.
					 */
	int		 avail;
	int		 maxposts;	/* This controls how many
					 * segments we post in a
					 * single packet. This should
					 * start at one and then
					 * monotonically increase for
					 * each post packet we send, up
					 * to the maximum window
					 * length. This models the TCP
					 * slow-start functionality.
					 */

	int		 winlen;	/* window length */
	struct vdi_mpmsg_lpart		*lparts;
	struct vdi_mpmsg_rpart		*rparts;

	bitmap_t	 bmap;		/* Bitmap for FIN, LPOST, and RPOST. */
#define VDI_MPMSG_BMAP_FIN		0
#define VDI_MPMSG_BMAP_LPOST		1
#define VDI_MPMSG_BMAP_RPOST		2
#define VDI_MPMSG_BMAP_STRIDE		3

	struct vdi_msg_request	*mreq;	/* message request info */

	struct vdi_mpmsg	*next, *prev;	/* chain links */

	/* These must be copies so that we can update based on message assoc.*/
	int		 seqno;
	int		 peer_seqno;	/* peer's seqno */
	tag_t		 tag;
	comm_t		 comm;		/* comm this mpmsg is associated with */

	pthread_mutex_t	 mut;		/* protects access to flags + cparts
					 * value
					 */
	pthread_cond_t	 cond;		/* cond. var. for signaling flags
					 * or cparts changes
					 */

	int		 flags;		/* flags: changes must have lock and
					 * must signal cond var when made
					 */
#define VDI_MPMSG_FLAG_COMPLETE	(1 << 0)	/* user called complete */
#define VDI_MPMSG_FLAG_DONE	(1 << 1)	/* transfer is done */
#define VDI_MPMSG_FLAG_ERROR	(1 << 2)	/* MPMSG failed */
#define VDI_MPMSG_FLAG_RESPONSE	(1 << 3)	/* has received a response */
#define VDI_MPMSG_FLAG_ASSOC	(1 << 4)	/* MPMSG is associated */
#define VDI_MPMSG_FLAG_CANCELED	(1 << 5)	/* MPMSG is canceled */
#define VDI_MPMSG_FLAG_CUTTHRU	(1 << 6)	/* was cut-thru, not in done */
};

#define VDI_MPMSG_PARTS(m)						\
	((((m)->mreq->len % (m)->chnksize) == 0) ?			\
	    (m)->mreq->len / (m)->chnksize :				\
	    ((m)->mreq->len / (m)->chnksize) + 1)

#define VDI_MPMSG_CHNKSIZE(m, n)					\
	MIN(((m)->mreq->len - ((m)->chnksize * ((int64_t)n))), (m)->chnksize)

#define VDI_MPMSG_CHNKADDR(m, p)					\
	((char *)(m)->mreq->buf + ((m)->chnksize * (p)))

#define ROUND_UP(a, n)	(((a) % (n)) == 0 ? (a) : (((a) + (n)) / (n)) * (n))

#define VDI_MPMSG_ISDONE(m)						\
((m)->flags & VDI_MPMSG_FLAG_DONE || (m)->flags & VDI_MPMSG_FLAG_ERROR)

#define VDI_MPMSG_ISCANCELED(m)						\
((m)->flags & VDI_MPMSG_FLAG_CANCELED && (m)->flags & VDI_MPMSG_FLAG_COMPLETE)

#define VDI_MPMSG_CTLMSG_FIELD(m, field)				\
	(((m)->type == VDI_SMSG_MSGTYPE_MPMSGPOST) ?			\
	    ((struct vdi_smsg_pak_mpmsg_posthdr *)(m)->data)->field :	\
	    ((struct vdi_smsg_pak_mpmsg_finhdr *)(m)->data)->field)

vdi_return_t	 vdi_mpmsg_handle_cqe(vdidev_t dev, struct vdi_wr *wr);
vdi_return_t	 vdi_mpmsg_sendrecv(vdidev_t dev, struct vdi_msg_request *mreq);
vdi_return_t	 vdi_mpmsg_wait(vdidev_t dev, struct vdi_mpmsg *mpmsg);
vdi_return_t	 vdi_mpmsg_poll(vdidev_t dev, struct vdi_mpmsg *mpmsg);
vdi_return_t	 vdi_mpmsg_probe(vdidev_t dev, struct vdi_msg_request *mreq);
void		*vdi_mpmsg_start_poll(void *data);
vdi_return_t	 vdi_mpmsg_init(vdidev_t dev);
vdi_return_t	 vdi_mpmsg_reinit_state(vdidev_t dev);
void		 vdi_mpmsg_uninit(vdidev_t dev);
vdi_return_t	 vdi_mpmsg_mark_complete(vdidev_t dev,
		    struct vdi_mpmsg *mpmsg);
vdi_return_t	 vdi_mpmsg_mark_canceled(struct vdi_mpmsg *mpmsg);

#endif /* !__VDIMPMSG_H__ */
