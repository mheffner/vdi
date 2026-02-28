/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdipba.c 4326 2005-08-19 21:44:42Z mheffner $");

#include <pthread.h>

#include "vdipriv.h"
#include "vdicomm.h"
#include "vdilock.h"
#include "vdilog.h"
#include "vdifc.h"
#include "vdismsg.h"
#include "vdismsgpak.h"
#include "vdimem.h"
#include "vdivbuf.h"
#include "vdiutil.h"
#include "vdichkpt.h"
#include "vdiconsts.h"
#include "vdipba.h"

/*
 * Internal prototypes
 */
static vdi_return_t vdi_pba_create_recv_buf(vdidev_t dev, comm_t comm,
    struct vdi_pba_region *pba, int nbufs, int bufsize,
    struct vdi_smsg_pak_msghdr *msg);
static vdi_return_t vdi_pba_build_recv_buffers(vdidev_t dev, comm_t comm,
    struct vdi_wr *wr);
static vdi_return_t vdi_pba_create_send_buf(vdidev_t dev, comm_t comm,
    struct vdi_pba_region *pba, struct vdi_smsg_pak_msghdr *msg);
static inline int vdi_pba_poll_recv(vdidev_t dev, comm_t comm,
    struct vdi_pba_region *pba, int block);
static struct vdi_wr *vdi_pba_build_sync_buf(vdidev_t dev, comm_t comm,
    struct vdi_pba_region *pba);
static void vdi_pba_uninit_send_pba(vdidev_t dev, struct vdi_pba_region *pba);
static void vdi_pba_uninit_recv_pba(vdidev_t dev, struct vdi_pba_region *pba);

vdi_return_t
vdi_pba_init_recv_buffers(vdidev_t dev, comm_t comm)
{
	struct vdi_wr *wr;
	vdi_return_t ret;

	wr = (struct vdi_wr *)VDI_VBUF_GET_VBUF(dev, dev->vzones,
	    sizeof(struct vdi_wr), NULL);
	if (wr == NULL)
		return VDI_RET_ERR_ALLOC;

	wr->pak.buflen = 0;	/* XXX */
	wr->pak.buf = VDI_VBUF_GET_WVBUF(dev, dev->wvzones, wr->pak.buflen,
	    &wr->pak.buflen, &wr->mrhnd);
	if (wr->pak.buf == NULL)
		return VDI_RET_ERR_ALLOC;
	wr->flags = (VDI_WR_FLAGS_SIGNALED | VDI_WR_FLAGS_SEND |
	    VDI_WR_FLAGS_SMSG);
	wr->comm = comm;
	wr->release = vdi_release_tempwr;
	wr->next = NULL;
	wr->pba = NULL;

	ret = vdi_pba_build_recv_buffers(dev, comm, wr);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Can not build receive buffer space");
		vdi_release_tempwr(dev, wr);
		return ret;
	}

	VDI_DEBUG("Sending hello init message on comm %d", comm->id);

	ret = vdi_post_send(dev, comm, wr, 1);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Can not post send of recv. init.");
		vdi_release_tempwr(dev, wr);
		return ret;
	}

	return VDI_RET_OK;
}

static vdi_return_t
vdi_pba_create_recv_buf(vdidev_t dev, comm_t comm, struct vdi_pba_region *pba,
    int nbufs, int bufsize, struct vdi_smsg_pak_msghdr *msg)
{
	struct vdi_smsg_pak_inithdr *init;
	int i;
	vdi_return_t ret;

	if (!(comm->flags & VDI_COMM_FLAG_REINIT)) {
		pba->recv.n = nbufs;
		pba->recv.size = bufsize;

		/* allocate buffer(s) */
		VDI_WIREBUF_CALL_ENTER();
		pba->recv.buf = malloc(pba->recv.n * pba->recv.size);
		VDI_WIREBUF_CALL_EXIT();
		if (pba->recv.buf == NULL) {
			VDI_LOG("malloc failed");
			return VDI_RET_ERR_ALLOC;
		}
		pba->recv.head = pba->recv.tail = 0;
		pba->recv.credits = 0;

		/* clear the receive buffer space */
		memset(pba->recv.buf, 0, pba->recv.n * pba->recv.size);
	}

	ret = vdi_reg_mem(dev, pba->recv.buf, pba->recv.n *
	    pba->recv.size, &pba->recv.mrhnd);
	if (VDI_FAILED(ret)) {
		VDI_LOG("memory registration failed");
		FREE_CLEAR(pba->recv.buf);
		return ret;
	}

	/* build initialization packet with buffer addresses */
	msg->type = VDI_SMSG_MSGTYPE_INIT;

	init = (struct vdi_smsg_pak_inithdr *)msg->data;
	init->barr_addr = (int64_t)(intptr_t)dev->barr;
	init->barr_rkey = dev->barrhnd.vhnd.rkey;
	init->nbufs = pba->recv.n;
	init->rkey = pba->recv.mrhnd.vhnd.rkey;

	/* individual buf size */
	init->bufsize = pba->recv.size;

	/* copy buffer addresses to packet */
	for (i = 0; i < pba->recv.n; i++)
		init->addrs[i] = (intptr_t)VDI_PBAREG_RECVBUF(pba, i);

	msg->size = sizeof(struct vdi_smsg_pak_inithdr) +
	    sizeof(int64_t) * pba->recv.n;

	return VDI_RET_OK;
}

