/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdivbuf.c 4446 2005-09-16 16:19:18Z mheffner $");

#include "vdipriv.h"
#include "vdilock.h"
#include "vdilog.h"
#include "vdimem.h"
#include "bitmap.h"
#include "vdiutil.h"
#include "vdichkpt.h"
#include "vdiconsts.h"
#include "vdivbuf.h"

#include "uck_stack.h"

/*
 * XXX: todo: Decrease number of vbuf zones when usage shrinks??
 */

struct vdi_buf_zone {
	size_t			 zelems;
	size_t			 zelem_size;
	void			*zmem;

	uck_stack_t		 avail;

#if defined(DEBUG) && defined(WITH_PROFILE)
	struct bufzone_dbg {
		const char		*file;
		int			 line;
	}			*dbg_info;
#endif

	int			 wire;
	struct vdi_mem_hnd	 mrhnd;
};

/* virtual buffers */
struct vdi_vbuf {
	pthread_mutex_t		 mut;
	int			 size;
	size_t			 width;	/* how wide are the bufs */

	struct vdi_buf_zone	**zones;
	int			 zones_used;
	int			 zones_avail;

	int			 wire;
};

static struct vdi_buf_zone *
vdi_vbuf_create_bufzone(vdidev_t dev, int zone_elems, size_t zsize, int wire)
{
	struct vdi_buf_zone *z;
	int i;

	z = (struct vdi_buf_zone *)malloc(sizeof(struct vdi_buf_zone));
	if (z == NULL) {
		VDI_LOG("Allocation failed");
		return NULL;
	}

	z->zelems = zone_elems;
	z->zelem_size = zsize;
	z->wire = wire;

#ifdef WITH_CHKPT
	if (z->wire)
		VDI_WIREBUF_CALL_ENTER();
#endif

	z->zmem = malloc(z->zelems * z->zelem_size);
#ifdef WITH_CHKPT
	if (z->wire)
		VDI_WIREBUF_CALL_EXIT();
#endif

#if defined(DEBUG) && defined(WITH_PROFILE)
	z->dbg_info = (struct bufzone_dbg *)
	    malloc(sizeof(struct bufzone_dbg) * z->zelems);
#endif

	if (z->zmem == NULL) {
		VDI_LOG("Allocation failed");
		free(z);
		return NULL;
	}

	z->avail = uck_stk_create_fixed(z->zelems);
	if (z->avail == NULL) {
		VDI_LOG("Can't create stack");
		free(z->zmem);
		free(z);
	}

	/* Push addresses on. */
	for (i = z->zelems - 1; i >= 0; i--)
		uck_stk_push(z->avail, (void *)(intptr_t)i);

	if (z->wire && VDI_FAILED(vdi_reg_mem(dev, z->zmem,
	    z->zelems * z->zelem_size, &z->mrhnd))) {
		VDI_LOG("failed to register wvzone memory");
		uck_stk_destroy(z->avail);
		free(z->zmem);
		free(z);
		return NULL;
	}

	return z;
}

vdi_vbufzone_t
vdi_vbuf_create(vdidev_t dev, int size, int wire)
{
	vdi_vbufzone_t z;

	z = (vdi_vbufzone_t)malloc(sizeof(struct vdi_vbuf));
	if (z == NULL) {
		VDI_LOG("Allocation of vbuf failed");
		return NULL;
	}

	z->size = size;
	z->width = CFG(VDI_DEFAULT_VBUFSIZE);
	z->wire = wire;

	if (pthread_mutex_init(&z->mut, NULL) != 0) {
		VDI_LOG("Failed to init zone mutex");
		free(z);
		return NULL;
	}

	z->zones_avail = z->zones_used = 1;
	z->zones = (struct vdi_buf_zone **)malloc(sizeof(struct vdi_buf_zone *)
	    * z->zones_avail);
	if (z->zones == NULL) {
		VDI_LOG("Failed to create zones array");
		pthread_mutex_destroy(&z->mut);
		free(z);
	}

	z->zones[0] = vdi_vbuf_create_bufzone(dev, z->size, z->width, z->wire);
	if (z->zones[0] == NULL) {
		VDI_LOG("Failed to create zone");
		free(z->zones);
		pthread_mutex_destroy(&z->mut);
		free(z);
		return NULL;
	}

	return z;
}

