/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdimpmsg.c 4428 2005-09-12 21:15:51Z mheffner $");

#include <sched.h>

#ifdef WITH_CHKPT
#include <time.h>
#endif

#include "vdipriv.h"
#include "vdicomm.h"
#include "vdilock.h"
#include "vdilog.h"
#include "vdismsgpak.h"
#include "vdismsg.h"
#include "vdimem.h"
#include "vdivbuf.h"
#include "vdicq.h"
#include "vdipba.h"
#include "vdiutil.h"
#include "vdichkpt.h"
#ifdef WITH_SMP
#include "vdismp.h"
#endif
#include "vdiconsts.h"
#include "vdimpmsg.h"

#include "bitmap.h"
#include "hash_table.h"

#ifdef WITH_CHKPT
extern long _dv_restore_count;
#endif

static struct vdi_wr	g_postwr, g_finwr;

#define VDI_MPMSG_MAKEHASH(h, a, b, c)				\
do {								\
	h[0] = a;						\
	h[1] = b;						\
	h[2] = c;						\
} while(0)

#define VDI_MPMSG_CHECK_FROZEN()				\
do {								\
	if (dev->flags & VDI_DEV_FLAG_FROZEN) {			\
		dev->flags |= VDI_DEV_FLAG_THRSTOPPED;		\
		COND_SIGNAL(dev->poll_cond);			\
		while (dev->flags & VDI_DEV_FLAG_FROZEN)	\
			COND_WAIT(dev->poll_cond, dev->poll_mut); \
		dev->flags &= ~VDI_DEV_FLAG_THRSTOPPED;		\
	}							\
} while (0)

#define VDI_MPMSG_MARK_FLAG(mpmsg, flag)			\
do {								\
	MUTEX_LOCK((mpmsg)->mut);				\
								\
	(mpmsg)->flags |= (flag);				\
								\
	COND_SIGNAL((mpmsg)->cond);				\
	MUTEX_UNLOCK((mpmsg)->mut);				\
} while (0)


/*
 * Prototypes
 */
static vdi_return_t vdi_mpmsg_start(vdidev_t dev, struct vdi_msg_request *mreq);
static vdi_return_t vdi_mpmsg_finhdr_addpart(vdidev_t dev, comm_t comm,
    struct vdi_mpmsg *mpmsg, struct vdi_wr **fin, int part);
static vdi_return_t vdi_mpmsg_posthdr_addpart(vdidev_t dev, comm_t comm,
    struct vdi_mpmsg *mpmsg, struct vdi_wr **post, int part);

static vdi_return_t vdi_mpmsg_handle_mpmsg_posthdr(vdidev_t dev, comm_t comm,
    struct vdi_mpmsg *mpmsg, struct vdi_smsg_pak_msghdr *msg);
static vdi_return_t vdi_mpmsg_handle_mpmsg_finhdr(vdidev_t dev, comm_t comm,
    struct vdi_mpmsg *mpmsg, struct vdi_smsg_pak_msghdr *msg);
static void vdi_mpmsg_deallocate(vdidev_t dev, struct vdi_mpmsg *mpmsg);
static inline vdi_return_t vdi_mpmsg_assoc_packets(vdidev_t dev, comm_t comm);
static inline vdi_return_t vdi_mpmsg_assoc_mpmsg(vdidev_t dev, comm_t comm,
    struct vdi_smsg_pak_msghdr *msg);

static inline vdi_return_t vdi_mpmsg_xfer_block(vdidev_t dev,
    struct vdi_mpmsg *mpmsg);

static inline vdi_return_t vdi_mpmsg_poll_xfer(vdidev_t dev,
    struct vdi_mpmsg *mpmsg, int loop_count);
static vdi_return_t vdi_mpmsg_pollrecv(vdidev_t dev, comm_t comm);


static inline int
vdi_mpmsg_cmprbuf_any(vdidev_t dev, comm_t comm, struct vdi_smsg_pak_frhdr *fr,
    void *data)
{
	struct vdi_mpmsg **mpmsg_p = (struct vdi_mpmsg **)data;
	struct vdi_smsg_pak_msghdr *msg;
	int32_t seqno, dir;
	int32_t hash[3];

	msg = (struct vdi_smsg_pak_msghdr *)fr->data;

	if (msg->type == VDI_SMSG_MSGTYPE_MPMSGPOST ||
	    msg->type == VDI_SMSG_MSGTYPE_MPMSGFIN) {
		seqno = VDI_MPMSG_CTLMSG_FIELD(msg, seqno);
		dir = VDI_MPMSG_CTLMSG_FIELD(msg, dir);

		VDI_MPMSG_MAKEHASH(hash, comm->id, seqno, dir);
		uck_htbl_find(dev->mpht, hash, sizeof(hash), (void **)mpmsg_p);

		return 1;
	} else
		return 0;
}

vdi_return_t
vdi_mpmsg_mark_canceled(struct vdi_mpmsg *mpmsg)
{

	VDI_MPMSG_MARK_FLAG(mpmsg, VDI_MPMSG_FLAG_CANCELED);
	return VDI_RET_OK;
}

static vdi_return_t
vdi_mpmsg_mark_failed(struct vdi_mpmsg *mpmsg)
{

	VDI_MPMSG_MARK_FLAG(mpmsg, VDI_MPMSG_FLAG_ERROR);
	return VDI_RET_OK;
}

vdi_return_t
vdi_mpmsg_mark_complete(vdidev_t dev, struct vdi_mpmsg *mpmsg)
{

	VDI_MPMSG_MARK_FLAG(mpmsg, VDI_MPMSG_FLAG_COMPLETE);

	/*
	 * Technically there is a race condition here where the
	 * polling thread can actually remove the "dead" entry before
	 * we get to increasing the dead count and signaling the
	 * polling thread. However, if we allow the count to go
	 * negative, then if the polling thread gets here first it'll
	 * go negative and our increment will simply bring it back to
	 * zero. The polling thread will only activate if it is
	 * greater than zero.
	 *
	 * We can't look poll_mut while holding the MPMSG mutex
	 * though, because that would create a deadlock condition.
	 */
	MUTEX_LOCK(dev->poll_mut);

	dev->mp_numdead++;

	/* need to wake thread if asleep */
	COND_SIGNAL(dev->poll_cond);

	MUTEX_UNLOCK(dev->poll_mut);

	return VDI_RET_OK;
}

static vdi_return_t
vdi_mpmsg_mark_done(struct vdi_mpmsg *mpmsg)
{

	VDI_MPMSG_MARK_FLAG(mpmsg, VDI_MPMSG_FLAG_DONE);
	return VDI_RET_OK;
}

/*
 * Returns:	VDI_RET_OK if successfully handled inline
 *		VDI_RET_ERR_BUSY if copied to non-associated list correctly
 */
static vdi_return_t
vdi_mpmsg_handle_noassoc_pak(vdidev_t dev, comm_t comm,
    struct vdi_smsg_pak_frhdr *fr)
{
	void *buf;
	vdi_return_t ret;

	MUTEX_LOCK(comm->mut);
	/*
	 * If there are no non-associated packets waiting on this
	 * comm, then attempt to match this non-associated packet
	 * without doing a copy into the non-associated list. If it
	 * fails to find a matching MPMSG, then just put it into the
	 * non-associated list and handle it later.
	 */
	if (comm->pak_noassoc->len == 0) {
		/* try to match inline */

		ret = vdi_mpmsg_assoc_mpmsg(dev, comm,
		    (struct vdi_smsg_pak_msghdr *)fr->data);
		if (VDI_SUCCESS(ret)) {
			MUTEX_UNLOCK(comm->mut);
			VDI_DEBUG1("Matched incoming packet with zero-copy");
			return VDI_RET_OK;
		}
	}
	MUTEX_UNLOCK(comm->mut);

	buf = VDI_VBUF_GET_VBUF(dev, dev->vzones,
	    sizeof(struct vdi_smsg_pak_frhdr) + fr->size, NULL);
	if (buf == NULL) {
		VDI_LOG("Could not retrieve buffer");
		return VDI_RET_ERR_ALLOC;
	}

	memcpy(buf, fr, sizeof(struct vdi_smsg_pak_frhdr) + fr->size);

	MUTEX_LOCK(comm->mut);
	if (uck_ll_add_tail(comm->pak_noassoc, buf) == NULL) {
		VDI_LOG("Failed to add packet to pak_noassoc list");
		MUTEX_UNLOCK(comm->mut);
		return VDI_RET_ERR_INTERNAL;
	}

	VDI_DEBUG("Retrieved non associated packet at %p (size: %d)",
	    fr, fr->size);

	COND_SIGNAL(comm->cond);
	MUTEX_UNLOCK(comm->mut);

	/* this differentiates between an inline match and the operation
	 * of simply adding onto the list
	 */
	return VDI_RET_ERR_BUSY;
}

/* must have comm->mut locked! */
static vdi_return_t
vdi_mpmsg_match_noassoc(vdidev_t dev, comm_t comm, tag_t tag,
    vdi_status_t *status)
{
	uck_linklist_iter_t li;
	struct vdi_smsg_pak_frhdr *fr;
	struct vdi_smsg_pak_msghdr *msg;

	assert(pthread_mutex_trylock(&comm->mut) != 0);

	UCK_LL_FOREACH_FWD(comm->pak_noassoc, li) {
		fr = (struct vdi_smsg_pak_frhdr *)uck_ll_iter_data(li);
		msg = (struct vdi_smsg_pak_msghdr *)fr->data;
		if (tag == VDI_TAG_ANY || tag == msg->tag) {
			status->tag = msg->tag;
			status->comm = comm->id;
			status->len = VDI_MPMSG_CTLMSG_FIELD(msg, len);
			return VDI_RET_OK;
		}
	}

	return VDI_RET_ERR_BUSY;
}

static void
vdi_release_mpmsgwr(vdidev_t dev, struct vdi_wr *wr)
{

	if (VDI_FAILED(vdi_vbuf_release_vbuf(dev, dev->vzones, wr)))
		VDI_LOG("failed to release WR");
}

