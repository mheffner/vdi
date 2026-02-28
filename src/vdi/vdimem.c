/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdimem.c 4356 2005-08-24 15:26:27Z mheffner $");

#include <sys/types.h>
#include <sys/mman.h>

#include "vdipriv.h"
#include "vdiconsts.h"
#include "vdilog.h"
#include "vdichkpt.h"
#include "vdiutil.h"
#include "vdimem.h"

#include "hash_table.h"
#ifdef WITH_MEMCACHE
#include "reclock.h"
#endif

vdidev_t _vdidev;

/*
 * Prototypes.
 */
static int			 vdi_mem_update_region(vdidev_t dev,
				    struct vdi_mem_region *memreg, int nflags);
static struct vdi_mem_region	*vdi_mem_add_region(vdidev_t dev, void *addr,
				    size_t size, int flags);
static vdi_return_t		 vdi_mem_delete_region(vdidev_t dev,
				    struct vdi_mem_region *memreg);
#ifdef WITH_MEMCACHE
static struct vdi_mem_region	*vdi_mem_find_region_withaddr(vdidev_t dev,
				    void *addr);
#endif
static struct vdi_mem_region	*vdi_mem_find_region_withint(vdidev_t dev,
				    void *addr, int64_t len);
#ifdef WITH_MEMCACHE
extern struct uck_reclock _malloc_lock;
#else
static pthread_mutex_t _malloc_plock = PTHREAD_MUTEX_INITIALIZER;
#endif

#ifdef WITH_MEMCACHE_SAVE
#define VDI_MEM_SAVE_ALLOC_SIZE	(1000 * 1024)	/* 1 MB */
#endif

static inline vdi_return_t
vdi_mem_vapi_reg(vdidev_t dev, void *addr, int64_t len,
    struct vdi_mem_vapihnd *vhnd)
{
	VAPI_mrw_t mr_in, mr_out;
	VAPI_ret_t ret;

#ifdef WITH_CHKPT
	/* unlock memory */
	vdi_touch_memory_range(addr, len);
#endif

	/* register memory */
	mr_in.acl = VAPI_EN_LOCAL_WRITE | VAPI_EN_REMOTE_WRITE |
	    VAPI_EN_REMOTE_READ | VAPI_EN_REMOTE_ATOM;
	mr_in.l_key = 0;
	mr_in.r_key = 0;
	mr_in.pd_hndl = dev->pd;
	mr_in.size = len;
	mr_in.start = (VAPI_virt_addr_t)(intptr_t)addr;
	mr_in.type = VAPI_MR;

	VAPI_RET(VAPI_register_mr(dev->hca.hnd, &mr_in, &vhnd->hnd, &mr_out),
	    ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "failed to register memory");
		return VDI_RET_ERR_INTERNAL;
	}

	vhnd->lkey = mr_out.l_key;
	vhnd->rkey = mr_out.r_key;

	return VDI_RET_OK;
}

static inline vdi_return_t
vdi_mem_vapi_dereg(vdidev_t dev, struct vdi_mem_vapihnd *vhnd)
{
	VAPI_ret_t ret;

	VAPI_RET(VAPI_deregister_mr(dev->hca.hnd, vhnd->hnd), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_LOG("Failed to unregister memory");
		return VDI_RET_ERR_INTERNAL;
	} else
		return VDI_RET_OK;
}

#ifdef WITH_MEMCACHE

#ifdef WITH_MEMCACHE_SAVE
void *
vdi_mem_find_alloc(size_t size)
{
	vdidev_t dev;
	uck_linklist_iter_t li;
	struct vdi_mem_region *memreg;

	if (_vdidev == NULL)
		return NULL;

	dev = _vdidev;

	if (size < VDI_MEM_SAVE_ALLOC_SIZE)
		return NULL;

	if (dev->mem_saveallocs == NULL)
		return NULL;

	UCK_LL_FOREACH_FWD(dev->mem_saveallocs, li) {
		memreg = (struct vdi_mem_region *)uck_ll_iter_data(li);

		if (memreg->len >= size) {
			uck_ll_remove_iter(dev->mem_saveallocs, li);
			dev->mem_savedalloc++;
			return memreg->addr;
		}
	}

	return NULL;
}
#endif