static vdi_return_t
vdi_pba_build_recv_buffers(vdidev_t dev, comm_t comm, struct vdi_wr *wr)
{
	int size;
	struct vdi_smsg_pak_msghdr *msg;
	vdi_return_t ret;

	if (!(comm->flags & VDI_COMM_FLAG_REINIT)) {
		/* create the linklists for MPMSG communication */
		comm->pak_noassoc = uck_ll_create();
		if (comm->pak_noassoc == NULL) {
			VDI_LOG("Failed to create pak_noassoc linklist");
			return VDI_RET_ERR_ALLOC;
		}
		comm->mpmsg_noassoc = uck_ll_create();
		if (comm->mpmsg_noassoc == NULL) {
			VDI_LOG("Failed to create mpmsg_noassoc linklist");
			return VDI_RET_ERR_ALLOC;
		}
	}

	/*
	 * First create and initialize the data buffer.
	 */
	msg = VDI_SMSG_PAK2MSG(&wr->pak);
	ret = vdi_pba_create_recv_buf(dev, comm, &comm->pba_data,
	    CFG(VDI_SMSG_NBUFS), CFG(VDI_SMSG_BUFSIZE), msg);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to create data recv buffer");
		return ret;
	}

	size = msg->size;

	/*
	 * Second, create and initialize the control buffer.
	 */
	msg = VDI_SMSG_NEXTMSG(msg);
	ret = vdi_pba_create_recv_buf(dev, comm, &comm->pba_ctrl,
	    VDI_CNTL_NBUFS, VDI_CNTL_BUFSIZE, msg);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to create control recv buffer");
		return ret;
	}

	size += msg->size;
	wr->pak.buflen = sizeof(struct vdi_smsg_pak_msghdr) * 2 + size;

	comm->flags |= VDI_COMM_FLAG_RECV_INIT;
	if (VDI_COMM_ISINIT(comm))
		vdi_comm_mark_active(dev, comm);

	return VDI_RET_OK;
}

static vdi_return_t
vdi_pba_create_send_buf(vdidev_t dev, comm_t comm, struct vdi_pba_region *pba,
    struct vdi_smsg_pak_msghdr *msg)
{
	struct vdi_smsg_pak_inithdr *init;
	int i;
	vdi_return_t ret;

	init = (struct vdi_smsg_pak_inithdr *)msg->data;

	comm->barr_addr = init->barr_addr;
	comm->barr_rkey = init->barr_rkey;
	if (!(comm->flags & VDI_COMM_FLAG_REINIT)) {
		pba->send.n = init->nbufs;
		pba->send.size = init->bufsize;
		pba->send.head = 0;
		pba->send.credits = pba->send.n;
		pba->send.addrs = (int64_t *)
		    malloc(sizeof(int64_t) * pba->send.n);
		if (pba->send.addrs == NULL) {
			VDI_LOG("malloc failed");
			return VDI_RET_ERR_ALLOC;
		}
		VDI_WIREBUF_CALL_ENTER();
		pba->send.buf = malloc(pba->send.n * pba->send.size);
		VDI_WIREBUF_CALL_EXIT();
		if (pba->send.buf == NULL) {
			VDI_LOG("malloc failed");
			free(pba->send.addrs);
			return VDI_RET_ERR_ALLOC;
		}
	}