static struct vdi_wr *
vdi_mpmsg_getwr(vdidev_t dev, comm_t comm, struct vdi_mpmsg *mpmsg)
{
	struct vdi_wr *wr;

	wr = (struct vdi_wr *)VDI_VBUF_GET_VBUF(dev, dev->vzones,
	    sizeof(struct vdi_wr), NULL);
	if (wr == NULL)
		return NULL;

	wr->comm = comm;
	wr->flags = (VDI_WR_FLAGS_RDMA | VDI_WR_FLAGS_SIGNALED |
	    VDI_WR_FLAGS_MPMSG);
	wr->mpmsg = mpmsg;
	wr->release = vdi_release_mpmsgwr;
	wr->pba = NULL;
	wr->next = NULL;
	wr->part = -1;
	return wr;
}

vdi_return_t
vdi_mpmsg_handle_cqe(vdidev_t dev, struct vdi_wr *wr)
{
	vdi_dereg_mem(dev, &wr->mrhnd);

	MUTEX_LOCK(wr->mpmsg->mut);
	wr->mpmsg->cparts++;

	wr->mpmsg->avail++;

	/* Update RDMA read FC credits. */
	if (wr->mpmsg->mreq->dir == VDI_DIR_RECV)
		wr->mpmsg->comm->rdmafc++;

	/* check if done */
	if (wr->mpmsg->cparts == VDI_MPMSG_PARTS(wr->mpmsg)) {
		MUTEX_UNLOCK(wr->mpmsg->mut);
		vdi_mpmsg_mark_done(wr->mpmsg);
	} else
		MUTEX_UNLOCK(wr->mpmsg->mut);

	/* decrease number of pending CQE's */
	dev->npend_cqes--;

	VDI_DEBUG("MPMSG #%d: CQE for part: %d (cparts: %d)",
	    wr->mpmsg->seqno, wr->part, wr->mpmsg->cparts);

	return VDI_RET_OK;
}

/* XXX: does this need a return value? */
static vdi_return_t
vdi_mpmsg_handle_mpmsg_posthdr(vdidev_t dev, comm_t comm,
    struct vdi_mpmsg *mpmsg, struct vdi_smsg_pak_msghdr *msg)
{
	struct vdi_smsg_pak_mpmsg_posthdr *mphdr;
	int i, part;

	mphdr = (struct vdi_smsg_pak_mpmsg_posthdr *)msg->data;

#ifdef WITH_CHKPT
#if 0
	if (mphdr->epoch != _dv_restore_count) {
		/* discard */
		VDI_DEBUG("Discarding old epoch");
		return VDI_RET_OK;
	}
#endif
#endif

	for (i = 0; i < mphdr->pparts; i++) {
		part = mphdr->parts[i].part;

		VDI_DEBUG1("MPMSG #%d: received post for part: %d (rkey: %#llx, addr: %p)",
		    mpmsg->seqno, part, mphdr->parts[i].rkey,
		    mphdr->parts[i].addr);

#ifdef DEBUG
		if (part >= VDI_MPMSG_PARTS(mpmsg)) {
			VDI_LOG("ERRRO: post for part %d is too high (%d)",
			    part, VDI_MPMSG_PARTS(mpmsg));
			exit(1);
		}
#endif

		bitmap_set(mpmsg->bmap, part, VDI_MPMSG_BMAP_RPOST);

		/*
		 * If the receiver has already posted this segment
		 * locally, then the sender/receiver coordination
		 * protocol specifies that the receiver can not
		 * actually make the transfer. Therefore, the FIN bit
		 * might as well be set because the receiver in theory
		 * is done with this segment.
		 */
		if (bitmap_isset(mpmsg->bmap, part, VDI_MPMSG_BMAP_LPOST) &&
		    mpmsg->mreq->dir == VDI_DIR_RECV)
			bitmap_set(mpmsg->bmap, part, VDI_MPMSG_BMAP_FIN);

		mpmsg->rparts[part].rkey = mphdr->parts[i].rkey;
		mpmsg->rparts[part].addr = mphdr->parts[i].addr;
	}
	return VDI_RET_OK;
}

static vdi_return_t
vdi_mpmsg_handle_mpmsg_finhdr(vdidev_t dev, comm_t comm,
    struct vdi_mpmsg *mpmsg, struct vdi_smsg_pak_msghdr *msg)
{
	struct vdi_smsg_pak_mpmsg_finhdr *mphdr;
	vdi_return_t ret;
	int i;

	mphdr = (struct vdi_smsg_pak_mpmsg_finhdr *)msg->data;

	MUTEX_LOCK(mpmsg->mut);
	mpmsg->cparts += mphdr->cparts;

	mpmsg->avail += mphdr->cparts;

	for (i = 0; i < mphdr->cparts; i++) {
		VDI_DEBUG("MPMSG #%d: received FIN pak for part: %d",
		    mpmsg->seqno, mphdr->parts[i]);

#ifdef DEBUG
		if (mphdr->parts[i] >= VDI_MPMSG_PARTS(mpmsg)) {
			VDI_LOG("ERROR: fin for part: %d is too high (%d)",
			    mphdr->parts[i], VDI_MPMSG_PARTS(mpmsg));
			exit(1);
		}
#endif

		bitmap_set(mpmsg->bmap, mphdr->parts[i], VDI_MPMSG_BMAP_FIN);
		if (bitmap_isset(mpmsg->bmap, mphdr->parts[i],
			VDI_MPMSG_BMAP_LPOST)) {
			/* deregister local memory */
			ret = vdi_dereg_mem(dev,
			    &mpmsg->lparts[mphdr->parts[i]].mrhnd);
			if (VDI_FAILED(ret)) {
				VDI_LOG("Can't deregister memory");
				MUTEX_UNLOCK(mpmsg->mut);
				return ret;
			}
		}
	}

	if (mpmsg->cparts == VDI_MPMSG_PARTS(mpmsg)) {
		MUTEX_UNLOCK(mpmsg->mut);
		vdi_mpmsg_mark_done(mpmsg);
	} else
		MUTEX_UNLOCK(mpmsg->mut);

	return VDI_RET_OK;
}

vdi_return_t
vdi_mpmsg_sendrecv(vdidev_t dev, struct vdi_msg_request *mreq)
{
	vdi_return_t ret;

	/* Start transfer. */
	ret = vdi_mpmsg_start(dev, mreq);
	if (VDI_FAILED(ret))
		return ret;

	/*
	 * If this is a blocking request, then wait until message finishes.
	 */
	return mreq->async ? VDI_RET_OK :
	    vdi_mpmsg_wait(dev, (struct vdi_mpmsg *)mreq->hnd);
}

vdi_return_t
vdi_mpmsg_wait(vdidev_t dev, struct vdi_mpmsg *mpmsg)
{
	int ret;
#if defined(WITH_CHKPT) && !defined(__APPLE__)
	struct timespec ts;
	int errnum;
#endif

	MUTEX_LOCK(mpmsg->mut);

	while (!VDI_MPMSG_ISDONE(mpmsg)) {
#if defined(WITH_CHKPT) && !defined(__APPLE__)
		clock_gettime(CLOCK_REALTIME, &ts);
		ts.tv_sec += 2;
		if ((errnum = pthread_cond_timedwait(&mpmsg->cond, &mpmsg->mut,
			 &ts)) != 0) {
			if (errnum != ETIMEDOUT) {
				VDI_LOG("Condition wait failed");
				return VDI_RET_ERR_INTERNAL;
			} else {
				MUTEX_UNLOCK(mpmsg->mut);
				DV_UNLOCK();
				DV_LOCK();
				MUTEX_LOCK(mpmsg->mut);
			}
		}
#else
		COND_WAIT(mpmsg->cond, mpmsg->mut);
#endif
	}

	mpmsg->mreq->flags |= VDI_MSGREQ_FLAG_NOCOMP;
	ret = mpmsg->flags & VDI_MPMSG_FLAG_ERROR;

	if (mpmsg->flags & VDI_MPMSG_FLAG_CUTTHRU) {
		MUTEX_UNLOCK(mpmsg->mut);
		vdi_mpmsg_deallocate(dev, mpmsg);
	} else {
		MUTEX_UNLOCK(mpmsg->mut);

		/* Mark as complete */
		vdi_mpmsg_mark_complete(dev, mpmsg);
	}

	return ret ? VDI_RET_ERR_INTERNAL : VDI_RET_OK;
}

vdi_return_t
vdi_mpmsg_poll(vdidev_t dev, struct vdi_mpmsg *mpmsg)
{
	int ret;

	MUTEX_TRYLOCK(mpmsg->mut);
	ret = VDI_MPMSG_ISDONE(mpmsg);
	if (ret)
		mpmsg->mreq->flags |= VDI_MSGREQ_FLAG_NOCOMP;
	MUTEX_UNLOCK(mpmsg->mut);

	if (ret) {
		vdi_mpmsg_mark_complete(dev, mpmsg);
		return VDI_RET_DONE;
	} else
		return VDI_RET_ERR_BUSY;
}

vdi_return_t
vdi_mpmsg_probe(vdidev_t dev, struct vdi_msg_request *mreq)
{
	comm_t comm;
	vdi_return_t ret;
	vdi_comm_iter_t listk, *li;

	ret = VDI_RET_ERR_BUSY;

	if (mreq->commid != VDI_COMM_ANY) {
		comm = VDI_COMM(dev, mreq->commid);

		/* XXX: race! */
#ifdef WITH_SMP
		if (VDI_IS_SMP(comm))
			return vdi_smp_probe(dev, comm, mreq->tag,
			    mreq->status, block);
		else
#endif
		{
			ret = vdi_mpmsg_pollrecv(dev, comm);
			if (VDI_FAILED(ret) && ret != VDI_RET_ERR_BUSY)
				return ret;
		}

		MUTEX_LOCK(comm->mut);
		ret = vdi_mpmsg_match_noassoc(dev, comm, mreq->tag,
		    mreq->status);
		MUTEX_UNLOCK(comm->mut);
	} else {
		/* for every comm, and every non-associated packet... */
		VDI_COMM_FOREACH_ACTIVE(dev, li, listk) {
			comm = VDI_COMM_ITER(li);

			VDI_COMM_SKIPME(dev, comm);

#ifdef WITH_SMP
			if (VDI_IS_SMP(comm)) {
				ret = vdi_smp_probe(dev, comm, mreq->tag,
				    mreq->status, FALSE);
				if (VDI_FAILED(ret) &&
				    ret != VDI_RET_ERR_BUSY)
					return ret;
			} else
#endif
			{
				/* XXX: race! */
				ret = vdi_mpmsg_pollrecv(dev, comm);
				if (VDI_FAILED(ret) && ret != VDI_RET_ERR_BUSY)
					return ret;

				MUTEX_LOCK(comm->mut);
				ret = vdi_mpmsg_match_noassoc(dev, comm,
				    mreq->tag, mreq->status);
				MUTEX_UNLOCK(comm->mut);

				if (VDI_SUCCESS(ret))
					return ret;
			}
		}
	}

	return VDI_SUCCESS(ret) ? VDI_RET_OK : VDI_RET_ERR_BUSY;
}