/* Record an allocation being made. */
void
vdi_mem_alloc_region(void *addr, size_t size)
{
	vdidev_t dev;
	struct vdi_mem_region *memreg;

	/* check if we've been initialized */
	if (_vdidev == NULL)
		return;
	dev = _vdidev;

	/* Don't record this if it's less than the short buffer size.
	 * (it won't save anything)
	 */
	if (size < CFG(VDI_SMSG_BUFSIZE))
		return;

	memreg = vdi_mem_find_region_withaddr(dev, addr);
	if (memreg != NULL) {
		vdi_mem_update_region(dev, memreg,
		    memreg->flags | VDI_MEMREGION_FLAG_ALLOC);
#ifdef WITH_PROFILE
		dev->mem_regupdate++;
#endif
	} else {
		vdi_mem_add_region(dev, addr, size, VDI_MEMREGION_FLAG_ALLOC);
#ifdef WITH_PROFILE
		dev->mem_regadd++;
#endif
	}
}

/* Record a deallocation -- remove all references from structures. */
int
vdi_mem_dealloc_region(void *addr)
{
	vdidev_t dev;
	struct vdi_mem_region *memreg;

	/* check if we've been initialized */
	if (_vdidev == NULL)
		return TRUE;
	dev = _vdidev;

	memreg = vdi_mem_find_region_withaddr(dev, addr);
	if (memreg == NULL) {
		VDI_DEBUG1("Failed to find allocation for %p", addr);
#ifdef WITH_PROFILE
		dev->mem_freefullmiss++;
#endif
		return TRUE;
	}

#ifdef WITH_PROFILE
	if (!(memreg->flags & VDI_MEMREGION_FLAG_ALLOC)) {
		VDI_DEBUG1("Allocation was recorded as registered but not allocated");
		dev->mem_freepartialmiss++;
	} else
		dev->mem_freenomiss++;
#endif

	if (memreg->ref > 0)
		VDI_LOG("Memory region free'd with ref (%d) > 0 (removed anyways)",
		    memreg->ref);

#ifdef WITH_MEMCACHE_SAVE
	if (memreg->len >= VDI_MEM_SAVE_ALLOC_SIZE) {
		uck_ll_add_head(dev->mem_saveallocs, memreg);
		return FALSE;
	} else
#endif
	{
		vdi_mem_delete_region(dev, memreg);
		return TRUE;
	}
}

#endif /* WITH_MEMCACHE */

vdi_return_t
vdi_reg_mem(vdidev_t dev, void *addr, int64_t len, struct vdi_mem_hnd *mrhnd)
{
	struct vdi_mem_region *memreg;
	vdi_return_t ret;

	LOCK_MALLOC();

	/* First look for it in the interval tree. */
	memreg = vdi_mem_find_region_withint(dev, addr, len);
	if (memreg == NULL) {
		/* Add it if not found. */
#ifdef WITH_MEMCACHE
		VDI_DEBUG("Memory at %p(%d) was not allocated when registered",
		    addr, len);
#endif
		memreg = vdi_mem_add_region(dev, addr, len,
		    VDI_MEMREGION_FLAG_REG);
		if (memreg == NULL) {
			VDI_LOG("Failed to add memory region");
			UNLOCK_MALLOC();
			return VDI_RET_ERR_ALLOC;
		}

		/* XXX: this flag is checked (and set) below so unset it. */
		memreg->flags &= ~VDI_MEMREGION_FLAG_REG;
	}

	/* If not registered, register the entire memory region. */
	if (!(memreg->flags & VDI_MEMREGION_FLAG_REG)) {
		ret = vdi_mem_vapi_reg(dev, memreg->addr, memreg->len,
		    &memreg->vhnd);
		if (VDI_FAILED(ret)) {
			VDI_LOG("Failed to register memory region %p (%d)",
			    memreg->addr, memreg->len);
			UNLOCK_MALLOC();
			return ret;
		}
		memreg->flags |= VDI_MEMREGION_FLAG_REG;
#ifdef WITH_PROFILE
		dev->mem_regmiss++;
	} else
		dev->mem_reghit++;
#else
	}
