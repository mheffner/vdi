#ifndef _PAGEMAP_H
#define _PAGEMAP_H

#include <string.h>

#include "uck_config.h"

#include "ctypes.h"
#include "bitmap.h"
#include "uck_syscall.h"
#include "logger.h"
#include "uck_ioutils.h"


/* Pagemap is the abstract data type that deja_vu uses to keep 
 * track of which pages in memory are allocated and which are free.
 * The orginal platform, i386 could use a 256KB bitmap where
 * each bit represented a page in the 4GB address space. This obviously
 * will not scale to 64 bit systems and a slightly different mechanism will be 
 * used. These differing mechanisms must be transparent to the rest of deja_vu,
 * specifically the malloc and checkpointing code. In order to do that the
 * following interface is to be used to hide the implementation details.
 * Any other function in this file is for internal use only and should not be
 * called. All functions not found in this file are architecture specific and 
 * can be found in the corresponding arch_pagemap.h file
 *
 * Pagemap
 * Points to a structure that overlaps the first 16 bytes of the pagemap
 * each pagemap pointer points to an instance of the pagemap which sre created
 * using PAGEMAP_NEW and freed using PAGEMAP_FREE.  You will have to pass this
 * pointer to all functions that do operations that are specific to that pagemap
 * instance.
 *
 * <See function headers for descriptions.>
 */

/* The Pagemap currently is a bitmap where each bit represents a page
 * in memory.  How an individual page address is mapped to a specific
 * bit in the map is architecture dependent.
 *
 * base_addr		=> base address represented by the pagemap
 * range		=> range of the pagemap
 * page_size_shift	=> power of 2 that the page size is
 * stride		=> var. length of bitmap
 * bmap			=> backing bitmap
 */
struct uck_pagemap_header
{
	void *base_addr;
	ULONG range;
	UBYTE page_size_shift;
	ULONG stride;
	bitmap_t bmap;
};

typedef struct uck_pagemap_header uck_pagemap;
typedef uck_pagemap* uck_pagemap_t;

/******************************************************************************
 * Helper functions that don't need pagemap pointers
 ******************************************************************************/

/*
 * uck_pmap_page_size_calc()
 *
 * Takes in a page size shift and returns the page size.
 */
static inline ULONG
uck_pmap_page_size_calc(UBYTE page_size_shift)
{

	/* page size is 2^page_size_shift */
	return 1 << page_size_shift;
}

/*
 * uck_pmap_page_size_shift_calc()
 *
 * Takes in a page size and returns the page size shift.
 */
static inline UBYTE
uck_pmap_page_size_shift_calc(ULONG page_size)
{
	UBYTE shift = 0;
	ULONG x = ~page_size & (page_size - 1);

	while (x != 0) {
		shift++;
		x = x >> 1;
	}
	return shift;
}

/*
 * uck_pmap_page_mask_calc()
 *
 * Takes in a page size shift and returns the pagemask for it.
 */
static inline ULONG
uck_pmap_page_mask_calc(UBYTE page_size_shift)
{
	/* Get the page size and mark all trailing zeroes as ones. */
	ULONG x = 1 << page_size_shift;

	return (x - 1);
}

/*
 * uck_pmap_is_page_addr()
 *
 * Returns true if pointer is a page address.
 */
static inline UBYTE
uck_pmap_is_page_addr(void *p)
{

	return !((ULONG)p & PAGE_MASK);
}

/*
 * uck_pmap_pageaddr_fwd_align()
 *
 * Aligns an address aligned to the next page boundary (or itself if
 * it is a boundary).
 */
static inline void*
uck_pmap_page_addr_fwd_align(void *addr,UBYTE page_size_shift)
{

	return (void *)
	    (((ULONG)addr + uck_pmap_page_size_calc(page_size_shift) - 1) &
		~(uck_pmap_page_mask_calc(page_size_shift)));
}

/*
 * uck_pmap_page_addr_bk_align()
 *
 * Aligns an address aligned to the prev page boundary (or itself if
 * it is a boundary).
 */
static inline void* 
uck_pmap_page_addr_bk_align(void* addr, UBYTE page_size_shift)
{

	return (void *)
	    ((ULONG)addr & ~(uck_pmap_page_mask_calc(page_size_shift)));
}


/*
 * uck_pmap_calc_sizeof()
 *
 * Takes in a range and a page_size and returns the number of bytes
 * needed to represent it. This function should only be used for
 * allocating of a pagemap on your own. So this function is only
 * necessary once or twice per use of pagemap, so i'm not too
 * concerned with how long the division will take.
 */
static inline ULONG 
uck_pmap_calc_sizeof(ULONG byte_range, ULONG page_size, ULONG stride)
{

	/* Make sure byte_range and page_size are valid. */
	assert((byte_range % page_size) == 0);

	return sizeof(uck_pagemap) +
	    bitmap_calc_sizeof(byte_range / page_size, stride);
}

