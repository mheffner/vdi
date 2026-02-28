/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: vdiconsts.h 4295 2005-08-16 01:23:23Z mheffner $
 */

/* Various constants for VAPI/VDI. */

#ifndef __VDICONSTS_H__
#define __VDICONSTS_H__

#define VDI_CONFFILE			"/etc/vdi.conf"

#define CFG(x)				dev->cfg[x].val

/* These must align with 'cfg_opts_default' in vdiinit.c. */
enum {
	VDI_DEFAULT_VBUFS = 0,
	VDI_DEFAULT_VBUFSIZE,
	VDI_DEFAULT_CHNKSIZE,
	VDI_DEFAULT_WINLEN,
	VDI_SMSG_BUFSIZE,
	VDI_SMSG_NBUFS,
#ifdef WITH_SMP
	VDI_SMP_NPARTS_NODE,
	VDI_SMP_PARTLEN,
#endif
};

#define VDI_DEFAULT_MEMHTSIZE		8192
#define VDI_MPMSG_DEFAULT_HTSIZE	256
#define VDI_CFG_DEFAULT_SIZE		128
#define VDI_MAX_COMMS			1024

#define DEFAULT_MAX_CQ_SIZE		40000
#define DEFAULT_MAX_WQE			10000
#define DEFAULT_PKEY_IX			0
#define DEFAULT_SG_LISTSIZE		1

#define	VDI_CNTL_NBUFS			32
#define VDI_CNTL_MAXPOSTS		128

/* Pipelining controls. */
#define VDI_MPMSG_MAXPOST		4	/* max # to post at once */
#define VDI_MPMSG_MAXSEND		1	/* max # to xfer at once */

/*
 * Darwin driver only supports four outstanding RDMA reads as target. :-/
 */
#ifdef _DARWIN
#define DEFAULT_QP_OUS_RD_ATOM		4
#else
#define DEFAULT_QP_OUS_RD_ATOM		8
#endif
#define DEFAULT_MTU			MTU1024
#define DEFAULT_PSN			0
#define DEFAULT_MIN_RNR_TIMER		5
#define DEFAULT_SERVICE_LEVEL		0
#define DEFAULT_STATIC_RATE		0
#define DEFAULT_SRC_PATH_BITS		0
#define DEFAULT_TIME_OUT		18
#define DEFAULT_RETRY_COUNT		7
#define DEFAULT_RNR_RETRY		7
#define DEFAULT_MAX_RDMA_DST_OPS	48

/* Max number of outstanding fast posts before posting a completion. */
#define MAX_FASTPOSTS_NOCOMP		(DEFAULT_MAX_WQE >> 1)

#endif /* !__VDICONSTS_H__ */
