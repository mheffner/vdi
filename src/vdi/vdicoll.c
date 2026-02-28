/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdicoll.c 3671 2005-07-05 22:25:43Z mheffner $");

/* VDI collective routines. */

#include "vdipriv.h"
#include "vdicomm.h"
#include "vdilog.h"
#include "vdismsg.h"

#define LEFT_CHILD(c)	(2 * ((c)->id) + 1)
#define RIGHT_CHILD(c)	(2 * ((c)->id) + 2)
#define PARENT(c)	((((c)->id) - 1) / 2)

#define HAS_LEFT_CHILD(c, np)	(LEFT_CHILD(c) < np)
#define HAS_RIGHT_CHILD(c, np)	(RIGHT_CHILD(c) < np)
#define HAS_PARENT(c)		((((c)->id) - 1) >= 0)

/* Represent a collective set of nodes. */
struct vdi_collset {
	comm_t		 me;

	int		 ncomms;
	comm_t		 g_comms[];
};

static void	vdi_coll_init_barr_wr(vdidev_t dev, comm_t comm,
		    struct vdi_wr *wr);


/*
 * Perform a out-of-band based barrier operation.
 *
 * This operation is done using the Infiniband Fetch&Add operation so
 * that it does not block when the normal message queues are full, for
 * barrier message transfer.
 *
 * In order to perform the barrier operation as efficiently as
 * possible there are two situations that should be avoided in any
 * design:
 *
 *	1) Flooding of a single host with barrier messages...this can cause
 * 	   delays when all the nodes in a single process group send their
 *	   barrier messages to a single host (normally rank zero).
 *
 *	2) The requirement for a single host to respond to all the
 *	   nodes in the process group via direct point-to-point
 *	   communication. This effectively ensures an O(n) response time
 *	   from that single host.
 *
 * Therefore, our design constructs a binary-tree representation of
 * the nodes in the process group and propagates a barrier command
 * up-and-back-down the tree. Starting at the bottom of the tree, the
 * leaf nodes send a Fetch&Add operation of "one" (ie., increment) up
 * to their parent. The parents block until their barrier value has
 * been incremented by the number of child nodes they have. Once they
 * have received barrier responses from their child nodes, they
 * themselves propagate the response up the tree towards the root.
 *
 * Once the root node (rank 0) has received the barrier response it
 * sends back the barrier "echo" response down the tree. As each node
 * receives the echo it sends it on to its child nodes and returns
 * from the barrier. Nodes exit the barrier operation once they've
 * received the "echo" response and propagated it down to their child
 * nodes.
 *
 * This operation requires 2 * log2 N steps.
 */