	pba->send.rkey = init->rkey;
	for (i = 0; i < pba->send.n; i++)
		pba->send.addrs[i] = init->addrs[i];

	if (!(comm->flags & VDI_COMM_FLAG_REINIT)) {
		/* pre-initialize send request */
		memset(&pba->send.sr, 0, sizeof(pba->send.sr));
		pba->send.sr.opcode = VAPI_RDMA_WRITE;
		pba->send.sr.comp_type = VAPI_UNSIGNALED;
		pba->send.sr.set_se = FALSE;
		pba->send.sr.sg_lst_p = &pba->send.sglst;
		pba->send.sr.sg_lst_len = 1;

		/* clear send buffer space */
		memset(pba->send.buf, 0, pba->send.n * pba->send.size);

		/* clear scatter/gather list */
		memset(&pba->send.sglst, 0, sizeof(pba->send.sglst));
	}

	pba->send.sr.r_key = pba->send.rkey;

	ret = vdi_reg_mem(dev, pba->send.buf, pba->send.n *
	    pba->send.size, &pba->send.mrhnd);
	if (VDI_FAILED(ret)) {
		free(pba->send.buf);
		free(pba->send.addrs);
		return ret;
	}

	pba->send.sglst.lkey = pba->send.mrhnd.vhnd.lkey;

	if (!(comm->flags & VDI_COMM_FLAG_REINIT)) {
		/* pre-initialize a work request */
		pba->send.fastwr.comm = comm;
		pba->send.fastwr.flags =
		    (VDI_WR_FLAGS_RDMA | VDI_WR_FLAGS_SEND |
			VDI_WR_FLAGS_SMSG | VDI_WR_FLAGS_PERSIST);
		pba->send.fastwr.mpmsg = NULL;
		pba->send.fastwr.pba = pba;
		pba->send.fastwr.next = NULL;
	}

	pba->send.fastwr.rkey = pba->send.rkey;
	pba->send.fastwr.mrhnd = pba->send.mrhnd;

	return VDI_RET_OK;
}

vdi_return_t
vdi_pba_build_send_buffers(vdidev_t dev, comm_t comm,
    struct vdi_smsg_pak_msghdr *msg)
{
	vdi_return_t ret;

	if (!(comm->flags & VDI_COMM_FLAG_REINIT)) {
		/* create async sends list */
		comm->async_sends = uck_ll_create();
		if (comm->async_sends == NULL) {
			VDI_LOG("Failed to create async sends list");
			return VDI_RET_ERR_ALLOC;
		}
	}

	comm->nfastposts = 0;

	ret = vdi_pba_create_send_buf(dev, comm, &comm->pba_data, msg);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Can't create data send buffer");
		return ret;
	}

	msg = VDI_SMSG_NEXTMSG(msg);
	ret = vdi_pba_create_send_buf(dev, comm, &comm->pba_ctrl, msg);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Can't create control send buffer");
		return ret;
	}
	comm->flags |= VDI_COMM_FLAG_SEND_INIT;

	if (VDI_COMM_ISINIT(comm))
		vdi_comm_mark_active(dev, comm);
	return VDI_RET_OK;
}

static struct vdi_wr *
vdi_pba_build_sync_buf(vdidev_t dev, comm_t comm, struct vdi_pba_region *pba)
{
	struct vdi_wr *wr;

	wr = (struct vdi_wr *)VDI_VBUF_GET_VBUF(dev, dev->vzones,
	    sizeof(struct vdi_wr), NULL);
	if (wr == NULL)
		return NULL;

	wr->pak.buflen = pba->send.n * pba->send.size;
	wr->pak.buf = pba->send.buf;
	wr->raddr = pba->send.addrs[0];
	wr->rkey = pba->send.rkey;
	wr->mrhnd = pba->send.mrhnd;
	wr->flags = (VDI_WR_FLAGS_SIGNALED | VDI_WR_FLAGS_SEND |
	    VDI_WR_FLAGS_RDMA);
	wr->comm = comm;
	wr->release = vdi_release_tempwr_nowvbuf;
	wr->next = NULL;
	wr->pba = NULL;

	return wr;
}

