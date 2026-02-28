/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdimalloc_linux.c 3870 2005-07-18 18:51:33Z mheffner $");

/*
 * Provide overrides for allocation/deallocation routines so that we can
 * cache memory allocations and perform smarter memory registration.
 */

#ifdef WITH_MEMCACHE

#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

#include "vdipriv.h"
#include "reclock.h"

#define NOEXTERN
#include "vdimem.h"
#undef NOEXTERN

extern vdidev_t _vdidev;

buword_t	get_uniq(void);
buword_t
get_uniq(void)
{

#ifdef __linux__
	return (buword_t)getpid();
#elif defined(__APPLE__)
	return (buword_t)pthread_self();
#else
	#error "No such unique function."
#endif
}

struct uck_reclock _malloc_lock = UCK_RECLOCK_CONSTRUCTOR(get_uniq);

/* libc internal calls */
void *__libc_calloc(size_t nmemb, size_t size);
void *__libc_malloc(size_t size);
void __libc_free(void *ptr);
void *__libc_realloc(void *ptr, size_t size);

/* Overrides of libc functions! */
void *
malloc(size_t size)
{
	void *addr;

	LOCK_MALLOC();

	/* If we have recursed into malloc, then just pass this onto libc
	 * malloc.
	 */
	if (LOCK_COUNT() > 1) {
		addr = __libc_malloc(size);
		UNLOCK_MALLOC();
		return addr;
	}

#ifdef WITH_MEMCACHE_SAVE
	if ((addr = vdi_mem_find_alloc(size)) == NULL) {
		addr = __libc_malloc(size);
		vdi_mem_alloc_region(addr, size);
	}
#else
	addr = __libc_malloc(size);
	vdi_mem_alloc_region(addr, size);
#endif

	UNLOCK_MALLOC();

	return addr;
}

void *
calloc(size_t nmemb, size_t size)
{
	void *addr;

	LOCK_MALLOC();

	/* If we have recursed into malloc, then just pass this onto libc
	 * malloc.
	 */
	if (LOCK_COUNT() > 1) {
		addr = __libc_calloc(nmemb, size);
		UNLOCK_MALLOC();
		return addr;
	}

	addr = __libc_calloc(nmemb, size);
	vdi_mem_alloc_region(addr, nmemb * size);

	UNLOCK_MALLOC();

	return addr;
}

void *
realloc(void *ptr, size_t size)
{

	void *addr;

	LOCK_MALLOC();

	/* If we have recursed into malloc, then just pass this onto libc
	 * malloc.
	 */
	if (LOCK_COUNT() > 1) {
		addr = __libc_realloc(ptr, size);
		UNLOCK_MALLOC();
		return addr;
	}

	/* dealloc and reallocate? */
	if (ptr != NULL)
		vdi_mem_dealloc_region(ptr);

	addr = __libc_realloc(ptr, size);

	if (size > 0)
		vdi_mem_alloc_region(addr, size);

	UNLOCK_MALLOC();

	return addr;
}

void
free(void *ptr)
{

	LOCK_MALLOC();

	/* If we have recursed into malloc, then just pass this onto libc
	 * malloc.
	 */
	if (LOCK_COUNT() > 1) {
		__libc_free(ptr);
		UNLOCK_MALLOC();
		return;
	}

	if (vdi_mem_dealloc_region(ptr))
		__libc_free(ptr);

	UNLOCK_MALLOC();
}

#endif /* WITH_MEMCACHE */
