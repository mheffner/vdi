/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdismsg.c 4380 2005-08-25 22:40:55Z mheffner $");

/* VDI short message transfer routines */

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "vdipriv.h"
#include "vdicomm.h"
#include "vdilock.h"
#include "vdilog.h"
#include "vdismsgpak.h"
#include "vdicq.h"
#include "vdivbuf.h"
#include "vdifc.h"
#include "vdimem.h"
#include "vdipba.h"
#include "vdichkpt.h"
#include "vdiutil.h"
#include "vdiconsts.h"
#include "vdismsg.h"

struct smsg_selfmsg {
	void		*buf;	/* pointer to buf for recv, vbuf for send. */
	struct vdi_msg_request *mreq;
};

/* Copy an SMSG from mreq into the WR fastwr. */
#define VDI_SMSG_COPY_SENDFAST(fastwr, mreq)			\
do {								\
	struct vdi_smsg_pak_msghdr *msg;			\
								\
	msg = (struct vdi_smsg_pak_msghdr *)			\
	    VDI_SMSG_PAK2FRAME(&(fastwr)->pak)->data;		\
	msg->size = (mreq)->len;				\
	msg->type = VDI_SMSG_MSGTYPE_DATA;			\
	msg->tag = (mreq)->tag;					\
	memcpy(msg->data, (mreq)->buf, (mreq)->len);		\
								\
	(fastwr)->pak.buflen =					\
	    sizeof(struct vdi_smsg_pak_msghdr) + (mreq)->len;	\
} while (0)

static void	vdi_smsg_add_async_recv(vdidev_t dev,
		    struct vdi_msg_request *mreq);


/* XXX: there's gotta be a better way of handling this...this won't
 * work for blocking recvs before a send (but then again, should it?)
 */
static vdi_return_t
vdi_smsg_selfstart(vdidev_t dev, struct vdi_msg_request *mreq)
{
	struct smsg_selfmsg *self;
	uck_linklist_iter_t li;

	if (mreq->status != NULL) {
		mreq->status->comm = dev->me->id;
		mreq->status->tag = mreq->tag;
	}

	UCK_LL_FOREACH_FWD(dev->smsg_self, li) {
		self = (struct smsg_selfmsg *)uck_ll_iter_data(li);

		if (mreq->dir != self->mreq->dir &&
		    (mreq->tag == self->mreq->tag || mreq->tag == VDI_TAG_ANY ||
		    self->mreq->tag == VDI_TAG_ANY)) {
			if (mreq->len != self->mreq->len) {
				VDI_LOG(
				    "Self-to-self matches, but lengths don't (len: %d, self->mreq->len: %d)", mreq->len, self->mreq->len);
			}

			if (mreq->dir == VDI_DIR_SEND) {
				/* do the copy into the recv buffer */
				memcpy(self->buf, mreq->buf,
				    MIN(mreq->len, self->mreq->len));

				if (self->mreq->status != NULL)
					self->mreq->status->len =
					    MIN(mreq->len, self->mreq->len);
				if (mreq->status != NULL)
					mreq->status->len =
					    MIN(mreq->len, self->mreq->len);

				if (self->mreq != NULL)
					self->mreq->complete = 1;
				if (mreq != NULL)
					mreq->complete = 1;

				/* destroy the structure.. */
				free(self);
				uck_ll_remove_iter(dev->smsg_self, li);

				return VDI_RET_OK;
			} else {
				memcpy(mreq->buf, self->buf,
				    MIN(mreq->len, self->mreq->len));

				if (self->mreq->status != NULL)
					self->mreq->status->len =
					    MIN(mreq->len, self->mreq->len);
				if (mreq->status != NULL)
					mreq->status->len =
					    MIN(mreq->len, self->mreq->len);

				if (self->mreq != NULL)
					self->mreq->complete = 1;
				mreq->complete = 1;

				/* sender uses a vbuf */
				vdi_vbuf_release_vbuf(dev, dev->vzones,
				    self->buf);
				free(self);
				uck_ll_remove_iter(dev->smsg_self, li);

				return VDI_RET_OK;
			}
		}
	}

	/* Didn't find a matching post, create one... */
	self = (struct smsg_selfmsg *)malloc(sizeof(struct smsg_selfmsg));
	self->mreq = mreq;

	if (mreq->dir == VDI_DIR_SEND) {
		self->buf = VDI_VBUF_GET_VBUF(dev, dev->vzones, mreq->len,
		    NULL);
		if (self->buf == NULL) {
			free(self);
			return VDI_RET_ERR_ALLOC;
		}

		memcpy(self->buf, mreq->buf, mreq->len);
		if (mreq != NULL)
			mreq->complete = 1;
	} else
		self->buf = mreq->buf;

	uck_ll_add_tail(dev->smsg_self, self);
	return VDI_RET_OK;
}