/*
 * uck_pmap_offset_page_addr()
 *
 * Calculates the address of a page given a base address and a number
 * of pages to offset by.
 *	base = void* #the base page address to use
 *	off  = int   #the number of pages to offset by
 */
static inline void *
uck_pmap_offset_page_addr(void *base, ULONG off, UBYTE page_size_shift)
{

#if 0
	printf ("%s:%d Page address after offset: %#lX\n", __FILE__, __LINE__,
	    ((void *) ((ULONG) base + (off << page_size_shift))));
#endif

	return (void *)((ULONG)base + (off << page_size_shift));
}


/******************************************************************************
 * Accessor Functions
 ******************************************************************************/

/*
 * uck_pmap_sizeof()
 *
 * Return the size of the pagemap.
 */
static inline ULONG
uck_pmap_sizeof(uck_pagemap_t pmap)
{

	return uck_pmap_calc_sizeof(pmap->range,
	    uck_pmap_page_size_calc(pmap->page_size_shift), pmap->stride);
}

/*
 * uck_pmap_addr_in_range()
 *
 * Checks to see if an address is in the range of the pagemap.
 */
static inline UBYTE
uck_pmap_addr_in_range(uck_pagemap_t pmap, void *p)
{

	assert(pmap != NULL);

	return (((ULONG)p >= (ULONG)pmap->base_addr) &&
	    ((ULONG)p < ((ULONG)pmap->base_addr + pmap->range)));
}

/*
 * uck_pmap_bit()
 *
 * Calculate the bit in the map that represents this page address.
 */
static inline ULONG
uck_pmap_bit(uck_pagemap_t pmap, void *p)
{

	assert(pmap != NULL);

	if (!uck_pmap_addr_in_range(pmap, p))
		lprintf(LALLC, "Bad page %#lX address passed to map\n", p);

	assert(uck_pmap_addr_in_range(pmap, p));
	return (((ULONG)p - (ULONG)pmap->base_addr) >> pmap->page_size_shift);
}

/*
 * uck_pmap_base_address()
 *
 * Returns the base address of the pagemap.
 */
static inline void * 
uck_pmap_base_address(uck_pagemap_t pmap)
{

	assert(pmap != NULL);

	return pmap->base_addr;
}

/*
 * uck_pmap_range()
 *
 * Returns the range of the pagemap.
 */
static inline ULONG
uck_pmap_range(uck_pagemap_t pmap)
{

	assert(pmap != NULL);

	return pmap->range;
}


/*
 * uck_pmap_page_size()
 *
 * Takes a pagemap and returns the size of the pages in it.
 */
static inline ULONG
uck_pmap_page_size(uck_pagemap_t pmap)
{

	return uck_pmap_page_size_calc(pmap->page_size_shift);
}

/*
 * uck_pmap_page_mask()
 *
 * Given a pagemap this funtion returns the pagemask for the pagemap.
 */
static inline ULONG
uck_pmap_page_mask(uck_pagemap_t pmap)
{

	return uck_pmap_page_mask_calc(pmap->page_size_shift);
}

/*
 * uck_pmap_last_page_addr()
 *
 * Returns the last page address of the pagemap.
 */
static inline ULONG 
uck_pmap_last_page_addr(uck_pagemap_t pmap)
{

	assert(pmap != NULL);

	return (ULONG)
	    (uck_pmap_page_addr_bk_align((void*)((intptr_t)pmap->base_addr
						 + (intptr_t)pmap->range),
		pmap->page_size_shift));
}

/******************************************************************************
 * Initialization functions
 ******************************************************************************/

/*
 * uck_pmap_init()
 *
 * Initializes the pagemap.
 */
static inline void
uck_pmap_init(uck_pagemap_t pmap, void *base_addr, ULONG range,
    ULONG page_size, ULONG stride)
{

	assert(pmap != NULL);
	/*
	lprintf(LALLC, "Initializing pagemap base %#lX, range %#lX\n",
	    base_addr, range);
	*/

	pmap->base_addr = base_addr;
	pmap->range = range;
	pmap->page_size_shift = uck_pmap_page_size_shift_calc(page_size);
	pmap->bmap = (bitmap_t)((char *)pmap + sizeof(uck_pagemap));
	pmap->stride = stride;
	bitmap_init_inplace(pmap->bmap, range / page_size,
	    pmap->stride);
}

/*
 * uck_pmap_page_addr()
 *
 * The page addr given the bit position.
 */
static inline void * 
uck_pmap_page_addr(uck_pagemap_t pmap, ULONG bit)
{
	assert(pmap != NULL);

	return uck_pmap_offset_page_addr(pmap->base_addr, bit,
	    pmap->page_size_shift);
}

/*
 * uck_pmap_first_clear_page()
 *
 * Given a bit index into the bitmap, determine the first empty page
 * in it.
 */
static inline void * 
uck_pmap_first_clear_page(uck_pagemap_t pmap, ULONG *savebit, ULONG pos)
{
	bword_t bit = 0;

	assert(pmap != NULL);

	bit = bitmap_find_first_notset(pmap->bmap, pos, (buword_t *)savebit);
	if (bit == -1)
		return NULL;

	return uck_pmap_page_addr(pmap, bit);
}

