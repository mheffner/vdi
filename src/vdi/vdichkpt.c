/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdichkpt.c 3750 2005-07-08 21:30:46Z mheffner $");

#ifdef WITH_CHKPT

#include <sys/time.h>

#include "vdipriv.h"
#include "vdicomm.h"
#include "vdilock.h"
#include "vdilog.h"
#include "vdiutil.h"
#include "vdicq.h"
#include "vdiinit.h"
#include "vdivbuf.h"
#include "vdismsg.h"
#include "vdimpmsg.h"
#include "vdimem.h"
#include "vdichkpt.h"

#include "bitmap.h"
#include "timercmp.h"
#include "file_io.h"

static void			vdi_chkpt_touch_comm_memory(vdidev_t dev);

bword_t	_vdi_vapi_zid;
bword_t _vdi_wirebuf_zid;

vdi_return_t
vdi_chkpt_freeze_state(vdidev_t dev)
{
	struct timeval tv1, tv2, tv3;
#if 0
	vdi_return_t ret;
	vdi_comm_iter_t listk, *li;
#endif

	gettimeofday(&tv1, NULL);

	/*
	 * Freeze the state of all threads first.
	 */

	MUTEX_LOCK(dev->poll_mut);

	dev->flags |= VDI_DEV_FLAG_FROZEN;

	/* Signal the thread to wake up and freeze itself. (yes sounds odd) */
	COND_SIGNAL(dev->poll_cond);

	/* Wait until thread has frozen itself. */
	while (!(dev->flags & VDI_DEV_FLAG_THRSTOPPED))
		COND_WAIT(dev->poll_cond, dev->poll_mut);

#if 0
	/*
	 * Now that threads are stopped force flow control updates to
	 * be sent on all active comms that have active receive
	 * credits. This reduces the cost (ie., number of messages)
	 * that is required to restore the connection.
	 */
	VDI_COMM_FOREACH_ACTIVE(dev, li, listk) {
		comm = VDI_COMM_ITER(li);

		ret = vdi_fc_force(dev, comm);
		if (VDI_FAILED(ret)) {
			VDI_LOG("Failed to send forced FC");
			MUTEX_UNLOCK(dev->poll_mut);
			return ret;
		}
	}
#endif

	gettimeofday(&tv2, NULL);
	uck_tv_sub(&tv2, &tv1, &tv3);
	VDI_DEBUG("Took %f seconds to freeze the VDI state",
	    (double)tv3.tv_sec + (double)tv3.tv_usec * 1e-06);

	return VDI_RET_OK;
}

/* Must be called with mutex locked! */
vdi_return_t
vdi_chkpt_finalize_state(vdidev_t dev)
{
	vdi_return_t ret;

	/* Must have mutex locked. */
	assert(pthread_mutex_trylock(&dev->poll_mut) != 0);

	/* Poll the CQ to remove all pending entries. This shouldn't
	 * cause any additional messages to be sent.
	 */
	while (dev->npend_cqes > 0) {
		ret = vdi_poll_cq(dev);
		if (VDI_FAILED(ret)) {
			VDI_LOG("Can't poll the CQ");
			return ret;
		}
	}

#if 0
	/* Touch memory to ensure checkpointing occurs. */
	vdi_chkpt_touch_comm_memory(dev);
#endif

	/* should be good?? */
	return VDI_RET_OK;
}


/*
 * With a single processor memory checkpointing library, the library
 * can only detect dirty pages through the use of memory page faults
 * incurred when a process writes to a protected page. However, with
 * the device interface, memory can be written to by the PCI bus from
 * the HCA and won't trigger a page fault. Therefore we must touch the
 * memory from the user space process to trigger page faults on all
 * memory that might have been written to by the HCA.
 */
static void
vdi_chkpt_touch_comm_memory(vdidev_t dev)
{
	comm_t comm;
	struct vdi_pba_region *pba;
	vdi_comm_iter_t listk, *li;

	VDI_COMM_FOREACH_ACTIVE(dev, li, listk) {
		comm = VDI_COMM_ITER(li);

		pba = &comm->pba_data;
		vdi_touch_memory_range(pba->recv.buf,
		    pba->recv.n * pba->recv.size);
		vdi_touch_memory_range(pba->send.buf,
		    pba->send.n * pba->send.size);

		pba = &comm->pba_ctrl;
		vdi_touch_memory_range(pba->recv.buf,
		    pba->recv.n * pba->recv.size);
		vdi_touch_memory_range(pba->send.buf,
		    pba->send.n * pba->send.size);
	}

	/* touch vbuf/wvbuf memory. */
	vdi_vbuf_touch_memory(dev, dev->vzones);
	vdi_vbuf_touch_memory(dev, dev->wvzones);

	vdi_touch_memory_range(dev->hca.ids,
	    sizeof(VAPI_hca_id_t) * dev->hca.num);
}