static vdi_return_t
vdi_mpmsg_selfstart(vdidev_t dev, struct vdi_mpmsg *mpmsg)
{
	uck_linklist_iter_t li;
	struct vdi_mpmsg *self;

	/* Search for matching request. */
	UCK_LL_FOREACH_FWD(dev->mpmsg_self, li) {
		self = (struct vdi_mpmsg *)uck_ll_iter_data(li);

		if (self->mreq->dir != mpmsg->mreq->dir &&
		    self->tag == mpmsg->tag) {
			if (mpmsg->mreq->dir == VDI_DIR_SEND)
				memcpy(self->mreq->buf, mpmsg->mreq->buf,
				    self->mreq->len);
			else
				memcpy(mpmsg->mreq->buf, self->mreq->buf,
				    mpmsg->mreq->len);

			/* mark both as done */
			MUTEX_LOCK(mpmsg->mut);
			mpmsg->cparts = VDI_MPMSG_PARTS(mpmsg);
			MUTEX_UNLOCK(mpmsg->mut);

			MUTEX_LOCK(self->mut);
			self->cparts = VDI_MPMSG_PARTS(self);
			MUTEX_UNLOCK(self->mut);

			vdi_mpmsg_mark_done(mpmsg);
			vdi_mpmsg_mark_done(self);

			/* update status */
			if (mpmsg->mreq->status != NULL) {
				mpmsg->mreq->status->tag = self->tag;
				mpmsg->mreq->status->comm = self->comm->id;
				mpmsg->mreq->status->len = self->mreq->len;
			}

			if (self->mreq->status != NULL) {
				self->mreq->status->tag = mpmsg->tag;
				self->mreq->status->comm = mpmsg->comm->id;
				self->mreq->status->len = mpmsg->mreq->len;
			}

			/* remove from list */
			uck_ll_remove_iter(dev->mpmsg_self, li);

			/* add both to the done list */
			MUTEX_LOCK(dev->poll_mut);

			uck_ll_add_tail(dev->mp_done, self);
			uck_ll_add_tail(dev->mp_done, mpmsg);

			COND_BROADCAST(dev->poll_cond);

			MUTEX_UNLOCK(dev->poll_mut);

			return VDI_RET_OK;
		}
	}

	/* Else, create one.. */
	return (uck_ll_add_tail(dev->mpmsg_self, mpmsg) == NULL) ?
	    VDI_RET_ERR_ALLOC : VDI_RET_OK;
}


/*
 * Start a multipart message transfer. This function should merely
 * create the multipart message transfer and return. It will not poll
 * for completion of any part of the transfer, and therefore should
 * not block. Polling should be done by an outside polling thread.
 *
 */
static vdi_return_t
vdi_mpmsg_start(vdidev_t dev, struct vdi_msg_request *mreq)
{
	comm_t comm;
	struct vdi_mpmsg *mpmsg;
	vdi_return_t ret;

	mreq->hnd = NULL;
	comm = NULL;
	if (mreq->commid != VDI_COMM_ANY) {
		comm = VDI_COMM(dev, mreq->commid);

		/* Initialize the comm before we pass control of the transfer
		 * to the polling thread.
		 */
		if (comm != dev->me && !VDI_COMM_ISINIT(comm) &&
		    VDI_FAILED(vdi_comm_enable(dev, comm, 1)))
			return VDI_RET_ERR_INTERNAL;
	}
#ifdef WITH_PROFILE
	else
		dev->prof_commany++;
#endif

	mpmsg = (struct vdi_mpmsg *)VDI_VBUF_GET_VBUF(dev, dev->vzones,
	    sizeof(struct vdi_mpmsg), NULL);
	if (mpmsg == NULL) {
		VDI_LOG("Failed to retrieve vbuf for mpmsg");
		return VDI_RET_ERR_ALLOC;
	}

	mpmsg->mreq = mreq;
	mpmsg->chnksize =
#ifdef WITH_SMP
	    (mreq->commid == VDI_COMM_ANY || !(comm->flags & VDI_COMM_FLAG_SMP))
	    ? CFG(VDI_DEFAULT_CHNKSIZE) : mreq->len;
#else
	    CFG(VDI_DEFAULT_CHNKSIZE);
#endif
	mpmsg->cparts = 0;
	mpmsg->winlen = CFG(VDI_DEFAULT_WINLEN);
	mpmsg->comm = comm;
	mpmsg->seqno = dev->mp_seqno++;
	mpmsg->peer_seqno = -1;
	mpmsg->flags = 0;
	mpmsg->tag = mreq->tag;
	mpmsg->next = mpmsg->prev = NULL;
	mpmsg->avail = MIN(mpmsg->winlen, VDI_MPMSG_PARTS(mpmsg));
	mpmsg->maxposts = 1;
	mpmsg->bmap = NULL;

#ifdef WITH_PROFILE
	if (mreq->async)
		dev->mp_async++;
	else
		dev->mp_sync++;
#endif

	mpmsg->lparts = (struct vdi_mpmsg_lpart *)
	    malloc(sizeof(struct vdi_mpmsg_lpart) * VDI_MPMSG_PARTS(mpmsg));
	if (mpmsg->lparts == NULL) {
		VDI_LOG("malloc failed");
		vdi_vbuf_release_vbuf(dev, dev->vzones, mpmsg);
		return VDI_RET_ERR_ALLOC;
	}

	mpmsg->rparts = (struct vdi_mpmsg_rpart *)
	    malloc(sizeof(struct vdi_mpmsg_rpart) * VDI_MPMSG_PARTS(mpmsg));
	if (mpmsg->rparts == NULL) {
		VDI_LOG("malloc failed");
		free(mpmsg->lparts);
		vdi_vbuf_release_vbuf(dev, dev->vzones, mpmsg);
		return VDI_RET_ERR_ALLOC;
	}

	if (pthread_mutex_init(&mpmsg->mut, NULL) != 0) {
		VDI_LOG("Failed to initialize mutex in mpmsg");
		free(mpmsg->lparts);
		free(mpmsg->rparts);
		vdi_vbuf_release_vbuf(dev, dev->vzones, mpmsg);
		return VDI_RET_ERR_INTERNAL;
	}

	if (pthread_cond_init(&mpmsg->cond, NULL) != 0) {
		VDI_LOG("Failed to initialize condvar in mpmsg");
		pthread_mutex_destroy(&mpmsg->mut);
		free(mpmsg->lparts);
		free(mpmsg->rparts);
		vdi_vbuf_release_vbuf(dev, dev->vzones, mpmsg);
		return VDI_RET_ERR_INTERNAL;
	}

	VDI_DEBUG("** Starting MPMSG %s (%d) of %lld bytes **",
	    VDI_DIRTOSTR(mpmsg->mreq->dir), mpmsg->seqno, mreq->len);

	/* If this is a self-to-self, check the self list. */
	if (mpmsg->comm == dev->me) {
		mreq->hnd = mpmsg;
		return vdi_mpmsg_selfstart(dev, mpmsg);
	}

	mpmsg->bmap = bitmap_create(VDI_MPMSG_PARTS(mpmsg),
	    VDI_MPMSG_BMAP_STRIDE);
	if (mpmsg->bmap == NULL) {
		VDI_LOG("Failed to allocate MPMSG bitmap");
		vdi_mpmsg_deallocate(dev, mpmsg);
		return VDI_RET_ERR_ALLOC;
	}

	/* Put this entry into the mpmsg linked list. */

	if (pthread_mutex_lock(&dev->poll_mut) != 0) {
		VDI_LOG("Failed to lock polling thread mutex");
		vdi_mpmsg_deallocate(dev, mpmsg);
		return VDI_RET_ERR_INTERNAL;
	}

	if (!mreq->async &&
	    (dev->flags & VDI_DEV_FLAG_MPSLEEP) &&
	    uck_ll_size(dev->mp_queue) == 0 &&
	    uck_ll_size(dev->mp_active) == 0) {

		dev->flags |= VDI_DEV_FLAG_MPCUTTHRU;
		MUTEX_UNLOCK(dev->poll_mut);

		ret = vdi_mpmsg_xfer_block(dev, mpmsg);

		MUTEX_LOCK(dev->poll_mut);
		dev->flags &= ~VDI_DEV_FLAG_MPCUTTHRU;
		MUTEX_UNLOCK(dev->poll_mut);


		if (VDI_FAILED(ret))
			vdi_mpmsg_deallocate(dev, mpmsg);

		mreq->hnd = mpmsg;
#ifdef WITH_PROFILE
		dev->mp_cutthru++;
#endif
		return ret;
	}

	if (uck_ll_add_tail(dev->mp_queue, mpmsg) == NULL) {
		VDI_LOG("Failed to add mpmsg to tail");
		pthread_mutex_unlock(&dev->poll_mut);
		vdi_mpmsg_deallocate(dev, mpmsg);
		return VDI_RET_ERR_INTERNAL;
	}

	/* Signal new entries available. */
	if (pthread_cond_broadcast(&dev->poll_cond) != 0) {
		VDI_LOG("Failed to signal polling thread");
		pthread_mutex_unlock(&dev->poll_mut);
		vdi_mpmsg_deallocate(dev, mpmsg);
		return VDI_RET_ERR_INTERNAL;
	}

	if (pthread_mutex_unlock(&dev->poll_mut) != 0) {
		VDI_LOG("Failed to unlock polling thread mutex");
		vdi_mpmsg_deallocate(dev, mpmsg);
		return VDI_RET_ERR_INTERNAL;
	}

	mreq->hnd = mpmsg;
	return VDI_RET_OK;
}