/*
 * uck_pmap_set_page()
 *
 * Set the bit for the corresponding page.
 */
static inline void
uck_pmap_set_page(uck_pagemap_t pmap, void *p, ULONG pos)
{

	assert(pmap != NULL);

	if (!uck_pmap_addr_in_range(pmap, p))
	{
		lprintf(LALLC, "Bad page %#lX address passed to map\n", p);
		abort();
	}

	assert(uck_pmap_addr_in_range(pmap, p));
	assert(uck_pmap_is_page_addr(p));

	bitmap_set(pmap->bmap, uck_pmap_bit(pmap, p), pos);
}

/*
 * uck_pmap_set_page_range()
 *
 * Set a range in a pagemap.
 *	p = void* #the starting page that is being set
 *	ct = ULONG #the size of memory range in bytes
 */
static inline void
uck_pmap_set_page_range(uck_pagemap_t pmap, void *p, ULONG ct, ULONG pos)
{

	assert(pmap != NULL);
	assert(uck_pmap_addr_in_range(pmap, p));
	assert((ct % (1 << pmap->page_size_shift)) == 0);

	bitmap_setrange(pmap->bmap, uck_pmap_bit(pmap, p),
	    ct / (1 << pmap->page_size_shift), pos);
}

/*
 * uck_pmap_clear_page()
 *
 * Clear a bit in pagemap.
 */
static inline void
uck_pmap_clear_page (uck_pagemap_t pmap, void *p, ULONG pos)
{

	assert(pmap != NULL);
	assert(uck_pmap_addr_in_range(pmap, p));
	assert(uck_pmap_is_page_addr(p));

	bitmap_clear(pmap->bmap, uck_pmap_bit(pmap, p), pos);
}

/*
 * uck_pmap_clear_page_range()
 *
 * Clear a range in a pagemap.
 *	bmap = UBYTE* #the bitmap to use
 *	p = void* #the starting page that is being set
 *	ct = ULONG #the size of memory range in bytes
 *	pos = ULONG bit position to clear
 */
static inline void
uck_pmap_clear_page_range(uck_pagemap_t pmap, void *p, ULONG ct, ULONG pos)
{

	assert(pmap != NULL);
	assert(uck_pmap_addr_in_range(pmap, p));
	assert((ct % (1 << pmap->page_size_shift)) == 0);

	bitmap_clearrange(pmap->bmap, uck_pmap_bit(pmap, p),
	    ct / (1 << pmap->page_size_shift), pos);
}

/*
 * uck_pmap_page_is_set()
 *
 * Tests to see if the page at a given address is set.
 */
static inline UBYTE
uck_pmap_page_is_set (uck_pagemap_t pmap, void *p, ULONG pos)
{

	return bitmap_isset(pmap->bmap, uck_pmap_bit(pmap, p), pos);
}

/*
 * uck_pmap_foreach_set_page()
 *
 * Execute 'page_func' for each page set in the bitmap.
 */
static inline void
uck_pmap_foreach_set_page (uck_pagemap_t pmap, void (*page_func) (void *),
    ULONG pos)
{
	bword_t bit;
	buword_t savebit;

	BITMAP_FOREACH_ISSET(pmap->bmap, bit, pos, savebit)
		page_func(uck_pmap_page_addr(pmap, bit));
}

/*
 * uck_pmap_foreach_xor_page()
 *
 * Execute 'page_func' for each page set in the first bitmap, but not in the
 * second.
 */
static inline void
uck_pmap_foreach_xor_page (uck_pagemap_t pmap_set, uck_pagemap_t pmap_unset,
		uck_pagemap_t result, void (*page_func) (void *), buword_t pos)
{
	/* result = pmap_unset ^ pmap_set */
	bitmap_xor_mask(pmap_unset->bmap, pmap_set->bmap, result->bmap, 
			pos);

	/* now perform the operation on each page set in the result */
	uck_pmap_foreach_set_page(result, page_func, pos);
}

/*
 * uck_pmap_mmap_check()
 *
 * Check for mmap()'ed chunk in the pagemap and mmap if
 * it isn't set.
 */
#if 0
static inline void
uck_pmap_mmap_check (uck_pagemap_t pmap, void *p, ULONG pos)
{
	assert(pmap != NULL);

  	/* determine if this page has been mmapped yet */
  	if (!uck_pmap_page_is_set(pmap, p, pos))
    	{
      		SYS_ASSERT (uck_syscall_mmap ((void *)p,
			uck_pmap_page_size(pmap),
			PROT_READ | PROT_WRITE | PROT_EXEC,
#ifdef __APPLE__
			MAP_FIXED | MAP_PRIVATE | MAP_ANON,
#else
			MAP_FIXED | MAP_PRIVATE | MAP_ANONYMOUS,
#endif
			-1, 0));

      		uck_pmap_set_page(pmap, p, pos);
    	}
}
#endif

#endif /* !_PAGEMAP_H */
