/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: vdismsgpak.h 4281 2005-08-15 18:02:46Z mheffner $
 */
#ifndef __VDISMSG_PAK_H__
#define __VDISMSG_PAK_H__

#define VDI_CNTL_BUFSIZE				\
	(VDI_SMSG_PAK_FRAMEHDR_SIZE +			\
	sizeof(struct vdi_smsg_pak_msghdr) +		\
	sizeof(struct vdi_smsg_pak_mpmsg_posthdr) +	\
	sizeof(struct vdi_smsg_pak_mpmsg_ppart) * VDI_CNTL_MAXPOSTS)

#define VDI_SMSG_BUF2FRAME(a)		((struct vdi_smsg_pak_frhdr *)(a))
#define VDI_SMSG_BUF2MSG(a)		((struct vdi_smsg_pak_msghdr *)((VDI_SMSG_BUF2FRAME(a))->data))
#define VDI_SMSG_PAK2FRAME(a)	       	VDI_SMSG_BUF2FRAME((a)->buf)
#define VDI_SMSG_PAK2MSG(a)		VDI_SMSG_BUF2MSG((a)->buf)
#define VDI_SMSG_NEXTMSG(m)		(struct vdi_smsg_pak_msghdr *)((m)->data + (m)->size)

#define VDI_SMSG_PAK_FRAMEHDR_SIZE	(sizeof(struct vdi_smsg_pak_frhdr) + sizeof(uint32_t))

#define VDI_SMSG_PAK_UPDATEFRAMESIZE(p)					\
	(p)->buflen =							\
	    sizeof(struct vdi_smsg_pak_msghdr) + VDI_SMSG_PAK2MSG(p)->size

#define VDI_SMSG_PRIMARY_HEADFLAG	0xabababab
#define VDI_SMSG_SECONDARY_HEADFLAG	0xefefefef

/* Packet frame header */
struct vdi_smsg_pak_frhdr {
	int32_t			 size;
	uint32_t		 hflag;	/*size matches VDI_SMSG_PAK_FRAMESIZE*/
	int32_t			 credits;

	/* Upper 16-bits used for sender/receiver specific flags,
	 * lower 16-bits are common flags.
	 */
	int32_t			 flags;
#define VDI_SMSG_PAK_FRHDR_SET_FLAG(fr, f)	(fr)->flags |= f
#define VDI_SMSG_PAK_FRHDR_CLEAR_FLAG(fr, f)	(fr)->flags &= ~(f)
#define VDI_SMSG_PAK_FRHDR_ISSET_FLAG(fr, f)	((fr)->flags & f)

	/* Common flags */

	/* Receiver specific flags */
#define FRHDR_FLAG_RECV_USED	(1<<16)		/* Recv: buffer validated */

	char			 data[];
};

struct vdi_smsg_pak_msghdr {
	int32_t			 size;
	int32_t			 type;
	tag_t			 tag;
	char			 data[];
};

/* struct vdi_smsg_pak_msghdr::type is defined as below */
typedef enum {
	VDI_SMSG_MSGTYPE_DATA,
	VDI_SMSG_MSGTYPE_INIT,
	VDI_SMSG_MSGTYPE_MPMSGPOST,
	VDI_SMSG_MSGTYPE_MPMSGFIN,
} VDI_SMSG_MSGTYPE;


struct vdi_smsg_pak_inithdr {
	int64_t			 barr_addr;
	VAPI_rkey_t		 barr_rkey;
	int32_t			 nbufs;
	int32_t			 bufsize;
	VAPI_rkey_t		 rkey;
	int64_t			 addrs[];
};

/* multipart message post-part */
struct vdi_smsg_pak_mpmsg_ppart {
	int64_t		 	 addr;
	VAPI_rkey_t	 	 rkey;
	int32_t		 	 part;
};

struct vdi_smsg_pak_mpmsg_posthdr {
	int32_t			 seqno;
#ifdef WITH_CHKPT
	int64_t			 epoch;		/* DV */
#endif
	int32_t			 dir;
	int32_t			 len;		/* full MPMSG length */
	int32_t			 pparts;	/* pre-posted parts */
	struct vdi_smsg_pak_mpmsg_ppart	parts[];
};

struct vdi_smsg_pak_mpmsg_finhdr {
	int32_t			 seqno;
	int32_t			 dir;
	int32_t			 len;		/* full MPMSG length */
	int32_t			 cparts;
	int32_t			 parts[];
};

static inline int32_t
vdi_smsg_pak_frame_size(struct vdi_smsg_packet *pak)
{

	return ((struct vdi_smsg_pak_frhdr *)pak->buf)->size;
}

static inline void
vdi_smsg_packet_package(struct vdi_smsg_packet *pak)
{
	uint32_t tail;
	struct vdi_smsg_pak_frhdr *fr;

	/* determine current data at tailflag location */
	tail = *(uint32_t *)((char *)pak->buf +
	    sizeof(struct vdi_smsg_pak_frhdr) + pak->buflen);
	tail = (tail != VDI_SMSG_PRIMARY_HEADFLAG) ? VDI_SMSG_PRIMARY_HEADFLAG :
	    VDI_SMSG_SECONDARY_HEADFLAG;

	fr = (struct vdi_smsg_pak_frhdr *)pak->buf;
	fr->size = pak->buflen;
	fr->hflag = tail;
	fr->flags = fr->flags;
	fr->credits = 0;

	*(uint32_t *)(fr->data + fr->size) = tail;
}


char * vdi_smsg_packet_getbuffer(struct vdi_smsg_packet *pak);
int vdi_smsg_packet_hasFC(vdidev_t dev, commid_t commid, int idx);
struct vdi_smsg_pak_fchdr *vdi_smsg_packet_getFC(vdidev_t dev, commid_t commid,
    int idx);


#endif /* !__VDISMSG_PAK_H__ */