vdi_return_t
vdi_post_recv(vdidev_t dev, comm_t comm, struct vdi_wr *wr)
{
	VAPI_rr_desc_t rr;
	VAPI_sg_lst_entry_t sglst;
	VAPI_ret_t ret;

	memset(&rr, 0, sizeof(rr));

	rr.id = (VAPI_wr_id_t)(intptr_t)wr;

	if (wr->flags & VDI_WR_FLAGS_RDMA) {
		VDI_LOG("ERROR: Can't post RDMA receives");
		return VDI_RET_ERR_INTERNAL;
	}
	rr.opcode = VAPI_RECEIVE;

	if (wr->flags & VDI_WR_FLAGS_SIGNALED)
		rr.comp_type = VAPI_SIGNALED;
	else
		rr.comp_type = VAPI_UNSIGNALED;

	sglst.addr = (VAPI_virt_addr_t)(intptr_t)wr->pak.buf;
	sglst.len = wr->pak.buflen;
	sglst.lkey = wr->mrhnd.vhnd.lkey;

	rr.sg_lst_p = &sglst;
	rr.sg_lst_len = 1;

	VDI_DEBUG("Posted recv: %#x", rr.id);

	VAPI_RET(VAPI_post_rr(dev->hca.hnd, comm->qp, &rr), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to post receive");
		return VDI_RET_ERR_INTERNAL;
	}

	return VDI_RET_OK;
}

/*
 * vdi_post_send_fast
 *
 * This function uses the predefined send request to send a message
 * with the least amount of overheard. The routine copies only the
 * essential fields required for this particular communication. All
 * transfers are assumed to a short message transferred and are
 * frame packaged as such.
 */
vdi_return_t
vdi_post_send_fast(vdidev_t dev, comm_t comm, struct vdi_wr *wr,
    VAPI_sr_desc_t *sr)
{
	VAPI_ret_t ret;

	vdi_smsg_packet_package(&wr->pak);
	VDI_SMSG_PAK2FRAME(&wr->pak)->credits =
	    VDI_SMSG_FC_GET_CREDITS(wr->pba);
	VDI_SMSG_FC_CLEAR_CREDITS(wr->pba);

	sr->id = (VAPI_wr_id_t)(intptr_t)wr;
	sr->remote_addr = wr->raddr;
	sr->sg_lst_p->addr = (VAPI_virt_addr_t)(intptr_t)wr->pak.buf;
	sr->sg_lst_p->len = vdi_smsg_pak_frame_size(&wr->pak) +
	    VDI_SMSG_PAK_FRAMEHDR_SIZE;

#if 1
	VDI_DEBUG1("Post send (id: %#x), raddr: %p, rkey: %x, len: %d, credits left: %d",
	    sr->id, sr->remote_addr, sr->r_key, sr->sg_lst_p->len, wr->pba->send.credits);
#endif

	/* Increment number of fast posts and signal completion if needed. */
	comm->nfastposts++;
	if (comm->nfastposts > MAX_FASTPOSTS_NOCOMP) {
		comm->nfastposts = 0;
		sr->comp_type = VAPI_SIGNALED;
	}

	do {
		VAPI_RET(VAPI_post_sr(dev->hca.hnd, comm->qp, sr), ret);
		if (ret == VAPI_E2BIG_WR_NUM)
			LOOP_WAIT();
	} while (ret == VAPI_E2BIG_WR_NUM);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to post send");
		sr->comp_type = VAPI_UNSIGNALED;
		return VDI_RET_ERR_INTERNAL;
	}

	sr->comp_type = VAPI_UNSIGNALED;
	return VDI_RET_OK;
}

