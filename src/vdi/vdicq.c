/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdicq.c 4429 2005-09-12 22:01:53Z mheffner $");

#include "vdipriv.h"
#include "vdicomm.h"
#include "vdilock.h"
#include "vdilog.h"
#include "vdismsgpak.h"
#include "vdismsg.h"
#include "vdimpmsg.h"
#include "vdipba.h"
#include "vdichkpt.h"
#include "vdicq.h"

static vdi_return_t
vdi_handle_cqe(vdidev_t dev, VAPI_wc_desc_t *cqe)
{
	struct vdi_wr *wr;
	vdi_return_t ret;
#if 0
	VAPI_qp_attr_t qp_attr;
	VAPI_qp_attr_mask_t qp_attr_mask;
	VAPI_qp_init_attr_t qp_init_attr;
#endif

	VDI_DEBUG("Received CQE, opcode: %d, wr: %p, imm_valid: %d, imm: %#x",
	    cqe->opcode, (void *)(intptr_t)cqe->id, cqe->imm_data_valid,
	    cqe->imm_data);

	wr = (struct vdi_wr *)(intptr_t)cqe->id;

	if (cqe->status != VAPI_SUCCESS) {
		VDI_LOG("CQE (id: %p) failed with status: %d (%s)",
		    cqe->id, cqe->status, VAPI_wc_status_sym(cqe->status));

#if 0
		VDI_LOG("Querying QP state...");

		if (VAPI_query_qp(dev->hca.hnd, wr->comm->qp, &qp_attr,
			&qp_attr_mask, &qp_init_attr) != VAPI_OK) {
			VDI_LOG("failed to query QP");
		} else {
			VDI_LOG("\tqp_state: %d\n"
			    "\tsq_draining: %d\n"
			    "\tmin_rnr_timer: %d\n"
			    "\ttimeout: %d\n"
			    "\tretry_count: %d\n"
			    "\trnr_retry: %d\n"
			    "\tous_dst_rd_atom: %d\n",
			    qp_attr.qp_state, qp_attr.sq_draining,
			    qp_attr.min_rnr_timer, qp_attr.timeout,
			    qp_attr.retry_count, qp_attr.rnr_retry,
			    qp_attr.ous_dst_rd_atom);
		}
#endif
		return VDI_RET_ERR_INTERNAL;
	}

	if (wr == NULL)
		return VDI_RET_OK;

	VDI_DEBUG("Got CQE with wr->flags: %#x, wr: %p", wr->flags, wr);

	if (wr->flags & VDI_WR_FLAGS_MPMSG) {
		/* multipart messages do not have frame/message headers */
		if (VDI_FAILED(vdi_mpmsg_handle_cqe(dev, wr)))
			return VDI_RET_ERR_INTERNAL;
		wr->release(dev, wr);
	} else if (wr->flags & VDI_WR_FLAGS_SEND) {
		/* send request...just deallocate wr? */
		if (!(wr->flags & VDI_WR_FLAGS_PERSIST))
			wr->release(dev, wr);
	} else {
		/* handle receive */
		struct vdi_smsg_pak_msghdr *msg;

		msg = VDI_SMSG_PAK2MSG(&wr->pak);
		switch (msg->type) {
		case VDI_SMSG_MSGTYPE_INIT:
			/* Initilization packet. */

			/* must lock the comm mutex */
			MUTEX_LOCK(wr->comm->mut);

			/*
			 * Build sender side buffers from the buffers received
			 * in the initialization packet.
			 */
			ret = vdi_pba_build_send_buffers(dev, wr->comm, msg);
			if (VDI_FAILED(ret)) {
				VDI_LOG("Failed to build send buffers");
				MUTEX_UNLOCK(wr->comm->mut);
				return ret;
			}

			/*
			 * If the receiver buffer has not been initialized,
			 * do that now as well.
			 */
			if (!(wr->comm->flags & VDI_COMM_FLAG_RECV_INIT)) {
				ret = vdi_pba_init_recv_buffers(dev, wr->comm);
				if (VDI_FAILED(ret)) {
					VDI_LOG("Failed to build recv bufs");
					MUTEX_UNLOCK(wr->comm->mut);
					return ret;
				}
			}

			/* broadcast to possible blocked thread */
			COND_BROADCAST(wr->comm->cond);
			MUTEX_UNLOCK(wr->comm->mut);

			/* release */
			if (wr->release != NULL)
				wr->release(dev, wr);

			return VDI_RET_OK;
		default:
			VDI_LOG("Invalid received packet");
			return VDI_RET_ERR_INTERNAL;
		}

	}
	return VDI_RET_OK;
}