vdi_return_t
vdi_pba_sync_buffers(vdidev_t dev, comm_t comm)
{
	struct vdi_wr *wr;
	struct vdi_pba_region *pba;
	vdi_return_t ret;

	pba = &comm->pba_data;
	wr = vdi_pba_build_sync_buf(dev, comm, pba);
	if (wr == NULL) {
		VDI_LOG("Can't build sync buf");
		return VDI_RET_ERR_INTERNAL;
	}

	pba = &comm->pba_ctrl;
	wr->next = vdi_pba_build_sync_buf(dev, comm, pba);
	if (wr->next == NULL) {
		VDI_LOG("Can't build sync buf");
		return VDI_RET_ERR_INTERNAL;
	}

	ret = vdi_post_send(dev, comm, wr, 2);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Can't post send of sync buffers");
		return ret;
	}

	return VDI_RET_OK;
}

vdi_return_t
vdi_pba_get_send_wr(vdidev_t dev, comm_t comm, struct vdi_pba_region *pba,
    struct vdi_wr *wr, int block)
{
	vdi_return_t ret;

	if (!VDI_COMM_ISINIT(comm) &&
	    VDI_FAILED(vdi_comm_enable(dev, comm, TRUE)))
		return VDI_RET_ERR_INTERNAL;

	/* block until there are enough credits */
	if (pba->send.credits == 0) {
		ret = vdi_pba_reap_credits(dev, comm, pba, block);
		if (VDI_FAILED(ret))
			return ret;
	}

	wr->comm = comm;
	wr->flags = (VDI_WR_FLAGS_RDMA|VDI_WR_FLAGS_SEND|VDI_WR_FLAGS_SMSG);
	wr->rkey = pba->send.rkey;
	wr->mrhnd = pba->send.mrhnd;
	wr->next = NULL;
	wr->mpmsg = NULL;
	wr->pba = pba;
	wr->release = NULL;
	wr->raddr = pba->send.addrs[pba->send.head];
	wr->pak.buf = VDI_PBAREG_SENDBUF(pba, pba->send.head);
	wr->pak.buflen = pba->send.size - VDI_SMSG_PAK_FRAMEHDR_SIZE;

	pba->send.head = MODINCR_POW2(pba->send.head, pba->send.n);
	pba->send.credits--;

	return VDI_RET_OK;
}

vdi_return_t
vdi_pba_get_send_wr_fast(vdidev_t dev, comm_t comm, struct vdi_pba_region *pba,
    int block)
{
	vdi_return_t ret;

	if (!VDI_COMM_ISINIT(comm) &&
	    VDI_FAILED(vdi_comm_enable(dev, comm, TRUE)))
		return VDI_RET_ERR_INTERNAL;

	if (pba->send.credits == 0) {
		ret = vdi_pba_reap_credits(dev, comm, pba, block);
		if (VDI_FAILED(ret))
			return ret;
	}

	pba->send.fastwr.raddr = pba->send.addrs[pba->send.head];
	pba->send.fastwr.pak.buf = VDI_PBAREG_SENDBUF(pba, pba->send.head);
	pba->send.fastwr.pak.buflen = pba->send.size -
	    VDI_SMSG_PAK_FRAMEHDR_SIZE;

	pba->send.head = MODINCR_POW2(pba->send.head, pba->send.n);
	pba->send.credits--;

	return VDI_RET_OK;
}

