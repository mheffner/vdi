/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdimsg.c 4380 2005-08-25 22:40:55Z mheffner $");

/* VDI message transfer routines */

#include <sched.h>

#include "vdi.h"
#include "vdipriv.h"
#include "vdicomm.h"
#include "vdilog.h"
#include "vdismsgpak.h"
#include "vdismsg.h"
#include "vdimpmsg.h"
#include "vdichkpt.h"
#include "vdiconsts.h"

/*
 * Sanity checks.
 */
#define VDI_SANITY_DEV(d)						\
	((d) != NULL)

#define VDI_SANITY_COMM(d, dir, c)					\
	(((c) >= 0 && (c) < (d)->ncomms) ||				\
	    ((c) == VDI_COMM_ANY && (dir) == VDI_DIR_RECV))

#define VDI_SANITY_MSG(buf, len)					\
	(((buf) != NULL && (len) > 0) || (len) == 0)

#define VDI_SANITY_TAG(t)						\
	((t) >= 0 || (t) == VDI_TAG_ANY)



static inline vdi_return_t
vdi_sendrecv(vdidev_t dev, commid_t commid, void *data, int64_t len,
    vdi_dir_t dir, tag_t tag, vdi_status_t *status)
{
	vdi_return_t ret;
	struct vdi_msg_request *mreq;

	if (!VDI_SANITY_DEV(dev) || !VDI_SANITY_COMM(dev, dir, commid) ||
	    !VDI_SANITY_MSG(data, len) || !VDI_SANITY_TAG(tag)) {
		VDI_DEBUG("Sanity: dev: %d, comm: %d, msg: %d, tag: %d",
		    VDI_SANITY_DEV(dev), VDI_SANITY_COMM(dev, dir, commid),
		    VDI_SANITY_MSG(data, len), VDI_SANITY_TAG(tag));
		return VDI_RET_ERR_INVALID;
	}

	/* Allocate and initialize a message request. */
	mreq = (struct vdi_msg_request *)
	    malloc(sizeof(struct vdi_msg_request));
	if (mreq == NULL)
		return VDI_RET_ERR_ALLOC;

	VDI_INIT_MSGREQ(mreq, VDI_MSGREQ_UNKNOWN, 0, data, len, dir, tag,
	    commid, status);

	DV_LOCK();

	if (mreq->len <= (CFG(VDI_SMSG_BUFSIZE) - VDI_SMSG_PAK_FRAMEHDR_SIZE -
	    sizeof(struct vdi_smsg_pak_msghdr))) {
		mreq->type = VDI_MSGREQ_SMSG;
		if (mreq->dir == VDI_DIR_SEND)
			ret = vdi_smsg_send(dev, mreq);
		else
			ret = vdi_smsg_recv(dev, mreq);
		free(mreq);
	} else {
		mreq->type = VDI_MSGREQ_MPMSG;
		ret = vdi_mpmsg_sendrecv(dev, mreq);
	}

	DV_UNLOCK();
	return ret;
}

vdi_return_t
vdi_send(vdidev_t dev, commid_t commid, void *data, int64_t len, tag_t tag)
{

	return vdi_sendrecv(dev, commid, data, len, VDI_DIR_SEND, tag, NULL);
}

vdi_return_t
vdi_recv(vdidev_t dev, commid_t commid, void *data, int64_t len, tag_t tag,
    vdi_status_t *status)
{

	return vdi_sendrecv(dev, commid, data, len, VDI_DIR_RECV, tag,
	    status);
}

