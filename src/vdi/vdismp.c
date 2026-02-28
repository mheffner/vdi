/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdismp.c 3707 2005-07-06 21:44:46Z mheffner $");

#include "vdipriv.h"
#include "vdicomm.h"
#include "vdismp.h"

#ifdef WITH_SMP
#include "vdismp_mods.h"
#endif

/* Pull in the correct module. */
#ifdef WITH_SMP_MOD_DUMMY
#include "vdismp_dummy.c"
#else
	#error "No SMP module defined!"
#endif

#ifdef WITH_SMP
static struct vdi_smp_ops smpops =
{
#ifdef WITH_SMP_MOD_DUMMY
	.smp_init	= vdi_smp_dummy_init,
	.smp_uninit	= vdi_smp_dummy_uninit,
	.smp_malloc	= vdi_smp_dummy_malloc,
	.smp_free	= vdi_smp_dummy_free,
	.smp_write	= vdi_smp_dummy_write,
	.smp_read	= vdi_smp_dummy_read,
	.smp_probe	= vdi_smp_dummy_probe,
#endif
};
#endif

/*
 * Determine whether a node is an SMP node.
 */
int
vdi_is_smp(vdidev_t dev, commid_t commid)
{
#ifndef WITH_SMP
	return 0;
#else
	return VDI_COMM(dev, commid)->flags & VDI_COMM_FLAG_SMP;
#endif
}

void *
vdi_smp_malloc(vdidev_t dev, size_t len)
{
#ifndef WITH_SMP
	return NULL;
#else
	dev->smp_ops = &smpops;
	return dev->smp_ops->smp_malloc(dev, len);
#endif
}

void
vdi_smp_free(vdidev_t dev, void *ptr)
{
#ifdef WITH_SMP
	return dev->smp_ops->smp_free(dev, ptr);
#endif
}

#ifdef WITH_SMP
/*
 * VDI internal calls
 */

vdi_return_t
vdi_smp_init(vdidev_t dev)
{

	return dev->smp_ops->smp_init(dev, dev->me->id, dev->ncomms);
}

vdi_return_t
vdi_smp_uninit(vdidev_t dev)
{

	return dev->smp_ops->smp_uninit(dev, dev->me->id, dev->ncomms);
}

vdi_return_t
vdi_smp_write(vdidev_t dev, comm_t comm, tag_t tag, void *buf, size_t len)
{

	return dev->smp_ops->smp_write(dev, comm, tag, buf, len);
}

vdi_return_t
vdi_smp_read(vdidev_t dev, comm_t comm, tag_t tag, void *buf, size_t len,
    vdi_status_t *status)
{

	return dev->smp_ops->smp_read(dev, comm, tag, buf, len, status);
}

vdi_return_t
vdi_smp_probe(vdidev_t dev, comm_t comm, tag_t tag, vdi_status_t *status,
    int block)
{

	return dev->smp_ops->smp_probe(dev, comm, tag, status, block);
}

#endif