#endif

	/* copy registration information. */
	memcpy(&mrhnd->vhnd, &memreg->vhnd, sizeof(memreg->vhnd));
	mrhnd->memreg = memreg;

	/* Increment the reference counter. */
	memreg->ref++;

	UNLOCK_MALLOC();

	return VDI_RET_OK;
}

vdi_return_t
vdi_dereg_mem(vdidev_t dev, struct vdi_mem_hnd *mrhnd)
{
#ifndef WITH_MEMCACHE
	vdi_return_t ret;
#endif

	LOCK_MALLOC();

	mrhnd->memreg->ref--;

#ifndef WITH_MEMCACHE
	if (mrhnd->memreg->ref == 0) {
		/* delete the memory region */
		ret = vdi_mem_delete_region(dev, mrhnd->memreg);
		if (VDI_FAILED(ret)) {
			UNLOCK_MALLOC();
			VDI_LOG("Failed to deregister memory");
			return ret;
		}
	}
#endif

	UNLOCK_MALLOC();

	return VDI_RET_OK;
}

static int
vdi_mem_update_region(vdidev_t dev, struct vdi_mem_region *memreg, int nflags)
{

#ifdef WITH_MEMCACHE
	if ((nflags & VDI_MEMREGION_FLAG_ALLOC) &&
	    !(memreg->flags & VDI_MEMREGION_FLAG_ALLOC)) {
		/* Must add to allocation tree. */
		if (uck_inttree_insert(dev->memallocs, (buword_t)memreg->addr,
			(buword_t)memreg->len, memreg) != memreg) {
			VDI_LOG("Failed to insert reg. into interval tree");
			return -1;
		}

		/* Insert into hashtable for size lookup. */
		if (uck_htbl_insert(dev->memht, &memreg->addr,
		    sizeof(memreg->addr), memreg) != 1) {
			VDI_LOG("Failed to insert reg. into hash table");
			/* XXX: pull out of inttree? */
			return -1;
		}
	}
#endif

	if ((nflags & VDI_MEMREGION_FLAG_REG) &&
	    !(memreg->flags & VDI_MEMREGION_FLAG_REG)) {
		/* Must add to registration tree. */
		if (uck_inttree_insert(dev->memregs, (buword_t)memreg->addr,
			(buword_t)memreg->len, memreg) != memreg) {
			VDI_LOG("Failed to insert reg. into reg inttree");
			return -1;
		}
	}

	memreg->flags = nflags;
	return 0;
}

static struct vdi_mem_region *
vdi_mem_add_region(vdidev_t dev, void *addr, size_t size, int flags)
{
	struct vdi_mem_region *memreg;

	memreg = malloc(sizeof(struct vdi_mem_region));
	if (memreg == NULL)
		return NULL;

	memreg->flags = 0;	/* set by update region */
	memreg->ref = 0;
	memreg->addr = addr;
	memreg->len = size;

	if (vdi_mem_update_region(dev, memreg, flags) == -1) {
		VDI_LOG("Failed to register allocation at %p (%d)",
		    memreg->addr, memreg->len);
		free(memreg);
		return NULL;
	}

	return memreg;
}

static vdi_return_t
vdi_mem_delete_region(vdidev_t dev, struct vdi_mem_region *memreg)
{
	vdi_return_t ret;

	VDI_DEBUG1("Deregistering allocation at: %p (%d)",
	    memreg->addr, memreg->len);

#ifdef WITH_MEMCACHE
	/* Delete from hash table. */
	if (memreg->flags & VDI_MEMREGION_FLAG_ALLOC) {
		uck_htbl_delete(dev->memht, &memreg->addr, sizeof(memreg->addr));

		uck_inttree_delete(dev->memallocs, (buword_t)memreg->addr,
		    (buword_t)memreg->len);
	}
#endif

	if (memreg->flags & VDI_MEMREGION_FLAG_REG) {
		uck_inttree_delete(dev->memregs, (buword_t)memreg->addr,
		    (buword_t)memreg->len);

		/* If the memory is registered then unregister it. */
		ret = vdi_mem_vapi_dereg(dev, &memreg->vhnd);
		if (VDI_FAILED(ret)) {
			free(memreg);
			VDI_LOG("Failed to delete region");
			return ret;
		}
	}

	free(memreg);
	return VDI_RET_OK;
}

