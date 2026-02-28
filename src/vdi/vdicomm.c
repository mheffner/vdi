/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdicomm.c 4045 2005-07-29 21:18:15Z mheffner $");

#include "vdipriv.h"
#include "vdicomm.h"
#include "vdismsgpak.h"
#include "vdilog.h"
#include "vdiconsts.h"
#include "vdichkpt.h"
#include "vdilock.h"
#include "vdipba.h"

#include "uck_hashbin.h"

static int comm_id = 0;

static uck_hb_id_t comm_bin_ids[] =
{
	VDI_COMM_STATE_ACTIVE,
	VDI_COMM_STATE_IDLE,
};

/* Unordered lists. */
static uck_comp_lt_t *comm_bin_lts[] =
{
	NULL,
	NULL,
};

vdi_return_t
vdi_comms_init(vdidev_t dev)
{

	dev->comm_hb = uck_hb_create(VDI_MAX_COMMS, comm_bin_ids, comm_bin_lts,
	    sizeof(comm_bin_ids) / sizeof(comm_bin_ids[0]), FALSE);
	if (dev->comm_hb == NULL)
		return VDI_RET_ERR_ALLOC;

	return VDI_RET_OK;
}

comm_t
vdi_comm_create(vdidev_t dev)
{
	comm_t comm;

	comm = calloc(1, sizeof(struct vdi_comm));
	if (comm == NULL) {
		VDI_LOG("Allocation failed for communicator");
		return NULL;
	}

	comm->id = comm_id++;

	if (pthread_mutex_init(&comm->mut, NULL) != 0) {
		VDI_LOG("Failed to initialize mutex");
		free(comm);
		return NULL;
	}

	if (pthread_mutex_init(&comm->mut_poll, NULL) != 0) {
		VDI_LOG("Failed to initialize mutex");
		pthread_mutex_destroy(&comm->mut);
		free(comm);
		return NULL;
	}

	if (pthread_cond_init(&comm->cond, NULL) != 0) {
		VDI_LOG("Failed to initialize comm cond var");
		pthread_mutex_destroy(&comm->mut_poll);
		pthread_mutex_destroy(&comm->mut);
		free(comm);
		return NULL;
	}

	return comm;
}

vdi_return_t
vdi_comm_init(vdidev_t dev, comm_t comm)
{
	VAPI_qp_init_attr_t qpattr;
	VAPI_ret_t vret;

	qpattr.sq_cq_hndl 	= dev->cq;
	qpattr.rq_cq_hndl	= dev->cq;
	qpattr.rdd_hndl		= 0;
	qpattr.sq_sig_type	= VAPI_SIGNAL_REQ_WR;
	qpattr.rq_sig_type	= VAPI_SIGNAL_REQ_WR;
	qpattr.pd_hndl		= dev->pd;
	qpattr.ts_type		= VAPI_TS_RC;

	qpattr.cap.max_oust_wr_sq	= DEFAULT_MAX_WQE;
	qpattr.cap.max_oust_wr_rq	= DEFAULT_MAX_WQE;
	qpattr.cap.max_sg_size_sq	= DEFAULT_SG_LISTSIZE;
	qpattr.cap.max_sg_size_rq	= DEFAULT_SG_LISTSIZE;
	qpattr.cap.max_inline_data_sq	= 1;

	VAPI_RET(VAPI_create_qp(dev->hca.hnd, &qpattr, &comm->qp,
	    &comm->qp_prop), vret);
	if (VDI_VAPI_FAILED(vret)) {
		VDI_VAPI_LOG(vret, "Failed to create QP for comm");
		return VDI_RET_ERR_INTERNAL;
	}

	comm->rdmafc = DEFAULT_QP_OUS_RD_ATOM;

	return VDI_RET_OK;
}

