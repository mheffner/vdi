/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include "vdipriv.h"
#include "vdismp.h"

vdi_return_t
vdi_smp_dummy_init(vdidev_t dev, int rank, int nprocs)
{

	return VDI_RET_ERR_INTERNAL;
}

vdi_return_t
vdi_smp_dummy_uninit(vdidev_t dev, int rank, int nprocs)
{

	return VDI_RET_ERR_INTERNAL;
}

void *
vdi_smp_dummy_malloc(vdidev_t dev, size_t len)
{

	return NULL;
}

void
vdi_smp_dummy_free(vdidev_t dev, void *ptr)
{
}

vdi_return_t
vdi_smp_dummy_write(vdidev_t dev, comm_t comm, tag_t tag, void *buf, size_t len)
{

	return VDI_RET_ERR_INTERNAL;
}

vdi_return_t
vdi_smp_dummy_read(vdidev_t dev, comm_t comm, tag_t tag, void *buf, size_t len,
    vdi_status_t *status)
{

	return VDI_RET_ERR_INTERNAL;
}

vdi_return_t
vdi_smp_dummy_probe(vdidev_t dev, comm_t comm, tag_t tag, vdi_status_t *status,
    int block)
{

	return VDI_RET_ERR_INTERNAL;
}