/*
 * vdi_post_send
 *
 * Handles all other types of applicable posts. This method can
 * handle chained work requests which are posted as a list of
 * send requests. This method can send both generic RDMA read/write's
 * as well as short message posts.
 */
vdi_return_t
vdi_post_send(vdidev_t dev, comm_t comm, struct vdi_wr *wr, u_int32_t numwrs)
{
	VAPI_sr_desc_t sr[numwrs];
	VAPI_sg_lst_entry_t sglst[numwrs];
	VAPI_ret_t ret;
	struct vdi_wr *twr;
	int signaled = FALSE;
	u_int32_t i;

	for (twr = wr, i = 0; twr != NULL; twr = twr->next, i++) {
		if (twr->flags & VDI_WR_FLAGS_SMSG) {
			vdi_smsg_packet_package(&twr->pak);
			if (twr->pba != NULL) {
				VDI_SMSG_PAK2FRAME(&twr->pak)->credits =
				    VDI_SMSG_FC_GET_CREDITS(twr->pba);
				VDI_SMSG_FC_CLEAR_CREDITS(twr->pba);
			}

			/* Calculate correct size */
			twr->pak.buflen = vdi_smsg_pak_frame_size(&twr->pak) +
			    VDI_SMSG_PAK_FRAMEHDR_SIZE;
		}

		sglst[i].addr =
		    (VAPI_virt_addr_t)(intptr_t)twr->pak.buf;
		sglst[i].len = twr->pak.buflen;
		sglst[i].lkey = twr->mrhnd.vhnd.lkey;
		sr[i].sg_lst_p = &sglst[i];
		sr[i].sg_lst_len = 1;

		sr[i].id = (VAPI_wr_id_t)(intptr_t)twr;
		if (twr->flags & VDI_WR_FLAGS_RDMA) {
			/* RDMA read/write */
			if (twr->flags & VDI_WR_FLAGS_SEND)
				sr[i].opcode = VAPI_RDMA_WRITE;
			else if (twr->flags & VDI_WR_FLAGS_FETCHADD)
				sr[i].opcode = VAPI_ATOMIC_FETCH_AND_ADD;
			else
				sr[i].opcode = VAPI_RDMA_READ;
			sr[i].remote_addr = twr->raddr;
			sr[i].r_key = twr->rkey;
		} else
			sr[i].opcode = VAPI_SEND;

		if (twr->flags & VDI_WR_FLAGS_SIGNALED) {
			sr[i].comp_type = VAPI_SIGNALED;
			signaled = TRUE;
		} else
			sr[i].comp_type = VAPI_UNSIGNALED;

		sr[i].fence = (twr->flags & VDI_WR_FLAGS_FENCE) ? TRUE : FALSE;

		if (twr->flags & VDI_WR_FLAGS_FETCHADD)
			sr[i].compare_add = twr->add;

		sr[i].set_se = FALSE;

		if (++comm->nfastposts > MAX_FASTPOSTS_NOCOMP) {
			comm->nfastposts = 0;
			sr[i].comp_type = VAPI_SIGNALED;

			/*
			 * If the poster did not request for this xfer
			 * to be signaled, then there are no
			 * guarantees that the work request will exist
			 * when this actually fires off the CQE
			 * handler. Therefore, reset the ID to NULL to
			 * tell the CQE handling code to NOT
			 * dereference the CQE ID as a work request
			 * instead, to return without doing anything.
			 */
			if ((twr->flags & VDI_WR_FLAGS_SIGNALED) == 0)
				sr[i].id = (VAPI_wr_id_t)(intptr_t)NULL;
		}

		VDI_DEBUG("Posting SR with ID: %#llx (flags: %#x), len: %d to raddr: %p (cr: %d) (p: %d) (add: %d)",
		    sr[i].id, twr->flags, sglst[i].len,
		    (twr->flags & VDI_WR_FLAGS_RDMA) ?
		    (void *)(intptr_t)sr[i].remote_addr : NULL,
		    (twr->pba != NULL) ? twr->pba->send.credits : -1, twr->part,
		    (twr->flags & VDI_WR_FLAGS_FETCHADD) ? sr[i].compare_add :
		    0);
	}

	VAPI_RET(EVAPI_post_sr_list(dev->hca.hnd, comm->qp, numwrs, sr), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to post list of send requests");
		return VDI_RET_ERR_INTERNAL;
	}

	if (signaled)
		comm->nfastposts = 0;

	return VDI_RET_OK;
}