#ifdef WITH_MEMCACHE
static struct vdi_mem_region *
vdi_mem_find_region_withaddr(vdidev_t dev, void *addr)
{
	struct vdi_mem_region *reg;

	uck_htbl_find(dev->memht, &addr, sizeof(addr), (void **)&reg);

	return reg;
}
#endif

static struct vdi_mem_region *
vdi_mem_find_region_withint(vdidev_t dev, void *addr, int64_t len)
{
	struct vdi_mem_region *memreg;

	memreg = uck_inttree_find(dev->memregs, (buword_t)addr, (buword_t)len);
#ifdef WITH_MEMCACHE
	if (memreg == NULL)
		memreg = uck_inttree_find(dev->memallocs, (buword_t)addr,
		    (buword_t)len);
#endif

	return memreg;
}

vdi_return_t
vdi_init_mem(vdidev_t dev)
{

	dev->memht = uck_htbl_create(VDI_MEMHT_DEFAULT_SIZE);
	if (dev->memht == NULL) {
		VDI_LOG("Failed to create memht hash table");
		return VDI_RET_ERR_ALLOC;
	}

	dev->memregs = uck_inttree_create(FALSE, NULL);
	if (dev->memregs == NULL) {
		VDI_LOG("Failed to create interval tree");
		return VDI_RET_ERR_ALLOC;
	}

#ifdef WITH_MEMCACHE
	dev->memallocs = uck_inttree_create(FALSE, NULL);
	if (dev->memallocs == NULL) {
		VDI_LOG("Failed to create interval tree");
		return VDI_RET_ERR_ALLOC;
	}

#ifdef WITH_MEMCACHE_SAVE
	dev->mem_saveallocs = uck_ll_create();
	if (dev->mem_saveallocs == NULL) {
		VDI_LOG("Failed to create memory save allocs");
		return VDI_RET_ERR_ALLOC;
	}
#endif
#endif

#ifdef WITH_PROFILE
	dev->mem_freefullmiss = 0;
	dev->mem_freepartialmiss = 0;
	dev->mem_freenomiss = 0;
#ifdef WITH_MEMCACHE_SAVE
	dev->mem_savedalloc = 0;
#endif
	dev->mem_reghit = 0;
	dev->mem_regmiss = 0;
	dev->mem_regadd = 0;
	dev->mem_regupdate = 0;
#endif

	_vdidev = dev;

	return VDI_RET_OK;
}

#ifdef WITH_CHKPT
void
vdi_reinit_mem(vdidev_t dev)
{
	uck_inttree_iter_t it;
	struct vdi_mem_region *memreg;

	/* XXX: only works for non-memcache mode. */
	for (it = uck_inttree_iter_start(dev->memregs, UCK_INTTREE_INORDER);
	     it != NULL;
	     it = uck_inttree_iter_next(it)) {
		memreg = (struct vdi_mem_region *)uck_inttree_iter_data(it);

		free(memreg);
	}

	uck_inttree_clear(dev->memregs);

	_vdidev = dev;
}
#endif

vdi_return_t
vdi_mem_clear(vdidev_t dev, void *addr, size_t len)
{
	uck_inttree_iter_t it;
	struct vdi_mem_region *memreg;

	/* Deregister all chunks. */
	for (it = uck_inttree_iter_start(dev->memregs, UCK_INTTREE_INORDER);
	     it != NULL;
	     it = uck_inttree_iter_next(it)) {
		memreg = (struct vdi_mem_region *)uck_inttree_iter_data(it);
		if ((memreg->addr >= addr &&
			memreg->addr < (void *)((intptr_t)addr + len)) &&
		    memreg->flags & VDI_MEMREGION_FLAG_REG) {
			vdi_mem_vapi_dereg(dev, &memreg->vhnd);

			memreg->flags &= ~VDI_MEMREGION_FLAG_REG;
			/* Clear all regions that were just in this tree. */
			if (memreg->flags == 0)
				free(memreg);
		}
	}

	/* XXX: this is problematic */
	uck_inttree_clear(dev->memregs);

	return VDI_RET_OK;
}