vdi_return_t
vdi_coll_barrier(vdidev_t dev, vdicollset_t collset)
{
	int nkids;
	struct vdi_wr wr;
	comm_t lchild, rchild, parent;

	/* If size is < 2, this is easy. */
	if ((collset == NULL && dev->ncomms < 2) ||
	    (collset != NULL && collset->ncomms < 2))
		return VDI_RET_OK;

	/*
	 * Calculate the number of kids this node has.
	 */
	nkids = 0;
	lchild = rchild = parent = NULL;
	if (collset == NULL) {
		/* global == local */
		if (HAS_LEFT_CHILD(dev->me, dev->ncomms)) {
			nkids++;
			lchild = VDI_COMM(dev, LEFT_CHILD(dev->me));
		}

		if (HAS_RIGHT_CHILD(dev->me, dev->ncomms)) {
			nkids++;
			rchild = VDI_COMM(dev, RIGHT_CHILD(dev->me));
		}

		if (HAS_PARENT(dev->me))
			parent = VDI_COMM(dev, PARENT(dev->me));
	} else {
		/* global == collset->g_comms[local] */
		if (HAS_LEFT_CHILD(collset->me, collset->ncomms)) {
			nkids++;
			lchild = collset->g_comms[LEFT_CHILD(collset->me)];
		}

		if (HAS_RIGHT_CHILD(collset->me, collset->ncomms)) {
			nkids++;
			rchild = collset->g_comms[RIGHT_CHILD(collset->me)];
		}

		if (HAS_PARENT(collset->me))
			parent = collset->g_comms[PARENT(collset->me)];
	}


	/*
	 * Initialize all comms that the barrier op. needs that aren't already.
	 */
	if (lchild != NULL && !VDI_COMM_ISINIT(lchild) &&
	    VDI_FAILED(vdi_comm_enable(dev, lchild, 1))) {
		VDI_LOG("Can't initialize left child comm");
		return VDI_RET_ERR_INTERNAL;
	}

	if (rchild != NULL && !VDI_COMM_ISINIT(rchild) &&
	    VDI_FAILED(vdi_comm_enable(dev, rchild, 1))) {
		VDI_LOG("Can't initialize right child comm");
		return VDI_RET_ERR_INTERNAL;
	}

	if (parent != NULL && !VDI_COMM_ISINIT(parent) &&
	    VDI_FAILED(vdi_comm_enable(dev, parent, 1))) {
		VDI_LOG("Can't initialize parent comm");
		return VDI_RET_ERR_INTERNAL;
	}

	/*
	 * Wait for barrier message from children...this will only block
	 * if there are actually children.
	 */
	while (dev->barrsave + nkids > *(volatile uint64_t *)dev->barr)
		/* progress any xfers */
		vdi_smsg_make_progress(dev);

	/*
	 * Now save our current barrier before preceding.
	 */
	dev->barrsave = *dev->barr;

	/*
	 * Generate a Fetch and Add instruction to our parent. Then wait
	 * for a response from our parent.
	 */
	if (parent != NULL) {
		vdi_coll_init_barr_wr(dev, parent, &wr);

		if (VDI_FAILED(vdi_post_send(dev, parent, &wr, 1))) {
			VDI_LOG("Failed to post Fetch&Add to parent");
			return VDI_RET_ERR_INTERNAL;
		}

		while (dev->barrsave == *(volatile uint64_t *)dev->barr)
			/* progress any xfers */
			vdi_smsg_make_progress(dev);

		/* Save new barrier. */
		dev->barrsave = *dev->barr;
	}

	/*
	 * Pass the barrier "echo" back down the tree to the children.
	 */
	if (lchild != NULL) {
		vdi_coll_init_barr_wr(dev, lchild, &wr);

		if (VDI_FAILED(vdi_post_send(dev, lchild, &wr, 1))) {
			VDI_LOG("Failed to post Fetch&Add to left child");
			return VDI_RET_ERR_INTERNAL;
		}
	}

	/* Send to the right if we have a right child. */
	if (rchild != NULL) {
		vdi_coll_init_barr_wr(dev, rchild, &wr);

		if (VDI_FAILED(vdi_post_send(dev, rchild, &wr, 1))) {
			VDI_LOG("Failed to post Fetch&Add to right child");
			return VDI_RET_ERR_INTERNAL;
		}
	}

	return VDI_RET_OK;
}

static void
vdi_coll_init_barr_wr(vdidev_t dev, comm_t comm, struct vdi_wr *wr)
{

	wr->comm = comm;
	wr->flags = (VDI_WR_FLAGS_RDMA | VDI_WR_FLAGS_FETCHADD |
	    VDI_WR_FLAGS_FENCE | VDI_WR_FLAGS_PERSIST);
	wr->raddr = comm->barr_addr;
	wr->rkey = comm->barr_rkey;
	wr->pak.buf = &dev->barr[VDI_BARR_LOCAL];
	wr->pak.buflen = sizeof(dev->barr[VDI_BARR_LOCAL]);
	wr->mrhnd = dev->barrhnd;
	wr->pba = NULL;
	wr->add = 1;
	wr->release = NULL;
	wr->next = NULL;
}

vdicollset_t
vdi_coll_set_create(vdidev_t dev, commid_t me, commid_t *commids, int ncomms)
{
	struct vdi_collset *collset;
	int i;

	/* sanity check */
	assert(dev->me->id == commids[me]);

	collset = (struct vdi_collset *)malloc(sizeof(struct vdi_collset) +
	    ncomms * sizeof(comm_t));
	if (collset == NULL) {
		VDI_LOG("Can't allocate collset memory");
		return NULL;
	}

	collset->me = VDI_COMM(dev, me);
	collset->ncomms = ncomms;
	for (i = 0; i < ncomms; i++)
		collset->g_comms[i] = VDI_COMM(dev, commids[i]);

	return collset;
}

void
vdi_coll_set_destroy(vdidev_t dev __argunused, vdicollset_t collset)
{

	free(collset);
}