vdi_return_t
vdi_smsg_sync_buffers(vdidev_t dev, comm_t comm)
{

	VDI_DEBUG("Syncing buffers for comm: %d", comm->id);

	if (!VDI_COMM_ISINIT(comm) &&
	    VDI_FAILED(vdi_comm_enable(dev, comm, TRUE)))
		return VDI_RET_ERR_INTERNAL;

	return vdi_pba_sync_buffers(dev, comm);
}

static inline int
vdi_smsg_recvbuf_match(vdidev_t dev __argunused, comm_t comm __argunused,
    struct vdi_smsg_pak_frhdr *fr, void *data)
{

	return (((struct vdi_smsg_pak_msghdr *)fr->data)->tag ==
	    *(tag_t *)data) || *(tag_t *)data == VDI_TAG_ANY;
}

static inline vdi_return_t
vdi_smsg_match_recv_buffer(vdidev_t dev, struct vdi_msg_request *mreq,
    struct vdi_pba_recv_buffer *rbuf, int block)
{
	comm_t comm, comm_tmp;
	vdi_return_t ret;

	comm = NULL;
	if (mreq->commid == VDI_COMM_ANY) {
		vdi_comm_iter_t listk, *li;

		/* Search the comms for the first matching message. */
		while (comm == NULL) {
			VDI_COMM_FOREACH_ACTIVE(dev, li, listk) {
				comm_tmp = VDI_COMM_ITER(li);

				VDI_COMM_SKIPME(dev, comm_tmp);

#ifdef WITH_SMP
				if (VDI_IS_SMP(comm_tmp))
					ret = vdi_smp_probe(dev, comm_tmp,
					    mreq->tag, NULL, FALSE);
				else
#endif
				{
					ret = vdi_pba_find_recv_buffer(dev,
					    comm_tmp, vdi_smsg_recvbuf_match,
					    &mreq->tag, rbuf,
					    &comm_tmp->pba_data, FALSE);
				}
				if (VDI_SUCCESS(ret)) {
					comm = comm_tmp;
					break;
				}
			}
			if (comm == NULL && !block)
				return VDI_RET_ERR_BUSY;

			if (comm == NULL)
				LOOP_WAIT();
		}
	} else {
		comm = VDI_COMM(dev, mreq->commid);
#ifdef WITH_SMP
		if (VDI_IS_SMP(comm))
			ret = vdi_smp_probe(dev, comm, mreq->tag, NULL, block);
		else
#endif
			ret = vdi_pba_find_recv_buffer(dev, comm,
			    vdi_smsg_recvbuf_match, &mreq->tag, rbuf,
			    &comm->pba_data, block);
		if (VDI_FAILED(ret))
			return ret;
	}

	return VDI_RET_OK;
}

/*
 * Non-blocking function to progress short message
 * transfers. Currently, this will just push out any pending
 * async. messages.
 */
vdi_return_t
vdi_smsg_make_progress(vdidev_t dev)
{
	bword_t bit;
	buword_t savebit;
	vdi_return_t ret;

	if (bitmap_get_nset(dev->comm_async_pend, 0) > 0)
		BITMAP_FOREACH_ISSET(dev->comm_async_pend, bit, 0, savebit) {
			ret = vdi_smsg_send_poll(dev, VDI_COMM(dev, bit),
			    FALSE);
			if (ret != VDI_RET_ERR_BUSY)
				return ret;
		}

	return VDI_RET_OK;
}