static vdi_return_t
vdi_async_sendrecv(vdidev_t dev, commid_t commid, void *data, int64_t len,
    void **hnd, vdi_dir_t dir, tag_t tag, vdi_status_t *status)
{
	struct vdi_msg_request *mreq;
	vdi_return_t ret;

	if (!VDI_SANITY_DEV(dev) || !VDI_SANITY_COMM(dev, dir, commid) ||
	    !VDI_SANITY_MSG(data, len) || !VDI_SANITY_TAG(tag)) {
		VDI_DEBUG("Sanity: dev: %d, comm: %d, msg: %d, tag: %d",
		    VDI_SANITY_DEV(dev), VDI_SANITY_COMM(dev, dir, commid),
		    VDI_SANITY_MSG(data, len), VDI_SANITY_TAG(tag));
		return VDI_RET_ERR_INVALID;
	}

	/* Allocate and initialize a message request. */
	mreq = (struct vdi_msg_request *)
	    malloc(sizeof(struct vdi_msg_request));
	if (mreq == NULL)
		return VDI_RET_ERR_ALLOC;

	VDI_INIT_MSGREQ(mreq, VDI_MSGREQ_UNKNOWN, 1, data, len, dir,
	    tag, commid, status);

	/* Return a handle to this request. */
	*hnd = mreq;

	DV_LOCK();

	if (mreq->len <= (CFG(VDI_SMSG_BUFSIZE) - VDI_SMSG_PAK_FRAMEHDR_SIZE -
	    sizeof(struct vdi_smsg_pak_msghdr))) {
		mreq->type = VDI_MSGREQ_SMSG;
		if (mreq->dir == VDI_DIR_SEND)
			ret = vdi_smsg_send(dev, mreq);
		else
			ret = vdi_smsg_recv(dev, mreq);

		DV_UNLOCK();
		if (VDI_SUCCESS(ret) || ret == VDI_RET_ERR_BUSY)
			return VDI_RET_OK;
		else
			return ret;
	} else {
		mreq->type = VDI_MSGREQ_MPMSG;
		ret = vdi_mpmsg_sendrecv(dev, mreq);

		DV_UNLOCK();
		return ret;
	}
}

vdi_return_t
vdi_async_send(vdidev_t dev, commid_t commid, void *data, int64_t len,
    tag_t tag, void **hnd)
{

	return vdi_async_sendrecv(dev, commid, data, len, hnd, VDI_DIR_SEND,
	    tag, NULL);
}

vdi_return_t
vdi_async_recv(vdidev_t dev, commid_t commid, void *data, int64_t len,
    tag_t tag, vdi_status_t *status, void **hnd)
{

	return vdi_async_sendrecv(dev, commid, data, len, hnd, VDI_DIR_RECV,
	    tag, status);
}

vdi_return_t
vdi_async_poll(vdidev_t dev, void *hnd)
{
	struct vdi_msg_request *mreq;
	vdi_return_t ret;

	if (!VDI_SANITY_DEV(dev)) {
		VDI_DEBUG("Sanity: dev: %d", VDI_SANITY_DEV(dev));
		return VDI_RET_ERR_INVALID;
	}

	mreq = (struct vdi_msg_request *)hnd;

	if (mreq->complete) {
		if (!(mreq->flags & VDI_MSGREQ_FLAG_DISSOC))
			free(mreq);
		return VDI_RET_DONE;
	}

	DV_LOCK();

	if (mreq->type == VDI_MSGREQ_MPMSG) {
		/* MPMSG will free the msg request itself. */
		ret = vdi_mpmsg_poll(dev, (struct vdi_mpmsg *)mreq->hnd);
		DV_UNLOCK();
		return ret;
	} else {
		if (mreq->dir == VDI_DIR_SEND &&
		    VDI_COMM_ISINIT(VDI_COMM(dev, mreq->commid)))
			vdi_smsg_send_poll(dev, VDI_COMM(dev, mreq->commid), 0);
		else if (mreq->dir == VDI_DIR_RECV)
			vdi_smsg_recv_poll(dev, mreq);

		DV_UNLOCK();

		if (mreq->complete) {
			free(mreq);
			return VDI_RET_DONE;
		} else
			return VDI_RET_ERR_BUSY;
	}
}

vdi_return_t
vdi_async_wait(vdidev_t dev, void *hnd)
{
	struct vdi_msg_request *mreq;
	vdi_return_t ret;

	if (!VDI_SANITY_DEV(dev)) {
		VDI_DEBUG("Sanity: dev: %d", VDI_SANITY_DEV(dev));
		return VDI_RET_ERR_INVALID;
	}

	mreq = (struct vdi_msg_request *)hnd;

	if (mreq->complete) {
		if (!(mreq->flags & VDI_MSGREQ_FLAG_DISSOC))
			free(mreq);
		return VDI_RET_DONE;
	}

	DV_LOCK();

	if (mreq->type == VDI_MSGREQ_MPMSG) {
		/* MPMSG will free the msg request itself. */
		ret = vdi_mpmsg_wait(dev, (struct vdi_mpmsg *)mreq->hnd);
		DV_UNLOCK();
		return ret;
	} else {
		if (mreq->dir == VDI_DIR_SEND &&
		    VDI_COMM_ISINIT(VDI_COMM(dev, mreq->commid)))
			vdi_smsg_send_poll(dev, VDI_COMM(dev, mreq->commid), 1);
		else if (mreq->dir == VDI_DIR_RECV) {
			mreq->async = 0;	/* We are now blocking. */
			vdi_smsg_recv_poll(dev, mreq);
		}

		DV_LOCK();
		if (mreq->complete) {
			free(mreq);
			return VDI_RET_DONE;
		} else
			return VDI_RET_ERR_BUSY;
	}
}

