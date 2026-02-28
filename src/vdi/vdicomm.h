/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: vdicomm.h 4082 2005-08-02 19:40:40Z mheffner $
 */
#ifndef __VDICOMM_H__
#define __VDICOMM_H__

enum {
	VDI_COMM_STATE_ACTIVE,
	VDI_COMM_STATE_IDLE,
};

typedef uck_hb_bi_t	vdi_comm_iter_t;


struct vdi_comm_info {
	int32_t		qp_num;
	uint16_t	lid;
	char		hname[64];
};

struct vdi_comm {
	commid_t		 id;
	int			 flags;
#define VDI_COMM_FLAG_SEND_INIT	(1<<0)	/* initialized sender */
#define VDI_COMM_FLAG_RECV_INIT	(1<<1)	/* initialized receiver */
#define VDI_COMM_FLAG_REINIT	(1<<2)	/* Needs reinitialization */
#ifdef WITH_SMP
#define VDI_COMM_FLAG_SMP	(1<<3)	/* Is this process on the same node? */
#endif
#define VDI_COMM_ISINIT(a) \
((a)->flags & VDI_COMM_FLAG_SEND_INIT && (a)->flags & VDI_COMM_FLAG_RECV_INIT)

	VAPI_qp_hndl_t		 qp;
	VAPI_qp_prop_t		 qp_prop;
	struct vdi_comm_info	 cinfo;

	int			 rdmafc;

	int64_t			 barr_addr;
	VAPI_rkey_t		 barr_rkey;

	buword_t		 nfastposts;	/* Number of fast posts...
						 * if we exceed the number
						 * of fast posts before a comp.
						 * we must post a WR with
						 * completion.
						 */

	struct vdi_pba_region	 pba_data, pba_ctrl;

	uck_linklist_t		 pak_noassoc, mpmsg_noassoc;

	uck_linklist_t		 async_sends;

	pthread_mutex_t		 mut_poll;	/* protects polling recv
						 * (from mpmsg thread)
						 */

	pthread_mutex_t		 mut;	/* Mutex protects:
					 *	init state
					 *	pak_noassoc
					 *	mpmsg_noassoc
					 */
	pthread_cond_t		 cond;	/* Condvar signals:
					 *	init state change
					 *	pak_noassoc updates
					 */

	int			 mp_loop;	/* loop iteration last polled */
#ifdef WITH_SMP
	/* SMP support */
	int			 smp_fd;
	void			*smp_map;
#endif
};


#define VDI_COMM_ITER(li)		((comm_t)UCK_ITER_DATA(li))

#define VDI_COMM_SKIPME(d, comm)	if ((comm) == (d)->me) continue

#define VDI_COMM_FOREACH_ACTIVE(d, li, listk)			\
	for (li = uck_hb_bin_iter_init(&listk, (d)->comm_hb,	\
		 VDI_COMM_STATE_ACTIVE, UCK_ITER_FWD);		\
	     !UCK_ITER_ISDONE(li);				\
	     li = UCK_ITER_NEXT(li))


#define VDI_COMM_FOREACH_IDLE(d, li, listk)			\
	for (li = uck_hb_bin_iter_init(&listk, (d)->comm_hb,	\
		 VDI_COMM_STATE_IDLE, UCK_ITER_FWD);		\
	     !UCK_ITER_ISDONE(li);				\
	     li = UCK_ITER_NEXT(li))

#define VDI_COMM(d, c)			vdi_comm_fromid(d, c)


vdi_return_t	vdi_comms_init(vdidev_t dev);
comm_t		vdi_comm_create(vdidev_t dev);
vdi_return_t	vdi_comm_init(vdidev_t dev, comm_t comm);
vdi_return_t	vdi_comm_enable(vdidev_t dev, comm_t comm, int block);
vdi_return_t	vdi_comm_disable(vdidev_t dev, comm_t comm);
void		vdi_comm_uninit(vdidev_t dev, comm_t comm);
void		vdi_comm_destroy(vdidev_t dev, comm_t comm);
vdi_return_t	vdi_comm_add(vdidev_t dev, comm_t comm);
vdi_return_t	vdi_comm_mark_active(vdidev_t dev, comm_t comm);
vdi_return_t	vdi_comm_mark_idle(vdidev_t dev, comm_t comm);
comm_t		vdi_comm_fromid(vdidev_t dev, commid_t commid);
void		vdi_comms_mark_with_flag(vdidev_t dev, int markstate, int flag);


#endif /* !__VDICOMM_H__ */