vdi_return_t
vdi_pba_find_recv_buffer(vdidev_t dev, comm_t comm, recv_cmpbuf cmprbuf,
    void *data, struct vdi_pba_recv_buffer *buf, struct vdi_pba_region *pba,
    int block)
{
	struct vdi_smsg_pak_frhdr *fr;
	int i;

	if (!VDI_COMM_ISINIT(comm) &&
	    VDI_FAILED(vdi_comm_enable(dev, comm, TRUE)))
		return VDI_RET_ERR_INTERNAL;

	for (i = pba->recv.tail;; i = MODINCR_POW2(i, pba->recv.n)) {
		/* If we hit the head pointer, then we must block
		 * until more messages arrive.
		 */
		if (i == pba->recv.head) {
			if (block)
				vdi_pba_poll_recv(dev, comm, pba, 1);
			else if (!vdi_pba_poll_recv(dev, comm, pba, 0))
				break;
		}

		fr = VDI_SMSG_BUF2FRAME(VDI_PBAREG_RECVBUF(pba, i));

		/* update flow control credits */
		VDI_SMSG_FC_UPDATE_CREDITS(pba, fr->credits);

		/* Skip zero length messages */
		if (fr->size == 0) {
			VDI_SMSG_PAK_FRHDR_CLEAR_FLAG(fr, FRHDR_FLAG_RECV_USED);
			fr->hflag = 0;
			/* Advance the tail if this is the tail message */
			if (i == pba->recv.tail) {
				VDI_DEBUG("GOT a FC packet (%d)", i);
				pba->recv.tail = MODINCR_POW2(pba->recv.tail,
				    pba->recv.n);
				pba->recv.credits++;
			}
			continue;
		}

		/* If this is a valid message, search for the message type
		 * and return the buffer if it matches.
		 */
		if (VDI_SMSG_PAK_FRHDR_ISSET_FLAG(fr, FRHDR_FLAG_RECV_USED)) {
			if (cmprbuf(dev, comm, fr, data)) {
				buf->fr = fr;
				buf->_idx = i;
				buf->comm = comm;
				return VDI_RET_OK;
			}
		}
	}

	return VDI_RET_ERR_BUSY;
}

vdi_return_t
vdi_pba_release_recv_buffer(vdidev_t dev, comm_t comm,
    struct vdi_pba_recv_buffer *buf, struct vdi_pba_region *pba)
{
	struct vdi_smsg_pak_frhdr *fr;
	vdi_return_t ret;

	fr = (struct vdi_smsg_pak_frhdr *)VDI_PBAREG_RECVBUF(pba, buf->_idx);

	if (!VDI_SMSG_PAK_FRHDR_ISSET_FLAG(fr, FRHDR_FLAG_RECV_USED)) {
		VDI_LOG("Releasing buffer that was already released");
		return VDI_RET_ERR_INTERNAL;
	}

	VDI_SMSG_PAK_FRHDR_CLEAR_FLAG(fr, FRHDR_FLAG_RECV_USED);
	fr->hflag = 0;

	while (!VDI_SMSG_PAK_FRHDR_ISSET_FLAG(
	    VDI_SMSG_BUF2FRAME(VDI_PBAREG_RECVBUF(pba, pba->recv.tail)),
	    FRHDR_FLAG_RECV_USED)) {
		pba->recv.tail = MODINCR_POW2(pba->recv.tail,
		    pba->recv.n);
		pba->recv.credits++;
		if (pba->recv.tail == pba->recv.head)
			break;
	}

	/* XXX: Implement a simple flow control policy. If we receive
	 * half or more of our receive buffer without sending an
	 * update, send a zero-length packet so that the sender can
	 * update their credits.
	 *
	 * Unfortunately, if there is heavy sender activity, this
	 * technique essentially becomes stop-n-wait process with a
	 * window size of nbufs_recv/2.
	 */

	/*
	 * This should use VDI_PBA_CANSEND(), but a flow control packet
	 * can use the last available slot.
	 */
	if (VDI_SMSG_FC_GET_CREDITS(pba) >= (pba->recv.n >> 1) &&
	    pba->send.credits > 0) {
		ret = vdi_send_fc_update(dev, comm, pba);
		if (VDI_FAILED(ret))
			return ret;
	}

	return VDI_RET_OK;
}

static inline int
vdi_pba_poll_recv(vdidev_t dev, comm_t comm __argunused,
    struct vdi_pba_region *pba, int block)
{
	struct vdi_smsg_pak_frhdr *fr;

	fr = VDI_SMSG_BUF2FRAME(VDI_PBAREG_RECVBUF(pba, pba->recv.head));

	if (block) {
		/* block until a message arrives */
		while (!vdi_pba_validate_recv_buffer(fr) &&
		    MODINCR_POW2(pba->recv.head, pba->recv.n) !=
		    pba->recv.tail) {
#ifdef WITH_CHKPT
			DV_UNLOCK();
			DV_LOCK();
#else
			;
#endif
		}

		VDI_SMSG_PAK_FRHDR_SET_FLAG(fr, FRHDR_FLAG_RECV_USED);
		pba->recv.head = MODINCR_POW2(pba->recv.head, pba->recv.n);
		return 1;
	} else if (vdi_pba_validate_recv_buffer(fr) &&
		MODINCR_POW2(pba->recv.head, pba->recv.n) != pba->recv.tail) {
		VDI_SMSG_PAK_FRHDR_SET_FLAG(fr, FRHDR_FLAG_RECV_USED);
		pba->recv.head = MODINCR_POW2(pba->recv.head, pba->recv.n);
		return 1;
	} else
		return 0;
}