/*
 * Must be called with dev->poll_mut locked!
 */
vdi_return_t
vdi_poll_cq(vdidev_t dev)
{
	VAPI_wc_desc_t cqe;
	VAPI_ret_t ret;

	assert(pthread_mutex_trylock(&dev->poll_mut) != 0);

	do {
		VAPI_RET(VAPI_poll_cq(dev->hca.hnd, dev->cq, &cqe), ret);
		if (ret != VAPI_OK)
			break;

		if (VDI_FAILED(vdi_handle_cqe(dev, &cqe)))
			return VDI_RET_ERR_INTERNAL;
	} while (ret == VAPI_OK);

	if (ret != VAPI_EAGAIN && ret != VAPI_CQ_EMPTY) {
		VDI_VAPI_LOG(ret, "Can't poll for completion");
		return VDI_RET_ERR_INTERNAL;
	}

	dev->cqe_avail = 0;

	return VDI_RET_OK;
}

vdi_return_t
vdi_poll_cq_block(vdidev_t dev)
{
	VAPI_wc_desc_t cqe;
	VAPI_ret_t ret;
	EVAPI_compl_handler_hndl_t hnd;

	VAPI_RET(EVAPI_set_comp_eventh(dev->hca.hnd, dev->cq,
	    EVAPI_POLL_CQ_UNBLOCK_HANDLER, NULL, &hnd), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to set completion handler");
		return VDI_RET_ERR_INTERNAL;
	}

	VAPI_RET(EVAPI_poll_cq_block(dev->hca.hnd, dev->cq, 0, &cqe), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Blocking CQ poll failed");
		/* XXX: retry? */
		return VDI_RET_ERR_INTERNAL;
	}

	VAPI_RET(EVAPI_clear_comp_eventh(dev->hca.hnd, hnd), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to unset completion handler");
		return VDI_RET_ERR_INTERNAL;
	}

	return vdi_handle_cqe(dev, &cqe);
}

void
vdi_clear_cq(vdidev_t dev)
{
	VAPI_ret_t ret;
	VAPI_wc_desc_t cqe;

	do {
		VAPI_RET(VAPI_poll_cq(dev->hca.hnd, dev->cq, &cqe), ret);
	} while (ret == VAPI_OK);
}

static void
vdi_cq_callback(VAPI_hca_hndl_t hca __argunused, VAPI_cq_hndl_t cq __argunused,
    void *data)
{
	vdidev_t dev;
	VAPI_ret_t ret;
	int setcb = 1;

	dev = (vdidev_t)data;
	MUTEX_LOCK_RET(dev->poll_mut, );

	dev->cqe_avail = 1;

	if (dev->flags & VDI_DEV_FLAG_FROZEN)
		setcb = 0;

	if (!(dev->flags & VDI_DEV_FLAG_MPCUTTHRU) &&
	    pthread_cond_signal(&dev->poll_cond) != 0) {
		VDI_LOG("Failed to signal cond var");
		MUTEX_UNLOCK_RET(dev->poll_mut, );
		return;
	}

	MUTEX_UNLOCK_RET(dev->poll_mut, );

	if (setcb) {
		VAPI_RET(VAPI_req_comp_notif(dev->hca.hnd, dev->cq,
		    VAPI_NEXT_COMP), ret);
		if (VDI_VAPI_FAILED(ret)) {
			VDI_VAPI_LOG(ret, "Failed to request notification");
			return;
		}
	}
}

void
vdi_cq_set_callback(vdidev_t dev)
{
	VAPI_ret_t ret;

	VAPI_RET(EVAPI_set_comp_eventh(dev->hca.hnd, dev->cq, vdi_cq_callback,
	    dev, &dev->comphnd), ret);
	if (VDI_VAPI_FAILED(ret) && ret != VAPI_EBUSY) {
		VDI_VAPI_LOG(ret, "Failed to set completion handler");
		return;
	}

	VAPI_RET(VAPI_req_comp_notif(dev->hca.hnd, dev->cq, VAPI_NEXT_COMP),
	    ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to request notification");
		return;
	}
}