vdi_return_t
vdi_smsg_send_poll(vdidev_t dev, comm_t comm, int block)
{
	uck_linklist_iter_t li;
	struct vdi_msg_request *reqli;
	struct vdi_pba_region *pba;
	vdi_return_t ret;

	/* Process list of delayed, async. sends. */
	for (li = uck_ll_iter_head(comm->async_sends); li != NULL;) {
		reqli = (struct vdi_msg_request *)uck_ll_iter_data(li);

#ifdef WITH_SMP
		if (VDI_IS_SMP(comm)) {
			/* XXX: blocking? */

			ret = vdi_smp_write(dev, comm, reqli->tag, reqli->buf,
			    reqli->len);
			if (VDI_FAILED(ret))
				return ret;

			li = uck_ll_remove_iter(comm->async_sends, li);
			continue;
		}
#endif

		pba = &comm->pba_data;
		ret = vdi_pba_get_send_wr_fast(dev, comm, pba, block);
		if (VDI_FAILED(ret))
			return ret;
		else {
			/* Got a fastwr so copy into WR and send, then
			 * remove from the async. list.
			 */
			VDI_SMSG_COPY_SENDFAST(&pba->send.fastwr, reqli);
			reqli->complete = 1;

			ret = vdi_post_send_fast(dev, comm, &pba->send.fastwr,
			    &pba->send.sr);
			if (VDI_FAILED(ret))
				return ret;

			li = uck_ll_remove_iter(comm->async_sends, li);
		}
	}

	if (comm->async_sends->len == 0)
		bitmap_clear(dev->comm_async_pend, comm->id, 0);

	return VDI_RET_OK;
}

/*
 * vdi_smsg_recv_poll()
 *
 * Iterate through the list of pending asyncronous receives. Match
 * the receives with the buffers if possible. The current pending
 * receive is specified so that any other request matching it must
 * be received before we exit (ie., set blocking mode for requests
 * that match pendreq).
 */
vdi_return_t
vdi_smsg_recv_poll(vdidev_t dev, struct vdi_msg_request *pendreq)
{
	uck_linklist_iter_t li;
	struct vdi_msg_request *reqli;
	struct vdi_pba_recv_buffer rbuf;
	struct vdi_smsg_pak_msghdr *msg;
	vdi_return_t ret;
	int block, nbusy;

	for (nbusy = 0, li = uck_ll_iter_head(dev->async_recvs); li != NULL;) {
		reqli = (struct vdi_msg_request *)uck_ll_iter_data(li);

		/*
		 * Logic for determining whether to block:
		 *
		 * BLOCK if:
		 *
		 *	1) The current request in the list (reqli)
		 *	matches the pending request (pendreq) and the
		 *	pending request is set as blocking
		 *	(NON-async).
		 *
		 * DO NOT BLOCK if (opposite of above):
		 *
		 *	1) Pending request is NULL.
		 *
		 *	2) Pending request does not match the current
		 *	request.
		 */

		block = pendreq != NULL &&
		    VDI_MSGREQ_MATCH(reqli, pendreq) &&
		    !pendreq->async;

		/*
		 * If the current request is part of a chain of
		 * requests and it isn't the head of the chain, it
		 * means there are previous message requests that
		 * should be received before the current
		 * one. Therefore, skip these requests until the earlier
		 * request has been processed.
		 */
		if (reqli->prev != NULL) {
			li = uck_ll_iter_next(li);
			continue;
		}

		ret = vdi_smsg_match_recv_buffer(dev, reqli, &rbuf, block);
		if (VDI_FAILED(ret) && (block || ret != VDI_RET_ERR_BUSY))
			/* Return only if we failed and we were blocking
			 * or we failed with something other than BUSY.
			 */
			return ret;

		if (ret == VDI_RET_ERR_BUSY) {
			nbusy++;
			li = uck_ll_iter_next(li);
			continue;
		}

#ifdef WITH_SMP
		if (VDI_IS_SMP(rbuf.comm))
			vdi_smp_read(dev, rbuf.comm, reqli->tag, reqli->buf,
			    reqli->len, reqli->status);
		else
#endif
		{
			msg = (struct vdi_smsg_pak_msghdr *)rbuf.fr->data;
			memcpy(reqli->buf, msg->data,
			    MIN(msg->size, reqli->len));

			if (reqli->status != NULL) {
				reqli->status->len =
				    MIN(msg->size, reqli->len);
				reqli->status->tag = msg->tag;
				reqli->status->comm = rbuf.comm->id;
			}
			reqli->complete = 1;

			/* fix chaining */
			if (reqli->next != NULL) {
				reqli->next->prev = NULL;
				reqli->next = NULL;
			}

			vdi_pba_release_recv_buffer(dev, rbuf.comm, &rbuf,
			    &rbuf.comm->pba_data);
		}

		li = uck_ll_remove_iter(dev->async_recvs, li);
	}

	return nbusy > 0 ? VDI_RET_ERR_BUSY : VDI_RET_OK;
}