static vdi_return_t
vdi_mpmsg_pollrecv(vdidev_t dev, comm_t comm)
{
	struct vdi_pba_recv_buffer buf;
	struct vdi_mpmsg *mpmsg;
	struct vdi_smsg_pak_msghdr *msg;
	vdi_return_t ret;

#ifdef WITH_SMP
	if (VDI_IS_SMP(comm))
		return VDI_RET_OK;
#endif

	MUTEX_LOCK(comm->mut_poll);
	do {
		ret = vdi_pba_find_recv_buffer(dev, comm, vdi_mpmsg_cmprbuf_any,
		    &mpmsg, &buf, &comm->pba_ctrl, FALSE);
		if (VDI_SUCCESS(ret)) {
			if (mpmsg == NULL) {
				ret = vdi_mpmsg_handle_noassoc_pak(dev, comm,
				    buf.fr);
				/*
				 * If vdi_mpmsg_handle_noassoc_pak()
				 * returns VDI_RET_OK, then the packet
				 * was associated inline
				 * correctly. Therefore, it is safe to
				 * go ahead and process this message
				 * b/c it is associated with a mpmsg.
				 */
				if (VDI_SUCCESS(ret)) {
					int32_t hash[3];

					msg = (struct vdi_smsg_pak_msghdr *)
					    buf.fr->data;

					VDI_MPMSG_MAKEHASH(hash, comm->id,
					    VDI_MPMSG_CTLMSG_FIELD(msg, seqno),
					    VDI_MPMSG_CTLMSG_FIELD(msg, dir));
					if (!uck_htbl_find(dev->mpht, hash,
					    sizeof(hash), (void **)&mpmsg)) {
						VDI_LOG(
						    "Failed to lookup mpmsg");
						return VDI_RET_ERR_INTERNAL;
					}
				} else if (ret == VDI_RET_ERR_BUSY)
					/*
					 * The message was queued
					 * correctly in the
					 * non-associated packet list,
					 * so reset this to a succeed
					 * condition so we don't bork
					 * out below.
					 */
					ret = VDI_RET_OK;
			}

			/* If mpmsg != NULL, the packet is associated
			 * and can be handled correctly.
			 */
			if (mpmsg != NULL) {
				msg = (struct vdi_smsg_pak_msghdr *)
				    buf.fr->data;
				if (msg->type == VDI_SMSG_MSGTYPE_MPMSGPOST)
					ret = vdi_mpmsg_handle_mpmsg_posthdr(
					    dev, comm, mpmsg, msg);
				else
					ret = vdi_mpmsg_handle_mpmsg_finhdr(
					    dev, comm, mpmsg, msg);
			}
			if (VDI_FAILED(ret)) {
				VDI_LOG("Failed to handle packet");
				MUTEX_UNLOCK(comm->mut_poll);
				return ret;
			}

			ret = vdi_pba_release_recv_buffer(dev, comm, &buf,
			    &comm->pba_ctrl);
			if (VDI_FAILED(ret)) {
				VDI_LOG("Failed to release buffer");
				MUTEX_UNLOCK(comm->mut_poll);
				return ret;
			}
		}
	} while (VDI_SUCCESS(ret));
	MUTEX_UNLOCK(comm->mut_poll);

	/*
	 * If there are MPMSG's waiting in the global non-associated list
	 * or in the comm specific non-associated list and there are non-
	 * associated packets for this comm, try to associate any packets
	 * with the MPMSG's...
	 *
	 * XXX: could probably use some work...
	 */
	if ((dev->mp_gnoassoc->len > 0 || comm->mpmsg_noassoc->len > 0) &&
	    comm->pak_noassoc->len > 0)
		return vdi_mpmsg_assoc_packets(dev, comm);

	return ret;
}

static vdi_return_t
vdi_mpmsg_init_xferwr(vdidev_t dev, comm_t comm, struct vdi_mpmsg *mpmsg,
    struct vdi_wr *wr, int part, struct vdi_wr **fin)
{

	wr->pak.buf = VDI_MPMSG_CHNKADDR(mpmsg, part);
	wr->pak.buflen = VDI_MPMSG_CHNKSIZE(mpmsg, part);
	wr->part = part;

	if (bitmap_isset(mpmsg->bmap, part, VDI_MPMSG_BMAP_LPOST))
		wr->mrhnd = mpmsg->lparts[part].mrhnd;
	else {
		if (VDI_FAILED(vdi_reg_mem(dev, wr->pak.buf,
		    VDI_MPMSG_CHNKSIZE(mpmsg, part), &wr->mrhnd))) {
			VDI_LOG("Can't register memory for mpmsg xfer");
			vdi_release_mpmsgwr(dev, wr);
			return VDI_RET_ERR_INTERNAL;
		}
	}

	/* Mark as a send RDMA (sender only of course). */
	if (mpmsg->mreq->dir == VDI_DIR_SEND)
		wr->flags |= VDI_WR_FLAGS_SEND;

#ifdef WITH_CHKPT
	/* If we are checkpointing, mark an RDMA read buffer as dirty. */
	if (mpmsg->mreq->dir == VDI_DIR_RECV)
		vdi_touch_memory_range(wr->pak.buf, wr->pak.buflen);
#endif

	/*
	 * Copy the remote addr and protection key from the post
	 * header.
	 */
	wr->raddr = mpmsg->rparts[part].addr;
	wr->rkey = mpmsg->rparts[part].rkey;

	VDI_DEBUG("MPMSG #%d: transfer from addr %p -> %p with rkey %#x (part: %d) (rp: %d, lp: %d)",
	    wr->mpmsg->seqno, wr->pak.buf, wr->raddr, wr->rkey, part,
	    bitmap_isset(mpmsg->bmap, part, VDI_MPMSG_BMAP_RPOST),
	    bitmap_isset(mpmsg->bmap, part, VDI_MPMSG_BMAP_LPOST));

	if (VDI_FAILED(
	    vdi_mpmsg_finhdr_addpart(dev, comm, mpmsg, fin, part))) {
		VDI_LOG("Failed to add part to FIN");
		return VDI_RET_ERR_INTERNAL;
	}

	bitmap_set(mpmsg->bmap, part, VDI_MPMSG_BMAP_LPOST);
	bitmap_set(mpmsg->bmap, part, VDI_MPMSG_BMAP_FIN);

	/* increase number of pending CQE's */
	dev->npend_cqes++;

	/* If this is an RDMA read, then decrease our flow control bit. */
	if (mpmsg->mreq->dir == VDI_DIR_RECV)
		comm->rdmafc--;

#ifdef WITH_PROFILE
	if (mpmsg->mreq->dir == VDI_DIR_SEND)
		dev->mp_sends++;
	else
		dev->mp_recvs++;
#endif

	return VDI_RET_OK;
}

static vdi_return_t
vdi_mpmsg_posthdr_addpart(vdidev_t dev, comm_t comm, struct vdi_mpmsg *mpmsg,
    struct vdi_wr **post, int part)
{
	struct vdi_smsg_pak_msghdr *msg;
	struct vdi_smsg_pak_mpmsg_posthdr *mpuphdr;

	if (*post == NULL) {
		*post = &g_postwr;

		if (VDI_FAILED(vdi_pba_get_send_wr(dev, comm, &comm->pba_ctrl,
		    *post, 1))) {
			VDI_LOG("Failed to init post wr");
			return VDI_RET_ERR_INTERNAL;
		}

		(*post)->release = NULL;

		msg = VDI_SMSG_PAK2MSG(&(*post)->pak);
		msg->type = VDI_SMSG_MSGTYPE_MPMSGPOST;
		msg->tag = mpmsg->tag;
		msg->size = sizeof(struct vdi_smsg_pak_mpmsg_posthdr);

		mpuphdr = (struct vdi_smsg_pak_mpmsg_posthdr *)msg->data;
		mpuphdr->pparts = 0;
		mpuphdr->seqno = mpmsg->seqno;
		mpuphdr->dir = mpmsg->mreq->dir;
		mpuphdr->len = mpmsg->mreq->len;
#ifdef WITH_CHKPT
#if 0
		mpuphdr->epoch = _dv_restore_count;
#endif
#endif
	}

	msg = VDI_SMSG_PAK2MSG(&(*post)->pak);
	msg->size += sizeof(struct vdi_smsg_pak_mpmsg_ppart);

	mpuphdr = (struct vdi_smsg_pak_mpmsg_posthdr *)msg->data;
	mpuphdr->parts[mpuphdr->pparts].part = part;
	mpuphdr->parts[mpuphdr->pparts].addr =
	    (intptr_t)VDI_MPMSG_CHNKADDR(mpmsg, part);

	if (VDI_FAILED(vdi_reg_mem(dev,
	    (void *)(intptr_t)mpuphdr->parts[mpuphdr->pparts].addr,
	    (int64_t)VDI_MPMSG_CHNKSIZE(mpmsg, part),
	    &mpmsg->lparts[part].mrhnd))) {
		VDI_LOG("Can't register memory");
		return VDI_RET_ERR_INTERNAL;
	}

#ifdef WITH_CHKPT
	/* A receiver must mark his buffer as dirty. */
	if (mpmsg->mreq->dir == VDI_DIR_RECV)
		vdi_touch_memory_range(
		(void *)(intptr_t)mpuphdr->parts[mpuphdr->pparts].addr,
		VDI_MPMSG_CHNKSIZE(mpmsg, part));
#endif

	VDI_DEBUG("MPMSG #%d: registered memory at %p(%lld) rkey: %#x for part %d",
	    mpmsg->seqno, mpuphdr->parts[mpuphdr->pparts].addr,
	    VDI_MPMSG_CHNKSIZE(mpmsg, part),
	    mpmsg->lparts[part].mrhnd.vhnd.rkey, part);

	mpuphdr->parts[mpuphdr->pparts].rkey = mpmsg->lparts[part].mrhnd.vhnd.rkey;
	bitmap_set(mpmsg->bmap, part, VDI_MPMSG_BMAP_LPOST);

	mpuphdr->pparts++;
	return VDI_RET_OK;
}

static vdi_return_t
vdi_mpmsg_finhdr_addpart(vdidev_t dev, comm_t comm, struct vdi_mpmsg *mpmsg,
    struct vdi_wr **fin, int part)
{
	struct vdi_smsg_pak_msghdr *msg;
	struct vdi_smsg_pak_mpmsg_finhdr *mpfinhdr;