vdi_return_t
vdi_comm_enable(vdidev_t dev, comm_t comm, int block)
{

	VDI_DEBUG("Entering initialization phase for comm: %d", comm->id);

	assert(comm != dev->me);

	MUTEX_LOCK(comm->mut);
	if (!(comm->flags & VDI_COMM_FLAG_RECV_INIT) &&
	    VDI_FAILED(vdi_pba_init_recv_buffers(dev, comm))) {
		MUTEX_UNLOCK(comm->mut);
		return VDI_RET_ERR_INTERNAL;
	}

	/*
	 * Wait until a CQE arrives to initialize this channel only if
	 * we are blocking.
	 */
	if (block)
		while (!VDI_COMM_ISINIT(comm))
			COND_WAIT(comm->cond, comm->mut);
	MUTEX_UNLOCK(comm->mut);

	vdi_comm_mark_active(dev, comm);

	return VDI_RET_OK;
}

vdi_return_t
vdi_comm_disable(vdidev_t dev, comm_t comm)
{
	vdi_return_t ret;

	ret = vdi_pba_uninit_comm(dev, comm);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to uninitialize comm %d", comm->id);
		return ret;
	}

	vdi_comm_mark_idle(dev, comm);

	return VDI_RET_OK;
}

void
vdi_comm_uninit(vdidev_t dev, comm_t comm)
{
	vdi_return_t ret;

	VAPI_RET(VAPI_destroy_qp(dev->hca.hnd, comm->qp), ret);
	if (VDI_VAPI_FAILED(ret))
		VDI_VAPI_LOG(ret,
		    "QP[%d] could not be destroyed", comm->id);
}

void
vdi_comm_destroy(vdidev_t dev, comm_t comm)
{

	/* destory mutex and cond var */
	pthread_mutex_destroy(&comm->mut);
	pthread_mutex_destroy(&comm->mut_poll);
	pthread_cond_destroy(&comm->cond);

	free(comm);
}


vdi_return_t
vdi_comm_add(vdidev_t dev, comm_t comm)
{

	if (uck_hb_insert(dev->comm_hb, VDI_COMM_STATE_IDLE, &comm->id,
	    sizeof(comm->id), comm) != 0)
		return VDI_RET_ERR_INTERNAL;
	else
		return VDI_RET_OK;
}

vdi_return_t
vdi_comm_mark_active(vdidev_t dev, comm_t comm)
{

	if (uck_hb_moveto(dev->comm_hb, VDI_COMM_STATE_ACTIVE,
	    &comm->id, sizeof(comm->id)) != 0)
		return VDI_RET_ERR_INTERNAL;
	else
		return VDI_RET_OK;
}

vdi_return_t
vdi_comm_mark_idle(vdidev_t dev, comm_t comm)
{

	if (uck_hb_moveto(dev->comm_hb, VDI_COMM_STATE_IDLE,
	    &comm->id, sizeof(comm->id)) != 0)
		return VDI_RET_ERR_INTERNAL;
	else
		return VDI_RET_OK;
}

comm_t
vdi_comm_fromid(vdidev_t dev, commid_t commid)
{
	void *ret;

	if (uck_hb_find(dev->comm_hb, &commid, sizeof(commid), &ret) == 0)
		return (comm_t)ret;
	else
		return NULL;
}

/* Mark any comm with flag set as state markstate. */
void
vdi_comms_mark_with_flag(vdidev_t dev, int markstate, int flag)
{
	vdi_comm_iter_t listk, *li;
	int currstate;
	comm_t comm;

	assert(markstate == VDI_COMM_STATE_ACTIVE ||
	    markstate == VDI_COMM_STATE_IDLE);

	currstate = markstate == VDI_COMM_STATE_ACTIVE ?
	    VDI_COMM_STATE_IDLE : VDI_COMM_STATE_ACTIVE;
	for (li = uck_hb_bin_iter_init(&listk, dev->comm_hb, currstate,
		 UCK_ITER_FWD);
	     !UCK_ITER_ISDONE(li);) {
		comm = VDI_COMM_ITER(li);

		if (comm->flags & flag)
			li = UCK_ITER_MOVETO(li, markstate);
		else
			li = UCK_ITER_NEXT(li);
	}
}