static inline vdi_return_t
vdi_vbuf_rewire_bufzone(vdidev_t dev, struct vdi_buf_zone *z)
{

	return vdi_reg_mem(dev, z->zmem, z->zelems * z->zelem_size, &z->mrhnd);
}

vdi_return_t
vdi_vbuf_rewire(vdidev_t dev, vdi_vbufzone_t z)
{
	int i;

	for (i = 0; i < z->zones_used; i++)
		if (VDI_FAILED(vdi_vbuf_rewire_bufzone(dev, z->zones[i]))) {
			VDI_LOG("Failed to rewire vbuf");
			return VDI_RET_ERR_INTERNAL;
		}

	return VDI_RET_OK;
}

static void
vdi_vbuf_destroy_bufzone(vdidev_t dev, struct vdi_buf_zone *z)
{

	if (z->wire)
		vdi_dereg_mem(dev, &z->mrhnd);
#if defined(DEBUG) && defined(WITH_PROFILE)
	free(z->dbg_info);
#endif
	uck_stk_destroy(z->avail);
	free(z->zmem);
	free(z);
}

void
vdi_vbuf_destroy(vdidev_t dev, vdi_vbufzone_t z)
{
	int i;

	for (i = 0; i < z->zones_used; i++)
		vdi_vbuf_destroy_bufzone(dev, z->zones[i]);
	free(z->zones);
	pthread_mutex_destroy(&z->mut);
	free(z);
}

static int
vdi_vbuf_isfull_bufzone(struct vdi_buf_zone *z)
{

	return uck_stk_depth(z->avail) == 0;
}

static void *
vdi_vbuf_get_bufzone(const char *file, int line, struct vdi_buf_zone *z,
    size_t len, size_t *outlen, struct vdi_mem_hnd *mr_hnd)
{
	int bit;

	if (len > z->zelem_size)
		return NULL;

	bit = (intptr_t)uck_stk_pop(z->avail);

	if (outlen != NULL)
		*outlen = z->zelem_size;

#ifdef DEBUG
	memset((char *)z->zmem + bit * z->zelem_size, 0xd0,
	    z->zelem_size);
#endif

	if (z->wire)
		*mr_hnd = z->mrhnd;

#if defined(DEBUG) && defined(WITH_PROFILE)
	z->dbg_info[bit].file = file;
	z->dbg_info[bit].line = line;
#endif

	return (char *)z->zmem + bit * z->zelem_size;
}

static vdi_return_t
vdi_vbuf_expand(vdidev_t dev, vdi_vbufzone_t z)
{
	struct vdi_buf_zone **newzones;

	/* Do we already have a large enough array to hold another zone? */
	if (z->zones_used < z->zones_avail) {
		/* If so, then just create another zone. */
		z->zones[z->zones_used] = vdi_vbuf_create_bufzone(dev, z->size,
		    z->width, z->wire);
		if (z->zones[z->zones_used] == NULL)
			return VDI_RET_ERR_ALLOC;

		z->zones_used++;
		return VDI_RET_OK;
	}

	/* Else, we must expand the array...do this in factors of two. */
	newzones = (struct vdi_buf_zone **)realloc(z->zones,
	    sizeof(struct vdi_buf_zone *) * z->zones_used * 2);
	if (newzones == NULL)
		return VDI_RET_ERR_ALLOC;

	z->zones = newzones;
	z->zones_avail *= 2;
	z->zones[z->zones_used] = vdi_vbuf_create_bufzone(dev, z->size,
	    z->width, z->wire);
	if (z->zones[z->zones_used] == NULL)
		return VDI_RET_ERR_ALLOC;

	z->zones_used++;
	return VDI_RET_OK;
}