	if (*fin == NULL) {
		*fin = &g_finwr;

		if (VDI_FAILED(vdi_pba_get_send_wr(dev, comm, &comm->pba_ctrl,
		    *fin, 1))) {
			VDI_LOG("Failed to init fin send wr");
			return VDI_RET_ERR_INTERNAL;
		}

		(*fin)->release = NULL;

		msg = VDI_SMSG_PAK2MSG(&(*fin)->pak);
		msg->type = VDI_SMSG_MSGTYPE_MPMSGFIN;
		msg->tag = mpmsg->tag;
		msg->size = sizeof(struct vdi_smsg_pak_mpmsg_finhdr);

		mpfinhdr = (struct vdi_smsg_pak_mpmsg_finhdr *)
		    msg->data;
		mpfinhdr->seqno = mpmsg->seqno;
		mpfinhdr->dir = mpmsg->mreq->dir;
		mpfinhdr->len = mpmsg->mreq->len;
		mpfinhdr->cparts = 0;
	}

	msg = VDI_SMSG_PAK2MSG(&(*fin)->pak);
	msg->size += sizeof(int32_t);
	mpfinhdr = (struct vdi_smsg_pak_mpmsg_finhdr *)
	    msg->data;
	mpfinhdr->parts[mpfinhdr->cparts++] = part;

	VDI_DEBUG("MPMSG #%d: add part %d to FIN", mpmsg->seqno, part);

	return VDI_RET_OK;
}

static vdi_return_t
vdi_mpmsg_pollsend(vdidev_t dev, comm_t comm, struct vdi_mpmsg *mpmsg)
{
	struct vdi_wr *wrlst_head, *wrlst_tail;
	struct vdi_wr *fin, *post, *temp;
	bword_t bit;
	buword_t savebit;
	int wrlst_len;
	vdi_return_t ret;
	int xfer_credit, xfers_total, post_count;

	wrlst_head = wrlst_tail = fin = post = temp = NULL;
	wrlst_len = 0;

	xfer_credit = xfers_total = 0;
	post_count = 0;
	BITMAP_FOREACH_NOTSET(mpmsg->bmap, bit, VDI_MPMSG_BMAP_FIN, savebit) {
#ifdef WITH_SMP
		if (VDI_IS_SMP(comm)) {
			if (mpmsg->mreq->dir == VDI_DIR_SEND) {
				ret = vdi_smp_write(dev, comm, mpmsg->mreq->tag,
				    mpmsg->mreq->buf, mpmsg->mreq->len);
				if (VDI_FAILED(ret)) {
					VDI_LOG("Failed to write SMP buffer");
					return ret;
				}
			} else {
				ret = vdi_smp_read(dev, comm, mpmsg->mreq->tag,
				    mpmsg->mreq->buf, mpmsg->mreq->len,
				    mpmsg->mreq->status);
				if (VDI_FAILED(ret)) {
					VDI_LOG("Failed to read SMP buffer");
					return ret;
				}
			}

			bitmap_set(mpmsg->bmap, bit, VDI_MPMSG_BMAP_FIN);
			MUTEX_LOCK(mpmsg->mut);
			mpmsg->cparts++;
			MUTEX_UNLOCK(mpmsg->mut);

			vdi_mpmsg_mark_done(mpmsg);
		} else
#endif
		if (mpmsg->mreq->dir == VDI_DIR_SEND &&
		    bitmap_isset(mpmsg->bmap, bit, VDI_MPMSG_BMAP_RPOST)) {
			if (!VDI_PBA_CANSEND(&comm->pba_ctrl) && fin == NULL)
				/* no space for fin...exit */
				break;

			/* If the sender has already posted this packet
			 * then increase our available packet slots so
			 * that we can actually send this msg.
			 */
			if (bitmap_isset(mpmsg->bmap, bit,
				VDI_MPMSG_BMAP_LPOST)) {
				mpmsg->avail++;
				xfer_credit--;
			}

			/* Check for availability of message slots. */
			if (mpmsg->avail == 0)
				break;

			xfer_credit++;
			xfers_total++;

			/* We have room to send part! */
			temp = vdi_mpmsg_getwr(dev, comm, mpmsg);
			if (temp == NULL) {
				VDI_LOG("Failed to get work request");
				return VDI_RET_ERR_ALLOC;
			}
			ret = vdi_mpmsg_init_xferwr(dev, comm, mpmsg, temp, bit,
			    &fin);
			if (VDI_FAILED(ret)) {
				VDI_LOG("Failed to init transfer");
				return ret;
			}

			/* add to list */
			SLIST_ADD_TAIL(temp, wrlst_head, wrlst_tail);
			wrlst_len++;
			mpmsg->avail--;

			if (xfer_credit >= VDI_MPMSG_MAXSEND)
				break;
		} else if (mpmsg->mreq->dir == VDI_DIR_RECV &&
		    bitmap_isset(mpmsg->bmap, bit, VDI_MPMSG_BMAP_RPOST) &&
		    !bitmap_isset(mpmsg->bmap, bit, VDI_MPMSG_BMAP_LPOST) &&
		    mpmsg->avail > 0 && comm->rdmafc > 0) {

			temp = vdi_mpmsg_getwr(dev, comm, mpmsg);
			if (temp == NULL) {
				VDI_LOG("Failed to get work request");
				return VDI_RET_ERR_ALLOC;
			}
			ret = vdi_mpmsg_init_xferwr(dev, comm,
			    mpmsg, temp, bit, &fin);
			if (VDI_FAILED(ret)) {
				VDI_LOG("Failed to init transfer");
				return ret;
			}

			xfer_credit++;
			xfers_total++;

			/* add to list */
			SLIST_ADD_TAIL(temp, wrlst_head, wrlst_tail);
			wrlst_len++;
			mpmsg->avail--;

			if (xfer_credit >= VDI_MPMSG_MAXSEND)
				break;
		} else if (!bitmap_isset(mpmsg->bmap, bit,
			       VDI_MPMSG_BMAP_LPOST)) {
			if (mpmsg->avail == 0)
				break;

			/* If transfers are being made, exit and make
			 * those before any posting.
			 */
			if (xfers_total > 0)
				break;

			if (!VDI_PBA_CANSEND(&comm->pba_ctrl) &&
			    post == NULL)
				/* no space for post header...exit */
				break;

			ret = vdi_mpmsg_posthdr_addpart(dev, comm, mpmsg, &post,
			    bit);
			if (VDI_FAILED(ret)) {
				VDI_LOG("Failed to add part to POST");
				return ret;
			}

			mpmsg->avail--;

			if (++post_count >= mpmsg->maxposts)
				break;
		}
	}

	/* If we've posted, increase the maximum number of allowed posts. */
	if (post != NULL && mpmsg->maxposts < VDI_MPMSG_MAXPOST)
		mpmsg->maxposts++;

	if (fin != NULL) {
		/*
		 * If we are the receiver, then we can't post the FIN
		 * until the RDMA read operations have
		 * completed. Simply posting the FIN after the RDMA
		 * reads does not work because RDMA writes and reads
		 * are handled in parallel -- the FIN might get there
		 * before the data transfer, causing the memory to be
		 * deregistered prematurely. Therefore, set the fence
		 * bit on the FIN so that we know all RDMA read's will
		 * be completed before the FIN.
		 */
		if (mpmsg->mreq->dir == VDI_DIR_RECV)
			fin->flags |= VDI_WR_FLAGS_FENCE;

		VDI_SMSG_PAK_UPDATEFRAMESIZE(&fin->pak);
		SLIST_ADD_TAIL(fin, wrlst_head, wrlst_tail);
		wrlst_len++;
	}
	if (post != NULL) {
		VDI_SMSG_PAK_UPDATEFRAMESIZE(&post->pak);
		SLIST_ADD_TAIL(post, wrlst_head, wrlst_tail);
		wrlst_len++;
	}
	if (wrlst_len > 0) {
#ifdef DEBUG
		struct vdi_wr *twr;

		VDI_DEBUG1("MPMSG #%d: sending a list of %d messages, wrlst_head: %p",
		    mpmsg->seqno, wrlst_len, wrlst_head);

		for (twr = wrlst_head; twr != NULL; twr = twr->next) {
			VDI_DEBUG1("At: %p is a %s (I'm a %s)",
			    twr, (twr == fin) ? "FIN" : (twr == post ? "POST" : "DATA"),
			    mpmsg->mreq->dir == VDI_DIR_RECV ? "RECV" : "SEND");
		}
#endif

		if (VDI_FAILED(vdi_post_send(dev, comm, wrlst_head,
		    wrlst_len))) {
			VDI_LOG("Failed to post send transfers");
			return VDI_RET_ERR_INTERNAL;
		}
	}

	return VDI_RET_OK;
}

static inline vdi_return_t
vdi_mpmsg_remove_dead(vdidev_t dev)
{
	uck_linklist_iter_t le;
	struct vdi_mpmsg *mpmsg;

	/* must hold mutex! */
	assert(pthread_mutex_trylock(&dev->poll_mut) != 0);

	for (le = uck_ll_iter_head(dev->mp_done); le != NULL;) {
		mpmsg = (struct vdi_mpmsg *)uck_ll_iter_data(le);
		MUTEX_LOCK(mpmsg->mut);
		if (mpmsg->flags & VDI_MPMSG_FLAG_COMPLETE) {
			MUTEX_UNLOCK(mpmsg->mut);
			vdi_mpmsg_deallocate(dev, mpmsg);
			dev->mp_numdead--;
			le = uck_ll_remove_iter(dev->mp_done, le);
		} else {
			MUTEX_UNLOCK(mpmsg->mut);
			le = uck_ll_iter_next(le);
		}
	}

	return VDI_RET_OK;
}

