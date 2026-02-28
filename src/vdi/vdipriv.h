/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: vdipriv.h 4428 2005-09-12 21:15:51Z mheffner $
 */
#ifndef __VDIPRIV_H__
#define __VDIPRIV_H__

#include <stdlib.h>

#include <vapi.h>
#include <vapi_common.h>
#define __USE_GNU
#include <pthread.h>
#undef __USE_GNU

#ifdef WITH_CHKPT
#include <signal.h>
#endif

#include <ctypes.h>

#include "vdi.h"
#include "hash_table.h"
#include "linklist.h"
#include "inttree.h"
#include "uck_hashbin.h"

#ifndef MAXHOSTNAMELEN
#define MAXHOSTNAMELEN	64
#endif

#define DEFAULT_MAX_SRLIST_LEN	2

#define MODDECR(m, n)		(((m) + (n) - 1) % (n))
#define MODINCR(m, n)		(((m) + 1) % (n))

#define MODINCR_POW2(m, n)	(((m) + 1) & (n - 1))
#define MODDECR_POW2(m, n)	MODINCR_POW2((m) + (n) - 1, n)

/* 'b' must be "in front of" 'a' logically */
#define MODDIFF(a, b, n)	((b) > (a) ? (b - a) : (b - a) + (n))


#define FREE_CLEAR(a)						\
do {								\
	free(a);						\
	(a) = NULL;						\
} while(0)

#define LOOP_WAIT()		sched_yield()

#define VDI_SMSG_RECVBUFFER(comm, idx)	((comm)->buf_recv + (comm)->bufsize_recv * idx)

#define DIVROUNDUP(a, b)	((a) % (b) == 0 ? (a) / (b) : ((a) / (b)) + 1)

#include "bitmap.h"	/* XXX: uses buword_t */

typedef enum {
	VDI_DIR_SEND,
	VDI_DIR_RECV,
} vdi_dir_t;

typedef struct vdi_comm		*comm_t;

#define VDI_DIRTOSTR(d)	((d) == VDI_DIR_SEND ? "send" : "recv")
#define VDI_DIR_OPP(d)	((d) == VDI_DIR_SEND ? VDI_DIR_RECV : VDI_DIR_SEND)

struct vdi_mem_vapihnd {
	VAPI_mr_hndl_t		 hnd;
	VAPI_lkey_t		 lkey;
	VAPI_rkey_t		 rkey;
};

struct vdi_mem_hnd {
	struct vdi_mem_vapihnd	 vhnd;

	struct vdi_mem_region	*memreg;
};

struct vdi_smsg_packet {
	size_t			 buflen;
	void			*buf;
};

struct vdi_wr {
	struct vdi_smsg_packet	 pak;
	comm_t			 comm;

	int			 flags;
#define VDI_WR_FLAGS_PERSIST	(1<<0)
#define VDI_WR_FLAGS_DONE	(1<<1)
#define VDI_WR_FLAGS_RDMA	(1<<2)		/* use RDMA read/write */
#define VDI_WR_FLAGS_SIGNALED	(1<<3)		/* signal with CQE */
#define VDI_WR_FLAGS_SEND	(1<<4)
#define VDI_WR_FLAGS_SMSG	(1<<5)		/* short message */
#define VDI_WR_FLAGS_MPMSG	(1<<6)		/* multipart message */
#define VDI_WR_FLAGS_FENCE	(1<<7)		/* set fence bit */
#define VDI_WR_FLAGS_FETCHADD	(1<<8)		/* Fetch & Add op. */

	int64_t			 raddr;		/* remote addr (RDMA only) */
	VAPI_rkey_t		 rkey;		/* remote key (RDMA only) */
	struct vdi_mem_hnd	 mrhnd;		/* memory handle */
	struct vdi_mpmsg	*mpmsg;		/* XXX: shouldn't depend on
						 * struct vdi_mpmsg
						 * (MPMSG only)
						 */
	int			 part;		/* MPMSG part (MPMSG only) */
	struct vdi_pba_region	*pba;		/* PBA region (SMSG only) */

	uint64_t		 add;		/* Add op (fetch & add only) */

	void (*release)(vdidev_t, struct vdi_wr *);
	struct vdi_wr		*next;
};