vdi_return_t
vdi_smsg_probe(vdidev_t dev, struct vdi_msg_request *mreq)
{
	struct vdi_pba_recv_buffer rbuf;
	struct vdi_smsg_pak_msghdr *msg;
	vdi_return_t ret;

	ret = vdi_smsg_match_recv_buffer(dev, mreq, &rbuf, FALSE);
	if (VDI_SUCCESS(ret)) {
		msg = (struct vdi_smsg_pak_msghdr *)rbuf.fr->data;

		mreq->status->len = MIN(msg->size, mreq->len);
		mreq->status->tag = msg->tag;
		mreq->status->comm = rbuf.comm->id;
	}

	return ret;
}

/* Add a message to the asyncronous recvs list. Chain any message
 * requests that much existing requests so that they are received in
 * the correct order.
 *
 * XXX: This can approach O(n^2) if there are alot of unique async
 * recvs stacked back-to-back. Construct a better storage
 * data-structure based on multiple hash-tables to improve ordered
 * message lookup.
 */
static void
vdi_smsg_add_async_recv(vdidev_t dev, struct vdi_msg_request *mreq)
{
	uck_linklist_iter_t li;
	struct vdi_msg_request *reqli;

	for (li = uck_ll_iter_tail(dev->async_recvs); li != NULL;
	     li = uck_ll_iter_prev(li)) {
		reqli = (struct vdi_msg_request *)uck_ll_iter_data(li);

		if (VDI_MSGREQ_MATCH(reqli, mreq)) {
			reqli->next = mreq;
			mreq->prev = reqli;
			break;
		}
	}

	uck_ll_add_tail(dev->async_recvs, mreq);
}

vdi_return_t
vdi_smsg_cancel(vdidev_t dev, struct vdi_msg_request *mreq)
{
	uck_linklist_iter_t li;

	/*
	 * XXX: To find a request we must walk linearly through the
	 * list of pending asynchronous sends and recvs to find the
	 * one that matches our canceled request -- removing if found.
	 */
	if (mreq->commid == dev->me->id) {
		struct smsg_selfmsg *self;

		UCK_LL_FOREACH_FWD(dev->smsg_self, li) {
			self = (struct smsg_selfmsg *)uck_ll_iter_data(li);

			if (self->mreq == mreq) {
				uck_ll_remove_iter(dev->smsg_self, li);
				if (mreq->dir == VDI_DIR_SEND)
					vdi_vbuf_release_vbuf(dev, dev->vzones,
					    self->buf);
				free(self);
				mreq->complete = 1;
				return VDI_RET_OK;
			}
		}
	} else if (mreq->dir == VDI_DIR_SEND) {
		comm_t comm = VDI_COMM(dev, mreq->commid);

		UCK_LL_FOREACH_FWD(comm->async_sends, li)
			if (uck_ll_iter_data(li) == (void *)mreq) {
				uck_ll_remove_iter(comm->async_sends, li);
				if (comm->async_sends->len == 0)
					bitmap_clear(dev->comm_async_pend,
					    comm->id, 0);
				mreq->complete = 1;
				return VDI_RET_OK;
			}
	} else {
		UCK_LL_FOREACH_FWD(dev->async_recvs, li)
			if (uck_ll_iter_data(li) == (void *)mreq) {
				uck_ll_remove_iter(dev->async_recvs, li);
				mreq->complete = 1;

				/* fix chaining */
				if (mreq->next != NULL) {
					mreq->next->prev = NULL;
					mreq->next = NULL;
				}
				return VDI_RET_OK;
			}
	}

	return VDI_RET_ERR_BUSY;
}

