/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdimem.h 3870 2005-07-18 18:51:33Z mheffner $
 */

#ifndef __VDIMEM_H__
#define __VDIMEM_H__

#define VDI_MEMHT_DEFAULT_SIZE		256

#ifdef NOEXTERN
int _malloc_quiet_count;
#else
extern int _malloc_quiet_count;
#endif

/* We must wait at least this number of malloc() calls before locking
 * the allocator. This is because mallocs from within the pthread
 * library constructor will be caught by us and we obviously can't
 * lock our mutex before the pthread library is initialized.
 *
 * XXX: If we recurse, can we actually call uck_reclock_unlock() too
 * 	many times?
 */
#define MALLOC_QUIET_THRESHOLD	10

/* Rescursive lock macros. */
#ifdef WITH_MEMCACHE
#define LOCK_MALLOC()						\
if (_malloc_quiet_count >= MALLOC_QUIET_THRESHOLD)		\
	uck_reclock_lock(&_malloc_lock)

#define UNLOCK_MALLOC()						\
if (_malloc_quiet_count++ >= MALLOC_QUIET_THRESHOLD)		\
	uck_reclock_unlock(&_malloc_lock)
#define LOCK_COUNT()		(uck_reclock_count(&_malloc_lock))
#else
#include "vdilock.h"
#define LOCK_MALLOC()		MUTEX_LOCK(_malloc_plock)
#define UNLOCK_MALLOC()		MUTEX_UNLOCK(_malloc_plock)
#endif

struct vdi_mem_region {
	int			 flags;
#ifdef WITH_MEMCACHE
#define VDI_MEMREGION_FLAG_ALLOC	(1<<0)	/* region was allocated */
#endif
#define VDI_MEMREGION_FLAG_REG		(1<<1)	/* region is registered */

	void			*addr;
	size_t			 len;
	int			 ref;
	struct vdi_mem_vapihnd	 vhnd;
};

#ifdef WITH_MEMCACHE
void		 vdi_mem_alloc_region(void *addr, size_t size);
int		 vdi_mem_dealloc_region(void *addr);
void		*vdi_mem_find_alloc(size_t size);
#endif

vdi_return_t	vdi_reg_mem(vdidev_t dev, void *addr, int64_t len,
		    struct vdi_mem_hnd *mrhnd);
vdi_return_t	vdi_dereg_mem(vdidev_t dev, struct vdi_mem_hnd *mrhnd);

vdi_return_t	vdi_init_mem(vdidev_t dev);
vdi_return_t	vdi_uninit_mem(vdidev_t dev);

#ifdef WITH_CHKPT
void		vdi_reinit_mem(vdidev_t dev);
#endif

#endif /* !__VDIMEM_H__ */