/* Move new entries from mp_queue into the active list mp_active. */
static inline vdi_return_t
vdi_mpmsg_update_active(vdidev_t dev)
{
	struct vdi_mpmsg *mpmsg, *mpmsg2;
	uck_linklist_iter_t li;

	/* must have mutex locked */
	assert(pthread_mutex_trylock(&dev->poll_mut) != 0);

	/* Move new entries into the active list */
	while (dev->mp_queue->len > 0) {
		mpmsg = uck_ll_pop_head(dev->mp_queue);

		/* Walk backwards up the list to find any potential matches. */
		/* XXX: O(n^2) ==> fixme please! */
		UCK_LL_FOREACH_REV(dev->mp_active, li) {
			mpmsg2 = uck_ll_iter_data(li);
			if (VDI_MSGREQ_MATCH(mpmsg, mpmsg2)) {
				VDI_DEBUG1("matched MPMSG #%d with #%d",
				    mpmsg->seqno,
				    mpmsg2->seqno);

				/* Add chain link. */
				mpmsg2->next = mpmsg;
				mpmsg->prev = mpmsg2;
				break;
			}
		}

		if (uck_ll_add_tail(dev->mp_active, mpmsg) == NULL) {
			VDI_LOG("Failed to add message to active list");
			return VDI_RET_ERR_INTERNAL;
		}

		if (mpmsg->comm == NULL) {
			MUTEX_LOCK(dev->mp_gnoassoc_mut);
			if (uck_ll_add_tail(dev->mp_gnoassoc, mpmsg) == NULL) {
				VDI_LOG("Failed to associate message");
				MUTEX_UNLOCK(dev->mp_gnoassoc_mut);
				return VDI_RET_ERR_INTERNAL;
			}
			MUTEX_UNLOCK(dev->mp_gnoassoc_mut);
		} else {
			MUTEX_LOCK(mpmsg->comm->mut);
			if (uck_ll_add_tail(mpmsg->comm->mpmsg_noassoc, mpmsg)
			    == NULL) {
				VDI_LOG("Failed to add message to noassoc list");
				MUTEX_UNLOCK(mpmsg->comm->mut);
				return VDI_RET_ERR_INTERNAL;
			}
			MUTEX_UNLOCK(mpmsg->comm->mut);
		}
	}

	return VDI_RET_OK;
}

static inline void
vdi_mpmsg_remove_hash(vdidev_t dev, struct vdi_mpmsg *mpmsg)
{
	int32_t hash[3];

	VDI_MPMSG_MAKEHASH(hash, mpmsg->comm->id, mpmsg->peer_seqno,
	    VDI_DIR_OPP(mpmsg->mreq->dir));
	if (uck_htbl_delete(dev->mpht, hash, sizeof(hash)) == -1)
		VDI_LOG("Failed to remove entry from hash table");
}

/*
 * Associate a packet with a MPMSG.
 */
static inline vdi_return_t
vdi_mpmsg_assoc_mpmsg(vdidev_t dev, comm_t comm,
    struct vdi_smsg_pak_msghdr *msg)
{
	struct vdi_mpmsg *mpmsg1, *mpmsg2, *mpmsg;
	uck_linklist_iter_t mp_li1, mp_li2;
	int32_t dir, seqno;
	int32_t hash[3];

	/* must have comm->mut locked! */
	assert(pthread_mutex_trylock(&comm->mut) != 0);

	MUTEX_LOCK(dev->mp_gnoassoc_mut);

	mp_li1 = uck_ll_iter_head(comm->mpmsg_noassoc);
	mp_li2 = uck_ll_iter_head(dev->mp_gnoassoc);
	for (; mp_li1 != NULL || mp_li2 != NULL;) {
		VDI_DEBUG("Associating for comm [%d], comm->noassoc: %d, global: %d, pak_noassoc: %d",
		    comm->id, comm->mpmsg_noassoc->len, dev->mp_gnoassoc->len,
		    comm->pak_noassoc->len);
		mpmsg1 = mpmsg2 = mpmsg = NULL;
		if (mp_li1 != NULL)
			mpmsg1 = (struct vdi_mpmsg *)uck_ll_iter_data(mp_li1);
		if (mp_li2 != NULL)
			mpmsg2 = (struct vdi_mpmsg *)uck_ll_iter_data(mp_li2);

		/* Decide which mpmsg to associate this with. */
		if (mpmsg1 == NULL)
			mpmsg = mpmsg2;
		else if (mpmsg2 == NULL)
			mpmsg = mpmsg1;
		else if (mpmsg1->seqno < mpmsg2->seqno)
			mpmsg = mpmsg1;
		else
			mpmsg = mpmsg2;

		if (msg->type == VDI_SMSG_MSGTYPE_MPMSGPOST ||
		    msg->type == VDI_SMSG_MSGTYPE_MPMSGFIN) {
			dir = VDI_MPMSG_CTLMSG_FIELD(msg, dir);
			seqno = VDI_MPMSG_CTLMSG_FIELD(msg, seqno);
		} else {
			VDI_LOG("Incorrect message type in pak");
			MUTEX_UNLOCK(dev->mp_gnoassoc_mut);
			return VDI_RET_ERR_INTERNAL;
		}

		VDI_DEBUG("Checking whether mpmsg #%d (%d/%d) assocs with (%d/%d)",
		    mpmsg->seqno, mpmsg->mreq->dir, mpmsg->tag, dir, msg->tag);

		if (dir == VDI_DIR_OPP(mpmsg->mreq->dir) &&
		    (msg->tag == mpmsg->tag || mpmsg->tag == VDI_TAG_ANY ||
		     msg->tag == VDI_TAG_ANY)) {
			VDI_DEBUG("Found matching packet for mpmsg: #%d (%d)",
			    mpmsg->seqno, seqno);

			mpmsg->comm = comm;

			/*
			 * Record the status information now
			 * that we have associated this message.
			 */
			if (mpmsg->mreq->status != NULL) {
				mpmsg->mreq->status->comm = comm->id;
				mpmsg->mreq->status->tag = msg->tag;

				/* XXX: need sizing support */
				mpmsg->mreq->status->len =
				    mpmsg->mreq->len;
			}

			VDI_MPMSG_MAKEHASH(hash, comm->id, seqno, dir);
			if (uck_htbl_insert(dev->mpht, hash, sizeof(hash),
				mpmsg) != 1) {
				VDI_LOG("Failed to insert mpmsg into hashtable");
				MUTEX_UNLOCK(dev->mp_gnoassoc_mut);
				return VDI_RET_ERR_INTERNAL;
			}

			/* mark as asociated */
			mpmsg->flags |= VDI_MPMSG_FLAG_ASSOC;
			mpmsg->peer_seqno = seqno;
		}

		/* remove from the mpmsg list if we matched a packet */
		if (mpmsg->flags & VDI_MPMSG_FLAG_ASSOC) {
			if (mpmsg == mpmsg1)
				mp_li1 = uck_ll_remove_iter(
					comm->mpmsg_noassoc, mp_li1);
			else
				mp_li2 = uck_ll_remove_iter(dev->mp_gnoassoc,
				    mp_li2);

			/* Go no further! */
			MUTEX_UNLOCK(dev->mp_gnoassoc_mut);
			return VDI_RET_OK;
		} else {
			if (mpmsg == mpmsg1)
				mp_li1 = uck_ll_iter_next(mp_li1);
			else
				mp_li2 = uck_ll_iter_next(mp_li2);
		}
	}

	MUTEX_UNLOCK(dev->mp_gnoassoc_mut);
	return VDI_RET_ERR_BUSY;
}

/* Associate packets with MPMSGs.
 *
 * XXX: this might be a big performance hit!
 */
static inline vdi_return_t
vdi_mpmsg_assoc_packets(vdidev_t dev, comm_t comm)
{
	uck_linklist_iter_t li;
	struct vdi_smsg_pak_frhdr *fr;
	struct vdi_smsg_pak_msghdr *msg;
	struct vdi_mpmsg *mpmsg;
	vdi_return_t ret;
	int32_t dir, seqno;
	int32_t hash[3];

	MUTEX_LOCK(comm->mut);
	for (li = uck_ll_iter_head(comm->pak_noassoc); li != NULL;) {
		/* Pull out packet. */
		fr = (struct vdi_smsg_pak_frhdr *)uck_ll_iter_data(li);
		msg = (struct vdi_smsg_pak_msghdr *)fr->data;

		if (msg->type == VDI_SMSG_MSGTYPE_MPMSGPOST ||
		    msg->type == VDI_SMSG_MSGTYPE_MPMSGFIN) {
			dir = VDI_MPMSG_CTLMSG_FIELD(msg, dir);
			seqno = VDI_MPMSG_CTLMSG_FIELD(msg, seqno);
		} else {
			VDI_LOG("Incorrect message type in pak (%d)",
			    msg->type);
			MUTEX_UNLOCK(comm->mut);
			return VDI_RET_ERR_INTERNAL;
		}
		VDI_MPMSG_MAKEHASH(hash, comm->id, seqno, dir);
		if (!uck_htbl_find(dev->mpht, hash, sizeof(hash),
		    (void **)&mpmsg)) {
			ret = vdi_mpmsg_assoc_mpmsg(dev, comm, msg);
			if (VDI_SUCCESS(ret)) {
				if (!uck_htbl_find(dev->mpht, hash,
				    sizeof(hash), (void **)&mpmsg)) {
					VDI_LOG(
					    "Failed to find MPMSG after assoc");
					MUTEX_UNLOCK(comm->mut);
					return VDI_RET_ERR_INTERNAL;
				}
			}
		}

		/* Not 'else if' because this allows for fall through above. */
		if (mpmsg != NULL) {
			/* handle this msg */
			if (msg->type == VDI_SMSG_MSGTYPE_MPMSGPOST)
				ret = vdi_mpmsg_handle_mpmsg_posthdr(
					dev, mpmsg->comm, mpmsg, msg);
			else
				ret = vdi_mpmsg_handle_mpmsg_finhdr(
					dev, mpmsg->comm, mpmsg, msg);
			if (VDI_FAILED(ret)) {
				VDI_LOG("Failed to handle packet");
				MUTEX_UNLOCK(comm->mut);
				return ret;
			}

			ret = vdi_vbuf_release_vbuf(dev, dev->vzones, fr);
			if (VDI_FAILED(ret)) {
				VDI_LOG("Failed to release noassoc packet");
				MUTEX_UNLOCK(comm->mut);
				return ret;
			}

			li = uck_ll_remove_iter(comm->pak_noassoc, li);
		} else
			li = uck_ll_iter_next(li);
	}

	MUTEX_UNLOCK(comm->mut);
	return VDI_RET_OK;
}