vdi_return_t
vdi_pba_reap_credits(vdidev_t dev, comm_t comm, struct vdi_pba_region *pba,
    int block)
{
	int i, loop;
	volatile struct vdi_smsg_pak_frhdr *fr;
	vdi_return_t ret;

	ret = VDI_RET_ERR_BUSY;
	loop = 0;
	i = pba->recv.tail;
	while (1) {
		for (; i != pba->recv.head; i = MODINCR_POW2(i, pba->recv.n)) {
			fr = VDI_SMSG_BUF2FRAME(VDI_PBAREG_RECVBUF(pba, i));
			if (fr->credits > 0) {
				ret = VDI_RET_OK;
				VDI_SMSG_FC_UPDATE_CREDITS(pba, fr->credits);
				if (fr->size == 0) {
					VDI_SMSG_PAK_FRHDR_CLEAR_FLAG(fr,
					    FRHDR_FLAG_RECV_USED);
					fr->hflag = 0;
					if (i == pba->recv.tail) {
						pba->recv.tail =
						    MODINCR_POW2(pba->recv.tail,
							pba->recv.n);
						pba->recv.credits++;
					}
				}
				break;
			}
		}
		if (!block && loop)
			break;
		if (pba->send.credits > 0)
			break;
		if (pba->send.credits == 0 && i == pba->recv.head)
			vdi_pba_poll_recv(dev, comm, pba, block);
		loop = 1;

		DV_UNLOCK();
		DV_LOCK();
	}

	return ret;
}

static void
vdi_pba_uninit_send_pba(vdidev_t dev, struct vdi_pba_region *pba)
{
	vdi_return_t ret;

	ret = vdi_dereg_mem(dev, &pba->send.mrhnd);
	if (VDI_FAILED(ret))
		VDI_LOG("Failed to deregister comm send buffer");

	free(pba->send.buf);
	free(pba->send.addrs);
}

static void
vdi_pba_uninit_recv_pba(vdidev_t dev, struct vdi_pba_region *pba)
{
	vdi_return_t ret;

	ret = vdi_dereg_mem(dev, &pba->recv.mrhnd);
	if (VDI_FAILED(ret))
		VDI_LOG("Failed to deregister comm recv buffer");

	free(pba->recv.buf);
}

vdi_return_t
vdi_pba_uninit_comm(vdidev_t dev, comm_t comm)
{

	MUTEX_LOCK(comm->mut);

	if (comm->flags & VDI_COMM_FLAG_SEND_INIT) {
		vdi_pba_uninit_send_pba(dev, &comm->pba_data);
		vdi_pba_uninit_send_pba(dev, &comm->pba_ctrl);

#ifdef WITH_PROFILE
		if (comm->async_sends->len > 0)
			VDI_PROFILE("Comm[%d] async_sends->len: %d",
			    comm->id, comm->async_sends->len);
#endif
		uck_ll_free(comm->async_sends);

		comm->flags &= ~VDI_COMM_FLAG_SEND_INIT;
	}

	if (comm->flags & VDI_COMM_FLAG_RECV_INIT) {
		vdi_pba_uninit_recv_pba(dev, &comm->pba_data);
		vdi_pba_uninit_recv_pba(dev, &comm->pba_ctrl);

#ifdef WITH_PROFILE
		if (comm->pak_noassoc->len > 0)
			VDI_PROFILE("Comm[%d] pak_noassoc->len: %d",
			    comm->id, comm->pak_noassoc->len);
		if (comm->mpmsg_noassoc->len > 0)
			VDI_PROFILE("Comm[%d] mpmsg_noassoc->len: %d",
			    comm->id, comm->mpmsg_noassoc->len);
#endif

		uck_ll_free(comm->pak_noassoc);
		uck_ll_free(comm->mpmsg_noassoc);

		comm->flags &= ~VDI_COMM_FLAG_RECV_INIT;
	}

	MUTEX_UNLOCK(comm->mut);

	return VDI_RET_OK;
}