/* Disassociate an asynchronous transfer from the sending API. The
 * degree of disassociation can be specified with the options flag.
 *
 * The following options can be OR'd togeter:
 *
 *		FREEBUF		Free the user buffer when transfer is
 *				completed and return TRUE for any completion.
 *				This would really only make sense for a sender
 *				that used a duplicated buffer.
 *
 *		NOCOMP		No completion requested. The user will
 *				never call complete on this request,
 *				therefore we can free the request structure
 *				as soon as it finishes. Calling complete on
 *				this request is undefined.
 */
void
vdi_async_disassociate(vdidev_t dev, void *hnd, int options)
{
	struct vdi_msg_request *mreq;

	if (!VDI_SANITY_DEV(dev)) {
		VDI_DEBUG("Sanity: dev: %d", VDI_SANITY_DEV(dev));
		return;
	}

	mreq = (struct vdi_msg_request *)hnd;
	mreq->flags |= options;
	if (mreq->type == VDI_MSGREQ_SMSG) {
		/*
		 * If this is a short message transfer and it has already
		 * completed AND:
		 *	if FREEBUF set ==> free BUFFER
		 *	if NOCOMP set  ==> free message request
		 */
		if (mreq->complete) {
			if (options & VDI_MSGREQ_FLAG_FREEBUF)
				free(mreq->buf);
			if (options & VDI_MSGREQ_FLAG_NOCOMP)
				free(mreq);
			return;
		}
	} else {
		/*
		 * For a MPMSG, we only need to flag it complete...this will
		 * wake up the polling thread if it's sleeping.
		 */

		/* must mark complete with mpmsg. */
		vdi_mpmsg_mark_complete(dev, (struct vdi_mpmsg *)mreq->hnd);
	}

	/* mark complete so wait/poll operation return complete. */
	if (!(options & VDI_MSGREQ_FLAG_NOCOMP)) {
		mreq->flags |= VDI_MSGREQ_FLAG_DISSOC;
		mreq->complete = 1;
	}
}

vdi_return_t
vdi_async_cancel(vdidev_t dev, void *hnd)
{
	struct vdi_msg_request *mreq;

	if (!VDI_SANITY_DEV(dev)) {
		VDI_DEBUG("Sanity: dev: %d", VDI_SANITY_DEV(dev));
		return VDI_RET_ERR_INVALID;
	}

	mreq = (struct vdi_msg_request *)hnd;
	if (mreq->type == VDI_MSGREQ_MPMSG)
		vdi_mpmsg_mark_canceled((struct vdi_mpmsg *)mreq->hnd);
	else
		vdi_smsg_cancel(dev, mreq);

	/* Always return OK? */
	return VDI_RET_OK;
}

vdi_return_t
vdi_probe(vdidev_t dev, vdi_status_t *status, commid_t commid, tag_t tag,
    int block)
{
	vdi_return_t ret;
	struct vdi_msg_request mreq;

	if (!VDI_SANITY_DEV(dev) || !VDI_SANITY_TAG(tag)) {
		VDI_DEBUG("Sanity: dev: %d, tag: %d", VDI_SANITY_DEV(dev),
		    VDI_SANITY_TAG(tag));
		return VDI_RET_ERR_INVALID;
	}

	VDI_INIT_MSGREQ(&mreq, VDI_MSGREQ_UNKNOWN, TRUE, NULL, 0,
	    VDI_DIR_RECV, tag, commid, status);

	ret = VDI_RET_ERR_BUSY;
	do {
		DV_LOCK();

		/* Check in short message queue. */
		ret = vdi_smsg_probe(dev, &mreq);
		if (VDI_SUCCESS(ret)) {
			DV_UNLOCK();
			return ret;
		}

		/* Check in large message queue. */
		ret = vdi_mpmsg_probe(dev, &mreq);
		if (VDI_SUCCESS(ret)) {
			DV_UNLOCK();
			return ret;
		}

		DV_UNLOCK();

		if (block)
			LOOP_WAIT();
	} while (block);

	return ret;
}