static inline vdi_return_t
vdi_mpmsg_xfer_block(vdidev_t dev, struct vdi_mpmsg *mpmsg)
{
	int loop_count;

	/* Send a single blocking MPMSG without using main
	 * connection polling loop.
	 */

	/* Add to the appropriate non-associated list. */
	if (mpmsg->comm == NULL) {
		MUTEX_LOCK(dev->mp_gnoassoc_mut);
		if (uck_ll_add_tail(dev->mp_gnoassoc, mpmsg) == NULL) {
			VDI_LOG("Failed to associate message");
			MUTEX_UNLOCK(dev->mp_gnoassoc_mut);
			return VDI_RET_ERR_INTERNAL;
		}
		MUTEX_UNLOCK(dev->mp_gnoassoc_mut);
	} else {
		MUTEX_LOCK(mpmsg->comm->mut);
		if (uck_ll_add_tail(mpmsg->comm->mpmsg_noassoc, mpmsg)
		    == NULL) {
			VDI_LOG("Failed to add message to noassoc list");
			MUTEX_UNLOCK(mpmsg->comm->mut);
			return VDI_RET_ERR_INTERNAL;
		}
		MUTEX_UNLOCK(mpmsg->comm->mut);
	}

	for (loop_count = 1;; loop_count++) {
		if (VDI_FAILED(vdi_mpmsg_poll_xfer(dev, mpmsg, loop_count))) {
			VDI_LOG("Failed to poll transfer");
			return VDI_RET_ERR_INTERNAL;
		}

		if (VDI_MPMSG_ISDONE(mpmsg) ||
		    VDI_MPMSG_ISCANCELED(mpmsg)) {
			mpmsg->flags |= VDI_MPMSG_FLAG_CUTTHRU;
			vdi_mpmsg_remove_hash(dev, mpmsg);
			break;
		}
	}

	return VDI_RET_OK;
}

static inline vdi_return_t
vdi_mpmsg_poll_xfer(vdidev_t dev, struct vdi_mpmsg *mpmsg, int loop_count)
{
	vdi_return_t ret;
	vdi_comm_iter_t listk, *li;
	comm_t comm;

	/* If this message has been canceled, check whether it posted
	 * at all and if not, exclude it.
	 */
	if (mpmsg->flags & VDI_MPMSG_FLAG_CANCELED) {
		if (bitmap_get_nset(mpmsg->bmap, VDI_MPMSG_BMAP_LPOST) == 0 &&
		    bitmap_get_nset(mpmsg->bmap, VDI_MPMSG_BMAP_RPOST) == 0) {
			/* Marking COMPLETE && CANCEL marks done. */
			vdi_mpmsg_mark_complete(dev, mpmsg);

			VDI_LOG("Canceling MPMSG #%d\n", mpmsg->seqno);
			return VDI_RET_OK;
		} else {
			/* clear the cancel bit -- xfers in progress
			 * can't be stopped
			 */
			MUTEX_LOCK(mpmsg->mut);
			mpmsg->flags &= ~VDI_MPMSG_FLAG_CANCELED;
			MUTEX_UNLOCK(mpmsg->mut);

			VDI_LOG("Unable to cancel MPMSG #%d\n", mpmsg->seqno);
		}
	}

	/* If this message is part of a chain, then do not initiate a
	 * transfer until all messages before it in the chain are
	 * posted.
	 */
	if (mpmsg->prev != NULL && bitmap_get_nset(mpmsg->prev->bmap,
	    VDI_MPMSG_BMAP_LPOST) == 0)
		return VDI_RET_OK;

	MUTEX_LOCK(dev->poll_mut);
	if (dev->cqe_avail > 0 && VDI_FAILED(vdi_poll_cq(dev))) {
		VDI_LOG("Failed to poll completion queue");
		MUTEX_UNLOCK(dev->poll_mut);
		return VDI_RET_ERR_INTERNAL;
	}
	MUTEX_UNLOCK(dev->poll_mut);

	/* If the comm is NULL it means this is a receive from COMMANY
	 * MPMSG and we must hence poll each comm. This will be
	 * replaced with an event driven model in the future to remove
	 * the O(n * m) loop (n == # comms, m == # MPMSGs).
	 */
	if (mpmsg->comm == NULL) {
		MUTEX_LOCK(dev->poll_mut);
		VDI_COMM_FOREACH_ACTIVE(dev, li, listk) {
			comm = VDI_COMM_ITER(li);

			VDI_COMM_SKIPME(dev, comm);
#ifdef WITH_SMP
			if (VDI_IS_SMP(comm)) {
				if (VDI_SUCCESS(vdi_smp_probe(dev, comm,
				    mpmsg->mreq->tag, NULL, FALSE))) {
					bitmap_t bmap;

					/* this is an SMP xfer...correct mpmsg*/
					mpmsg->comm = comm;
					mpmsg->chnksize = mpmsg->mreq->len;
					bmap = bitmap_realloc(mpmsg->bmap, 1);
					if (bmap == NULL) {
						VDI_LOG(
						    "Failed to create bitmap");
						return VDI_RET_ERR_ALLOC;
					}
					mpmsg->bmap = bmap;
				}
			} else
#endif
			if (comm->mp_loop != loop_count) {
				ret = vdi_mpmsg_pollrecv(dev, comm);
				if (VDI_FAILED(ret) && ret != VDI_RET_ERR_BUSY){
					VDI_LOG("Failed to poll recvs");
					return ret;
				}
				comm->mp_loop = loop_count;
			}
		}
		MUTEX_UNLOCK(dev->poll_mut);
	} else if (mpmsg->comm->mp_loop != loop_count) {
		ret = vdi_mpmsg_pollrecv(dev, mpmsg->comm);
		if (VDI_FAILED(ret) && ret != VDI_RET_ERR_BUSY) {
			VDI_LOG("Failed to poll recv");
			return VDI_RET_ERR_INTERNAL;
		}
		mpmsg->comm->mp_loop = loop_count;
	}

	/* If we still don't have a comm, return. */
	if (mpmsg->comm == NULL)
		return VDI_RET_OK;

#ifdef WITH_SMP
	if (!VDI_IS_SMP(mpmsg->comm))
#endif
	{
		ret = vdi_pba_reap_credits(dev, mpmsg->comm,
		    &mpmsg->comm->pba_ctrl, 0);
		if (VDI_FAILED(ret) && ret != VDI_RET_ERR_BUSY) {
			VDI_LOG("Failed to reap credits");
			return VDI_RET_ERR_INTERNAL;
		}
	}

	/* Attempt posts/xfers if there are parts not marked finished. */
	if (bitmap_get_nset(mpmsg->bmap, VDI_MPMSG_BMAP_FIN) <
	    VDI_MPMSG_PARTS(mpmsg) &&
	    VDI_FAILED(vdi_mpmsg_pollsend(dev, mpmsg->comm, mpmsg))) {
		VDI_LOG("Failed to poll send");
		return VDI_RET_ERR_INTERNAL;
	}

	return VDI_RET_OK;
}

static vdi_return_t
vdi_mpmsg_poll_xfers(vdidev_t dev, int loop_count)
{
	uck_linklist_iter_t li;
	struct vdi_mpmsg *mpmsg;

	/* poll transfers */
	for (li = uck_ll_iter_head(dev->mp_active); li != NULL;) {
		mpmsg = (struct vdi_mpmsg *)uck_ll_iter_data(li);

		if (VDI_FAILED(vdi_mpmsg_poll_xfer(dev, mpmsg, loop_count))) {
			VDI_LOG("Failed to poll transfer");
			return VDI_RET_ERR_INTERNAL;
		}

		if (VDI_MPMSG_ISDONE(mpmsg) ||
		    VDI_MPMSG_ISCANCELED(mpmsg)) {
			MUTEX_LOCK(dev->poll_mut);
			uck_ll_add_tail(dev->mp_done, mpmsg);
			MUTEX_UNLOCK(dev->poll_mut);
			vdi_mpmsg_remove_hash(dev, mpmsg);
			li = uck_ll_remove_iter(dev->mp_active,
			    li);

			/* remove from any chaining */
			if (mpmsg->next != NULL)
				mpmsg->next->prev = NULL;
			if (mpmsg->prev != NULL)
				mpmsg->prev->next = NULL;
			mpmsg->prev = mpmsg->next = NULL;

		} else
			li = uck_ll_iter_next(li);
	}

	return VDI_RET_OK;
}

static vdi_return_t
vdi_mpmsg_main_loop(vdidev_t dev)
{
	int loop_count;		/* this may and can wrap */

	loop_count = 0;
	while (1) {
		MUTEX_LOCK(dev->poll_mut);

		while (dev->mp_queue->len == 0 && dev->cqe_avail == 0 &&
		    dev->mp_numdead <= 0 && dev->mp_active->len == 0 &&
		    !(dev->flags &
			(VDI_DEV_FLAG_FROZEN |
			    VDI_DEV_FLAG_SHUTDOWN |
			    VDI_DEV_FLAG_MPCUTTHRU))) {
			VDI_DEBUG("Going into sleep state");
			dev->flags |= VDI_DEV_FLAG_MPSLEEP;
			COND_WAIT(dev->poll_cond, dev->poll_mut);
			dev->flags &= ~VDI_DEV_FLAG_MPSLEEP;
			VDI_DEBUG("Got signal to wakeup!");
		}

		/* Block for a checkpoint if needed. */
		VDI_MPMSG_CHECK_FROZEN();

		/* Check if dead. */
		if (dev->flags & VDI_DEV_FLAG_SHUTDOWN) {
			vdi_mpmsg_remove_dead(dev);
			MUTEX_UNLOCK(dev->poll_mut);
			return VDI_RET_OK;
		}

		/*
		 * Our async CQ event handler increases cqe_avail for
		 * each CQ that comes in, so handle any CQEs that
		 * came in.
		 */
		if (dev->cqe_avail > 0 && VDI_FAILED(vdi_poll_cq(dev)))
			VDI_LOG("Error polling on completion queue");

		/* If threads are marked as stopped (THRSTOPPED) but
		 * the state is not marked frozen (FROZEN) then we are
		 * in CQE poll mode only. (If FROZEN is marked we'll
		 * have stopped earlier...so just check THRSTOPPED
		 * here).
		 */
		if (dev->flags & VDI_DEV_FLAG_THRSTOPPED) {
			MUTEX_UNLOCK(dev->poll_mut);
			LOOP_WAIT();
			continue;
		}

		if (VDI_FAILED(vdi_mpmsg_update_active(dev))) {
			VDI_LOG("Failed to update active list");
			MUTEX_UNLOCK(dev->poll_mut);
			return VDI_RET_ERR_INTERNAL;
		}

		/* Remove dead entries */
		if (dev->mp_numdead > 0)
			vdi_mpmsg_remove_dead(dev);

		MUTEX_UNLOCK(dev->poll_mut);

		while (dev->mp_active->len > 0) {

			MUTEX_LOCK(dev->poll_mut);
			VDI_MPMSG_CHECK_FROZEN();
			MUTEX_UNLOCK(dev->poll_mut);

			if (VDI_FAILED(vdi_mpmsg_poll_xfers(dev, loop_count))) {
				VDI_LOG("Failed to poll transfers");
				return VDI_RET_ERR_INTERNAL;
			}

			MUTEX_LOCK(dev->poll_mut);
			if (dev->cqe_avail > 0 && VDI_FAILED(vdi_poll_cq(dev)))
				VDI_LOG("Error polling on completion queue");

			if (VDI_FAILED(vdi_mpmsg_update_active(dev))) {
				VDI_LOG("Failed to update active list");
				MUTEX_UNLOCK(dev->poll_mut);
				return VDI_RET_ERR_INTERNAL;
			}

			/* Remove dead entries */
			if (dev->mp_numdead > 0)
				vdi_mpmsg_remove_dead(dev);

			MUTEX_UNLOCK(dev->poll_mut);

			LOOP_WAIT();
			loop_count++;
		}
		LOOP_WAIT();
	}

	return VDI_RET_OK;
}