vdi_return_t
vdi_uninit_mem(vdidev_t dev)
{
#ifdef WITH_MEMCACHE
	uck_inttree_iter_t it;
	struct vdi_mem_region *memreg;
#endif

	LOCK_MALLOC();
	_vdidev = NULL;

#ifdef WITH_MEMCACHE
	/* Deregister all chunks. */
	for (it = uck_inttree_iter_start(dev->memregs, UCK_INTTREE_INORDER);
	     it != NULL;
	     it = uck_inttree_iter_next(it)) {
		memreg = (struct vdi_mem_region *)uck_inttree_iter_data(it);
		if (memreg->flags & VDI_MEMREGION_FLAG_REG) {
			vdi_mem_vapi_dereg(dev, &memreg->vhnd);

			memreg->flags &= ~VDI_MEMREGION_FLAG_REG;
			/* Clear all regions that were just in this tree. */
			if (memreg->flags == 0)
				free(memreg);
		}
	}

	for (it = uck_inttree_iter_start(dev->memallocs, UCK_INTTREE_INORDER);
	     it != NULL;
	     it = uck_inttree_iter_next(it)) {
		memreg = (struct vdi_mem_region *)uck_inttree_iter_data(it);
		/* Free all other regions that were allocated. */
		if (memreg->flags != 0)
			free(memreg);
	}
#else

#ifdef WITH_PROFILE
	if (uck_inttree_nelems(dev->memregs) > 0)
		VDI_PROFILE("Memory regs: %d registrations still left in tree",
		    uck_inttree_nelems(dev->memregs));
#endif

#endif /* !WITH_MEMCACHE */

	UNLOCK_MALLOC();

	uck_htbl_destroy(dev->memht);
	uck_inttree_destroy(dev->memregs);

	VDI_PROFILE("Memory frees: fullmiss: %d, partialmiss: %d, nomiss: %d",
	    dev->mem_freefullmiss, dev->mem_freepartialmiss,
	    dev->mem_freenomiss);
	VDI_PROFILE("Memory regs: hit: %d, miss: %d, add: %d, update: %d",
	    dev->mem_reghit, dev->mem_regmiss, dev->mem_regadd,
	    dev->mem_regupdate);

#ifdef WITH_MEMCACHE_SAVE
	VDI_PROFILE("Memory saved_allocs: %d (saved length: %d)",
	    dev->mem_savedalloc, dev->mem_saveallocs->len);
#endif

#ifdef WITH_MEMCACHE
	uck_inttree_destroy(dev->memallocs);

#ifdef WITH_MEMCACHE_SAVE
	uck_ll_destroy(dev->mem_saveallocs);
#endif
#endif

	return VDI_RET_OK;
}


vdi_return_t
vdi_memory_register(vdidev_t dev, void *addr, size_t len, void **hnd)
{
	struct vdi_mem_hnd *vhnd;
	vdi_return_t ret;

	vhnd = malloc(sizeof(*vhnd));
	if (vhnd == NULL)
		return VDI_RET_ERR_ALLOC;

	ret = vdi_reg_mem(dev, addr, (int64_t)len, vhnd);
	if (VDI_FAILED(ret)) {
		free(vhnd);
		return VDI_RET_ERR_INTERNAL;
	}

	*hnd = vhnd;

	return VDI_RET_OK;
}

vdi_return_t
vdi_memory_deregister(vdidev_t dev, void *hnd)
{
	vdi_return_t ret;

	ret = vdi_dereg_mem(dev, (struct vdi_mem_hnd *)hnd);
	free(hnd);

	return ret;
}