vdi_return_t
vdi_chkpt_unfreeze_state(vdidev_t dev)
{

	assert(pthread_mutex_trylock(&dev->poll_mut) != 0);

	/* Touch memory to ensure checkpointing occurs. */
	vdi_chkpt_touch_comm_memory(dev);

	dev->flags &= ~(VDI_DEV_FLAG_THRSTOPPED | VDI_DEV_FLAG_FROZEN);
	COND_SIGNAL(dev->poll_cond);

	/* sure, why not? */
	dev->cqe_avail = 1;

	/* turn back on the CQE polling thread */
	vdi_cq_set_callback(dev);

	MUTEX_UNLOCK(dev->poll_mut);

	return VDI_RET_OK;
}

vdi_return_t
vdi_chkpt_restore_init(vdidev_t dev, struct vdi_comm_createattr **commattrs)
{
	vdi_return_t ret;

	dev->flags = 0;

	_vdi_vapi_zid = dv_malloc_new_zone(MALLOC_ZONE_FLAG_NOPROT);

	VDI_DEBUG("Stage 1");
	ret = vdi_init_stage1(dev);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to get the number of hcas");
		return ret;
	}

	VDI_DEBUG("Stage 2");
	ret = vdi_init_stage2(dev);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to enable the HCAs");
		return ret;
	}

	VDI_DEBUG("Stage 3");
	ret = vdi_init_stage3(dev);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to init stage3");
		return ret;
	}

	/* Must reset memory cache before continuing. */
	vdi_reinit_mem(dev);

	VDI_DEBUG("..rewiring wvbuf...");
	ret = vdi_vbuf_rewire(dev, dev->wvzones);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to rewire wvbuf");
		return ret;
	}

	VDI_DEBUG("Stage 4");
	ret = vdi_init_stage4(dev, commattrs);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to init stage4");
		return ret;
	}

	VDI_DEBUG("Done with restore_init");
	return VDI_RET_OK;
}

/*
 * This function requires a barrier operation after it before
 * going to finalize state.
 */
vdi_return_t
vdi_chkpt_restore_enable(vdidev_t dev)
{
	vdi_return_t ret;

	ret = vdi_init_stage5(dev);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to init stage5");
		return ret;
	}

	return VDI_RET_OK;
}

vdi_return_t
vdi_chkpt_restore_finalize(vdidev_t dev)
{
	vdi_comm_iter_t listk, *li;

	/* Set all comms to reinitialize mode. */
	VDI_COMM_FOREACH_ACTIVE(dev, li, listk)
		VDI_COMM_ITER(li)->flags = VDI_COMM_FLAG_REINIT;

	/* CQE polling only mode */
	dev->flags |= VDI_DEV_FLAG_THRSTOPPED;

	MUTEX_UNLOCK(dev->poll_mut);

	vdi_cq_set_callback(dev);

	dev->cqe_avail = 1;	/* this will force CQE polling */
	if (pthread_create(&dev->poll_thread, NULL, vdi_mpmsg_start_poll,
	    dev) != 0) {
		VDI_LOG("Failed to restart polling thread");
		return VDI_RET_ERR_INTERNAL;
	}

	/* Start non-blocking comm. initialization. */
	VDI_COMM_FOREACH_ACTIVE(dev, li, listk)
		vdi_comm_use(dev, VDI_COMM_ITER(li), FALSE);

	/* Restore any multi-part messages. */
	vdi_mpmsg_reinit_state(dev);

	/* Now we're ready to let the whole thing go! */
	MUTEX_LOCK(dev->poll_mut);
	dev->flags &= ~(VDI_DEV_FLAG_THRSTOPPED | VDI_DEV_FLAG_FROZEN);
	COND_SIGNAL(dev->poll_cond);
	MUTEX_UNLOCK(dev->poll_mut);

	return VDI_RET_OK;
}

#endif	/* WITH_CHKPT */