struct vdi_pba_region {
	struct {
			int			 n;
			int		 	 size;
			void			*buf;
			int			 head, tail, credits;
			struct vdi_mem_hnd	 mrhnd;

	}		 recv;
#define VDI_PBAREG_RECVBUF(r, i)				\
	(void *)((char *)(r)->recv.buf + (r)->recv.size * (i))

	struct {
			int			 n;
			int			 size;
			void			*buf;
			int64_t			*addrs;
			int			 head, credits;
			struct vdi_mem_hnd	 mrhnd;
			struct vdi_wr		 fastwr;
			VAPI_sr_desc_t		 sr;
			VAPI_sg_lst_entry_t	 sglst;
			VAPI_rkey_t		 rkey;

	}		 send;
#define VDI_PBAREG_SENDBUF(r, i)				\
	(void *)((char *)(r)->send.buf + (r)->send.size * (i))

};

#ifdef WITH_SMP
#include "vdismp.h"
#endif

#include "vdivbuf.h"	/* vdi_bufzone_t definition */


struct vdi_cfg_opts {
	char			*key;
	int			 val;
};
typedef struct vdi_cfg_opts	*vdi_cfg_opts_t;

#include "mpc.h"	/* for mpc_conn_t definition */

struct vdi_dev {
	int			 flags;
#define VDI_DEV_FLAG_HCAOPENED	(1<<0)
#define VDI_DEV_FLAG_FROZEN	(1<<1)
#define VDI_DEV_FLAG_THRSTOPPED	(1<<2)
#define VDI_DEV_FLAG_SHUTDOWN	(1<<3)
#define VDI_DEV_FLAG_MPSLEEP	(1<<4)
#define VDI_DEV_FLAG_MPCUTTHRU	(1<<5)

	/* HCA properties */
	struct {
		VAPI_hca_id_t		*ids;
		u_int32_t		 num;
		VAPI_hca_hndl_t		 hnd;
		VAPI_hca_vendor_t	 cap_vendor;
		VAPI_hca_cap_t		 cap_card;

		/* Port properties (XXX: should support multiple) */
		struct {
			IB_port_t	 	id;
			VAPI_hca_port_t	 	prop;
		} port;
	} hca;

#ifdef WITH_CHKPT
	sigset_t _dv_sigs;
#endif

	char			 hname[MAXHOSTNAMELEN];

	mpc_conn_t		 mpc;

	VAPI_cq_hndl_t		 cq;
	EVAPI_compl_handler_hndl_t	comphnd;/* for clearing comp hand */
	EVAPI_async_handler_hndl_t	asynchnd;	/* for async hnd */
	int			 cqe_avail;	/* are there CQEs avail? */
	int			 npend_cqes;	/* # pending CQE's (MPMSG) */

	const char		*cfgfile;	/* config file */
	vdi_cfg_opts_t		 cfg;		/* config options */

	VAPI_pd_hndl_t		 pd;

#if 0	/* not implemented */
	VAPI_srq_hndl_t		 srq;		/* shared recv. queue */
#endif

	uck_hb_t		 comm_hb;
	bitmap_t		 comm_async_pend; /* pending async msgs */
	int			 ncomms;
	comm_t			 me;		/* self communicator */


	vdi_vbufzone_t		 vzones;
	vdi_vbufzone_t		 wvzones;

	uck_linklist_t		 mp_queue;	/* multipart message queue */
	int			 mp_seqno;	/* sequence number */

	pthread_t		 poll_thread;
	pthread_mutex_t		 poll_mut;
	pthread_cond_t		 poll_cond;

#ifdef WITH_SMP
	/* SMP support */
	int			 nsmp;
	int			 smp_fd;
	int			 smp_nparts;
	void			*smp_map;
	bitmap_t		 smp_bmap;
	struct vdi_smp_ops	*smp_ops;
#endif

	/* Support for self-to-self (ie., lazy programmers) */
	uck_linklist_t		 smsg_self;
	uck_linklist_t		 mpmsg_self;

	uck_linklist_t		 async_recvs;

	/* MPMSG */

	/*
	 * Hash table that stores the mappings from (seqno, commid,
	 * direction) to multipart message structure. This is used to
	 * associate incoming packets with a multipart message
	 * transfer structure. Accordingly, transfers are only added
	 * to the hash table once they've been associated with the
	 * peer's matching transfer.
	 */
	uck_htbl_t		 mpht;