void *
vdi_mpmsg_start_poll(void *data)
{
#if 0
	VAPI_ret_t ret;
#endif
	vdidev_t dev;
	vdi_return_t vdiret;
	uck_linklist_iter_t li;
	struct vdi_mpmsg *mpmsg;

	dev = (vdidev_t)data;
#if 0
	/* Register thread. */
	VAPI_RET(EVAPI_register_thread(), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_LOG("Failed to register thread with VAPI");
		return NULL;
	}
#endif

	VDI_VAPI_RESTORE_ZONE();

	VDI_DEBUG("Starting polling thread");

	vdiret = vdi_mpmsg_main_loop(dev);
	if (VDI_FAILED(vdiret)) {
		MUTEX_LOCK_RET(dev->poll_mut, NULL);

		/*
		 * We must go through every transfer and signal failure.
		 */

		/* Clear active list... */
		for (li = uck_ll_iter_head(dev->mp_active); li != NULL;) {
			mpmsg = (struct vdi_mpmsg *)uck_ll_iter_data(li);

			vdi_mpmsg_mark_failed(mpmsg);

			li = uck_ll_remove_iter(dev->mp_active, li);
			uck_ll_add_tail(dev->mp_done, mpmsg);
		}

		/* Clear queued list... */
		for (li = uck_ll_iter_head(dev->mp_queue); li != NULL;) {
			mpmsg = (struct vdi_mpmsg *)uck_ll_iter_data(li);

			vdi_mpmsg_mark_failed(mpmsg);

			li = uck_ll_remove_iter(dev->mp_queue, li);
			uck_ll_add_tail(dev->mp_done, mpmsg);
		}

		MUTEX_UNLOCK_RET(dev->poll_mut, NULL);
	}

#if 0
	VAPI(EVAPI_deregister_thread());
#endif

	return NULL;
}

vdi_return_t
vdi_mpmsg_init(vdidev_t dev)
{

#ifdef WITH_PROFILE
	dev->mp_sends = dev->mp_recvs = 0;
	dev->mp_async = dev->mp_sync = 0;
	dev->mp_cutthru = 0;
#endif

	dev->mpht = uck_htbl_create(VDI_MPMSG_DEFAULT_HTSIZE);
	if (dev->mpht == NULL) {
		VDI_LOG("Failed to create hash table");
		return VDI_RET_ERR_ALLOC;
	}

	dev->mp_done = uck_ll_create();
	if (dev->mp_done == NULL) {
		VDI_LOG("Failed to create mpmsg linklist");
		return VDI_RET_ERR_ALLOC;
	}

	dev->mp_active = uck_ll_create();
	if (dev->mp_active == NULL) {
		VDI_LOG("Failed to create dev->mp_active linklist");
		return VDI_RET_ERR_ALLOC;
	}

	dev->mp_gnoassoc = uck_ll_create();
	if (dev->mp_gnoassoc == NULL) {
		VDI_LOG("Failed to create dev->mp_gnoassoc linklist");
		return VDI_RET_ERR_ALLOC;
	}

	if (pthread_mutex_init(&dev->mp_gnoassoc_mut, NULL) != 0) {
		VDI_LOG("Failed to init dev->mp_gnoassoc_mut");
		return VDI_RET_ERR_ALLOC;
	}

	return VDI_RET_OK;
}

void
vdi_mpmsg_uninit(vdidev_t dev)
{

	VDI_PROFILE(
 "MPMSG uninit seqno: %d, mp_gnoassoc: %d, mp_active: %d, mp_done: %d entries",
	    dev->mp_seqno, dev->mp_gnoassoc->len, dev->mp_active->len,
	    dev->mp_done->len);
	VDI_PROFILE("MPMSG uninit recvs: %d, sends: %d, async: %d, sync: %d, cutthru: %d",
	    dev->mp_recvs, dev->mp_sends, dev->mp_async, dev->mp_sync,
	    dev->mp_cutthru);

	if (dev->mp_done->len > 0) {
		uck_linklist_iter_t li;
		struct vdi_mpmsg *mpmsg;

		/* Mark all nodes complete and remove them. */
		UCK_LL_FOREACH_FWD(dev->mp_done, li) {
			mpmsg = (struct vdi_mpmsg *)uck_ll_iter_data(li);
			mpmsg->flags |= VDI_MPMSG_FLAG_COMPLETE;
		}
	}
	MUTEX_LOCK_RET(dev->poll_mut, );
	vdi_mpmsg_remove_dead(dev);
	MUTEX_UNLOCK_RET(dev->poll_mut, );
	pthread_mutex_destroy(&dev->mp_gnoassoc_mut);
	uck_ll_free(dev->mp_gnoassoc);
	uck_ll_free(dev->mp_active);
	uck_ll_free(dev->mp_done);
	uck_htbl_destroy(dev->mpht);
}

static vdi_return_t
vdi_mpmsg_reinit_mpmsg(vdidev_t dev, struct vdi_mpmsg *mpmsg)
{

	/* All parts must be reposted and re-registered, so clear
	 * the bitmaps. Also, fully reinitialize the comm.
	 */
	bitmap_clearall(mpmsg->bmap, VDI_MPMSG_BMAP_LPOST);
	bitmap_clearall(mpmsg->bmap, VDI_MPMSG_BMAP_RPOST);

	/* Recreate the pthread structures */
	if (pthread_mutex_init(&mpmsg->mut, NULL) != 0) {
		VDI_LOG("Failed to initialize mutex");
		return VDI_RET_ERR_INTERNAL;
	}

	if (pthread_cond_init(&mpmsg->cond, NULL) != 0) {
		VDI_LOG("Failed to initialize condvar");
		return VDI_RET_ERR_INTERNAL;
	}

	/* If the comm is not initialized, block and make sure it
	 * does reinitialize. This prevents the polling thread from
	 * locking on an initialization.
	 */
	if (mpmsg->comm != NULL) {
		if (!VDI_COMM_ISINIT(mpmsg->comm) &&
		    VDI_FAILED(vdi_comm_enable(dev, mpmsg->comm, 1))) {
			VDI_LOG("Failed to reinitialize comms");
			return VDI_RET_ERR_INTERNAL;
		}
	}

	return VDI_RET_OK;
}

vdi_return_t
vdi_mpmsg_reinit_state(vdidev_t dev)
{
	uck_linklist_iter_t li;
	vdi_return_t ret;
	struct vdi_mpmsg *mpmsg;

	/* Re-initialize the mp_gnoassoc_mut mutex. */
	if (pthread_mutex_init(&dev->mp_gnoassoc_mut, NULL) != 0) {
		VDI_LOG("Failed to init dev->mp_gnoassoc_mut");
		return VDI_RET_ERR_ALLOC;
	}

	/* Re-initialize all MPMSG's in the active list. */
	UCK_LL_FOREACH_FWD(dev->mp_active, li) {
		mpmsg = (struct vdi_mpmsg *)uck_ll_iter_data(li);
		ret = vdi_mpmsg_reinit_mpmsg(dev, mpmsg);
		if (VDI_FAILED(ret)) {
			VDI_LOG("Failed to reinit MPMSG");
			return ret;
		}

#ifdef WITH_CHKPT
		/* XXX: reset avail? */
		mpmsg->avail = 6;
#endif
	}

	/* Re-initialize all MPMSG's in the queue list. */
	UCK_LL_FOREACH_FWD(dev->mp_queue, li) {
		mpmsg = (struct vdi_mpmsg *)uck_ll_iter_data(li);
		ret = vdi_mpmsg_reinit_mpmsg(dev, mpmsg);
		if (VDI_FAILED(ret)) {
			VDI_LOG("Failed to reinit MPMSG");
			return ret;
		}
	}

	/* Re-initialize all MPMSG's in the done list. */
	UCK_LL_FOREACH_FWD(dev->mp_done, li) {
		mpmsg = (struct vdi_mpmsg *)uck_ll_iter_data(li);
		ret = vdi_mpmsg_reinit_mpmsg(dev, mpmsg);
		if (VDI_FAILED(ret)) {
			VDI_LOG("Failed to reinit MPMSG");
			return ret;
		}
	}

	return VDI_RET_OK;
}

static void
vdi_mpmsg_deallocate(vdidev_t dev, struct vdi_mpmsg *mpmsg)
{

	/* check if we should free the buffer */
	if (mpmsg->mreq->flags & VDI_MSGREQ_FLAG_FREEBUF)
		free(mpmsg->mreq->buf);
	if (mpmsg->mreq->flags & VDI_MSGREQ_FLAG_NOCOMP)
		free(mpmsg->mreq);
	if (mpmsg->bmap != NULL)
		bitmap_destroy(mpmsg->bmap);
	pthread_cond_destroy(&mpmsg->cond);
	pthread_mutex_destroy(&mpmsg->mut);
	free(mpmsg->lparts);
	free(mpmsg->rparts);
	vdi_vbuf_release_vbuf(dev, dev->vzones, mpmsg);
}