static void *
vdi_vbuf_get_buf(const char *file, int line, vdidev_t dev, vdi_vbufzone_t z,
    size_t len, size_t *outlen, struct vdi_mem_hnd *mr_hnd)
{
	int i;
	void *ret;

	if (len > z->width)
		return NULL;

	MUTEX_LOCK_RET(z->mut, NULL);

	for (i = 0; i < z->zones_used; i++)
		if (!vdi_vbuf_isfull_bufzone(z->zones[i])) {
			ret = vdi_vbuf_get_bufzone(file, line,
			    z->zones[i], len, outlen, mr_hnd);
			MUTEX_UNLOCK_RET(z->mut, NULL);
			return ret;
		}

	/* If we get here then we must expand the number of zones. */
	if (vdi_vbuf_expand(dev, z) != VDI_RET_OK) {
		VDI_LOG("Failed to expand number of zones");
		MUTEX_UNLOCK_RET(z->mut, NULL);
		return NULL;
	}

	if (!vdi_vbuf_isfull_bufzone(z->zones[z->zones_used - 1])) {
		ret = vdi_vbuf_get_bufzone(file, line,
		    z->zones[z->zones_used - 1], len, outlen, mr_hnd);
		MUTEX_UNLOCK_RET(z->mut, NULL);
		return ret;
	} else {
		VDI_LOG("Failed to get buf from expanded region");
		MUTEX_UNLOCK_RET(z->mut, NULL);
		return NULL;
	}
}

void *
vdi_vbuf_get_vbuf(const char *file, int line, vdidev_t dev, vdi_vbufzone_t z,
    size_t len, size_t *outlen)
{

	return vdi_vbuf_get_buf(file, line, dev, z, len, outlen, NULL);
}

void *
vdi_vbuf_get_wvbuf(const char *file, int line, vdidev_t dev, vdi_vbufzone_t z,
    size_t len, size_t *outlen, struct vdi_mem_hnd *mr_hnd)
{

	return vdi_vbuf_get_buf(file, line, dev, z, len, outlen, mr_hnd);
}

static vdi_return_t
vdi_vbuf_release_buf(struct vdi_buf_zone *z, void *addr)
{
	intptr_t off;

	/* check that the buffer is within this zone */
	if (addr < z->zmem ||
	    addr > (void *)((char *)z->zmem + z->zelems * z->zelem_size))
		return VDI_RET_ERR_INVALID;

	off = (intptr_t)((char *)addr - (char *)z->zmem);

	/* check that the buffer is aligned on a zone element */
	if ((off % z->zelem_size) != 0) {
		VDI_LOG("addr: %p is not aligned on a zone element", addr);
		return VDI_RET_ERR_BUFFER;
	}

	/* mark the buffer as available */
	uck_stk_push(z->avail, (void *)(intptr_t)(off / z->zelem_size));

#ifdef DEBUG
	memset(addr, 0xd0, z->zelem_size);
#endif

	return VDI_RET_OK;
}

vdi_return_t
vdi_vbuf_release_vbuf(vdidev_t dev __argunused, vdi_vbufzone_t z, void *addr)
{
	int i;
	vdi_return_t ret;

	MUTEX_LOCK(z->mut);

	ret = VDI_RET_ERR_INVALID;
	for (i = 0; i < z->zones_used; i++) {
		ret = vdi_vbuf_release_buf(z->zones[i], addr);
		if (ret == VDI_RET_ERR_INVALID)
			continue;
		else
			break;
	}

	MUTEX_UNLOCK(z->mut);

	if (ret == VDI_RET_ERR_INVALID)
		VDI_LOG("Failed to find addr %p in any vbuf zone", addr);
	return ret;
}

int
vdi_vbuf_get_inuse(vdidev_t dev __argunused, vdi_vbufzone_t z)
{
	int sum, i;

	for (sum = 0, i = 0; i < z->zones_used; i++)
		sum += z->zones[i]->zelems -
		    uck_stk_depth(z->zones[i]->avail);

	return sum;
}

void
vdi_vbuf_print_use_points(vdidev_t dev, vdi_vbufzone_t z)
{
#if defined(DEBUG) && defined(WITH_PROFILE)
#error "This is not supported"
#endif
}

static void
vdi_vbuf_touch_memory_bufzone(struct vdi_buf_zone *z)
{

	vdi_touch_memory_range(z->zmem, z->zelems * z->zelem_size);
}

void
vdi_vbuf_touch_memory(vdidev_t dev __argunused, vdi_vbufzone_t z)
{
	int i;

	for (i = 0; i < z->zones_used; i++)
		vdi_vbuf_touch_memory_bufzone(z->zones[i]);
}
