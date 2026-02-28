/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdismp_mmap.c 3519 2005-06-21 18:38:15Z mheffner $");

#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <limits.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "vdipriv.h"
#include "vdiconsts.h"
#include "vdilog.h"
#include "vdismp.h"

#define VDI_SMP_FILE_TEMPLATE	"/tmp/vdi-mpmsg-%d.shm"
#define VDI_SMP_FILE_MODE	0700

#define VDI_SMP_MAKE_SHMEM_PATH(p, c)					\
	snprintf(p, sizeof(p), VDI_SMP_FILE_TEMPLATE, (c))

vdi_return_t
vdi_smp_init(vdidev_t dev)
{
	char path[PATH_MAX];

	/* See if we even need SMP support. */
	if (dev->nsmp == 0)
		return VDI_RET_OK;

	VDI_SMP_MAKE_SHMEM_PATH(path, dev->me);
	dev->smp_fd = open(path, O_RDWR | O_CREAT | O_TRUNC, VDI_SMP_FILE_MODE);
	if (dev->smp_fd == -1)
		return VDI_RET_ERR_INTERNAL;

	dev->smp_nparts = dev->nsmp * CFG(VDI_SMP_NPARTS_NODE);
	if (ftruncate(dev->smp_fd, dev->smp_nparts * CFG(VDI_SMP_PARTLEN)) ==
	    -1) {
		close(dev->smp_fd);
		unlink(path);
		return VDI_RET_ERR_INTERNAL;
	}

	dev->smp_map = mmap(NULL, dev->smp_nparts * CFG(VDI_SMP_PARTLEN),
	    PROT_READ | PROT_WRITE, MAP_SHARED, dev->smp_fd, 0);
	if (dev->smp_map == MAP_FAILED) {
		close(dev->smp_fd);
		unlink(path);
		return VDI_RET_ERR_INTERNAL;
	}

	dev->smp_bmap = bitmap_create(dev->smp_nparts, 1);
	if (dev->smp_bmap == NULL) {
		munmap(dev->smp_map, dev->smp_nparts * CFG(VDI_SMP_PARTLEN));
		close(dev->smp_fd);
		unlink(path);
		return VDI_RET_ERR_INTERNAL;
	}

	VDI_LOG("Started SMP support with %d nodes", dev->nsmp);

	return VDI_RET_OK;
}

void
vdi_smp_uninit(vdidev_t dev)
{
	char path[PATH_MAX];

	if (dev->nsmp == 0)
		return;

	/* XXX: unmap/close comm's memory/files ? */

	bitmap_destroy(dev->smp_bmap);
	munmap(dev->smp_map, dev->smp_nparts * CFG(VDI_SMP_PARTLEN));
	close(dev->smp_fd);
	VDI_SMP_MAKE_SHMEM_PATH(path, dev->me);
	unlink(path);
}

vdi_return_t
vdi_smp_post_send(vdidev_t dev, void *buf, size_t len, int64_t *off)
{
	bword_t bit;

	if (len > CFG(VDI_SMP_PARTLEN))
		return VDI_RET_ERR_INVALID;

	bit = bitmap_find_first_notset(dev->smp_bmap, 0, NULL);
	if (bit == -1)
		return VDI_RET_ERR_BUSY;

	*off = (int64_t)(intptr_t)dev->smp_map + (bit * CFG(VDI_SMP_PARTLEN));
	memcpy((void *)(intptr_t)*off, buf, len);

	/* sync memory */
	msync((void *)(intptr_t)*off, len, MS_SYNC);

	/* Calculate real offset. */
	*off = bit * CFG(VDI_SMP_PARTLEN);

	bitmap_set(dev->smp_bmap, bit, 0);

	return VDI_RET_OK;
}

vdi_return_t
vdi_smp_unpost_send(vdidev_t dev, int64_t off)
{

	/* Not in range? */
	if (off < 0 ||
	    off >= (int64_t)(dev->smp_nparts * CFG(VDI_SMP_PARTLEN))) {
		VDI_LOG("Offset is out of range: %#x", off);
		return VDI_RET_ERR_INVALID;
	}

	/* Not on part boundary? */
	if ((off % CFG(VDI_SMP_PARTLEN)) != 0) {
		VDI_LOG("Offset is not on a part boundary: %#x", off);
		return VDI_RET_ERR_INVALID;
	}

	bitmap_clear(dev->smp_bmap, off / CFG(VDI_SMP_PARTLEN), 0);

	return VDI_RET_OK;
}

int
vdi_smp_can_post_send(vdidev_t dev)
{

	return bitmap_get_nset(dev->smp_bmap, 0) != dev->smp_nparts;
}

vdi_return_t
vdi_smp_post_recv(vdidev_t dev, comm_t comm, void *buf, size_t len,
    int64_t off)
{
	char path[PATH_MAX];

	if (!(comm->flags & VDI_COMM_FLAG_SMP))
		return VDI_RET_ERR_INVALID;

	assert(len >= 0 && len <= CFG(VDI_SMP_PARTLEN));
	/* XXX: this assumes that all the SMP maps are the same size */
	assert(off >= 0 && off < dev->smp_nparts * CFG(VDI_SMP_PARTLEN));
	assert((off % CFG(VDI_SMP_PARTLEN)) == 0);

	/* Map the region if we haven't already. */
	if (comm->smp_map == NULL) {
		VDI_SMP_MAKE_SHMEM_PATH(path, comm->id);
		comm->smp_fd = open(path, O_RDONLY);
		if (comm->smp_fd == -1) {
			VDI_LOG("Failed to open shmem file %s", path);
			return VDI_RET_ERR_INTERNAL;
		}

		comm->smp_map = mmap(NULL, dev->smp_nparts *
		    CFG(VDI_SMP_PARTLEN), PROT_READ, MAP_SHARED,
		    comm->smp_fd, 0);
		if (comm->smp_map == MAP_FAILED) {
			VDI_LOG("Failed to mmap shared memory region");
			return VDI_RET_ERR_INTERNAL;
		}
	}

	/* Now the memcpy. */
	memcpy(buf, (void *)((intptr_t)comm->smp_map + (intptr_t)off), len);

	return VDI_RET_OK;
}