vdi_return_t
vdi_smsg_send(vdidev_t dev, struct vdi_msg_request *mreq)
{
	comm_t comm;
	struct vdi_pba_region *pba;
	vdi_return_t ret;

	comm = VDI_COMM(dev, mreq->commid);

	/* Check if we're trying to inflict harm upon ourselves. */
	if (comm == dev->me)
		return vdi_smsg_selfstart(dev, mreq);

	if (VDI_COMM_ISINIT(comm) && comm->async_sends->len > 0) {
		ret = vdi_smsg_send_poll(dev, comm, !mreq->async);
		if (ret == VDI_RET_ERR_BUSY && mreq->async) {
			uck_ll_add_tail(comm->async_sends, mreq);
			bitmap_set(dev->comm_async_pend, comm->id, 0);
			return VDI_RET_ERR_BUSY;
		} else if (VDI_FAILED(ret))
			return ret;
	}

#ifdef WITH_SMP
	if (VDI_IS_SMP(comm))
		/* XXX: blocking? */
		return vdi_smp_write(dev, comm, mreq->tag, mreq->buf,
		    mreq->len);
#endif

	pba = &comm->pba_data;
	/* reserve a send buffer */
	ret = vdi_pba_get_send_wr_fast(dev, comm, pba, !mreq->async);
	if (ret == VDI_RET_ERR_BUSY && mreq->async) {
		uck_ll_add_tail(comm->async_sends, mreq);
		bitmap_set(dev->comm_async_pend, comm->id, 0);
		return VDI_RET_ERR_BUSY;
	} else if (VDI_FAILED(ret))
		return ret;

	VDI_SMSG_COPY_SENDFAST(&pba->send.fastwr, mreq);

	mreq->complete = 1;

	return vdi_post_send_fast(dev, comm, &pba->send.fastwr, &pba->send.sr);
}

vdi_return_t
vdi_smsg_recv(vdidev_t dev, struct vdi_msg_request *mreq)
{
	struct vdi_pba_recv_buffer rbuf;
	struct vdi_smsg_pak_msghdr *msg;
	vdi_return_t ret;

	/* Is this to ourselves? */
	if (mreq->commid == dev->me->id)
		return vdi_smsg_selfstart(dev, mreq);

	if (dev->async_recvs->len > 0) {
		ret = vdi_smsg_recv_poll(dev, mreq);
		if (ret == VDI_RET_ERR_BUSY && mreq->async) {
			vdi_smsg_add_async_recv(dev, mreq);
			return VDI_RET_ERR_BUSY;
		} else if (VDI_FAILED(ret) && ret != VDI_RET_ERR_BUSY)
			return ret;
	}

	ret = vdi_smsg_match_recv_buffer(dev, mreq, &rbuf, !mreq->async);
	if (ret == VDI_RET_ERR_BUSY && mreq->async) {
		vdi_smsg_add_async_recv(dev, mreq);
		return VDI_RET_ERR_BUSY;
	} else if (VDI_FAILED(ret))
		return ret;

#ifdef WITH_SMP
	if (VDI_IS_SMP(rbuf.comm))
		ret = vdi_smp_read(dev, rbuf.comm, mreq->tag, mreq->buf,
		    mreq->len, mreq->status);
	else
#endif
	{
		msg = (struct vdi_smsg_pak_msghdr *)rbuf.fr->data;
		memcpy(mreq->buf, msg->data, MIN(msg->size, mreq->len));

		if (mreq->status != NULL) {
			mreq->status->len = MIN(msg->size, mreq->len);
			mreq->status->tag = msg->tag;
			mreq->status->comm = rbuf.comm->id;
		}
		mreq->complete = 1;

		ret = vdi_pba_release_recv_buffer(dev, rbuf.comm, &rbuf,
		    &rbuf.comm->pba_data);
	}

	return ret;
}