	/*
	 * This list stores the multipart messages that have
	 * completed, but have not been polled for completion by the
	 * user.
	 */
	uck_linklist_t		 mp_done;

	/*
	 * This is the list of active multipart message transfers. New
	 * transfers are added at the tail and we process the list
	 * from head to tail to ensure we process the messages in the
	 * same order they are posted by the user.
	 */
	uck_linklist_t		 mp_active;

	/*
	 * This list contains all the multipart message transfers that
	 * are being received with source=VDI_COMM_ANY. They are
	 * listed here until they become associated with a particular
	 * transfer, and hence, a communicator. When matching
	 * non-associated transfers with packets, we must look at both
	 * the non-associated transfers in the specific communicator
	 * which a packet comes in on plus this list of globally
	 * non-associated transfers. The seqno numbers tell us the
	 * order to look through the transfers.
	 */
	uck_linklist_t		 mp_gnoassoc;

	/* Protects access to the mp_gnoassoc linked list. */
	pthread_mutex_t		 mp_gnoassoc_mut;

	/* Count the number of completed MPMSG's that must be pruned. */
	int			 mp_numdead;

#ifdef WITH_PROFILE
	int			 mp_sends, mp_recvs;
	int			 mp_async, mp_sync;
	int			 mp_cutthru;
	int			 prof_commany;
#endif

	u_int64_t		*barr, barrsave;/* RDMA barrier sync. */
#define VDI_BARR_REMOTE	0
#define VDI_BARR_LOCAL	1
	struct vdi_mem_hnd	 barrhnd;

	/*
	 * Memory registration caching stuff.
	 */

	/* Memory data structures */
	uck_htbl_t		 memht;		/* ptr --> size */
	uck_inttree_t		 memregs;	/* memory regions */

#ifdef WITH_MEMCACHE
	uck_inttree_t		 memallocs;	/* only the allocations */
#ifdef WITH_MEMCACHE_SAVE
	uck_linklist_t		 mem_saveallocs;
#endif
#endif

#ifdef WITH_PROFILE
	/* Memory profiling information. */
	int			 mem_freefullmiss, mem_freepartialmiss,
				    mem_freenomiss;
	int			 mem_reghit, mem_regmiss, mem_regadd,
				    mem_regupdate;
#ifdef WITH_MEMCACHE_SAVE
	int			 mem_savedalloc;
#endif
#endif

};

struct vdi_msg_request {
	enum {
		VDI_MSGREQ_MPMSG,
		VDI_MSGREQ_SMSG,
		VDI_MSGREQ_UNKNOWN,
	}			 type;		/* message type */
	int			 async;		/* is async? */
	void			*buf;		/* message buffer */
	int64_t			 len;		/* message length */
	vdi_dir_t		 dir;		/* direction */
	tag_t			 tag;		/* message tag */
	commid_t		 commid;	/* commid to send on */
	int			 complete;	/* is complete? */
	vdi_status_t	       	*status;
	int			 flags;
#define VDI_MSGREQ_FLAG_FREEBUF	VDI_ASYNCOP_FREEBUF	/* same as async. */
#define VDI_MSGREQ_FLAG_NOCOMP	VDI_ASYNCOP_NOCOMP	/* options	  */
#define	VDI_MSGREQ_FLAG_DISSOC	(1 << 3)		/* disassociated  */

	void			*hnd;		/* MPMSG ==> mpmsg handle
						 * SMSG ==> ??
						 */

	struct vdi_msg_request	*prev, *next;	/* SMSG: used in linking */
};

#define VDI_INIT_MSGREQ(mreq, _type, _async, _buf, _len, _dir, _tag, _commid, _status)\
do {									\
	(mreq)->type		= _type;				\
	(mreq)->async		= _async;				\
	(mreq)->buf		= _buf;					\
	(mreq)->len		= _len;					\
	(mreq)->dir		= _dir;					\
	(mreq)->tag		= _tag;					\
	(mreq)->commid		= _commid;				\
	(mreq)->complete	= 0;					\
	(mreq)->status		= _status;				\
	(mreq)->flags		= 0;					\
	(mreq)->hnd		= NULL;					\
	(mreq)->prev		= NULL;					\
	(mreq)->next		= NULL;					\
} while(0)


#endif /* !__VDIPRIV_H__ */
