/*
 * $Id: pagemap_check.c 871 2005-01-13 01:28:17Z jruscio $
 */
/******************************************************************************
* File Name: pagemap_check.c
* Author:    Joseph Ruscio
* Created:   02/13/2004
* 
* Description: For a detailed module description refer to pdu_check.h
* 
*******************************************************************************
* Copyright (C) 2004  Joseph Ruscio  http://csrl.cs.vt.edu
******************************************************************************/
#include <check.h>
#include <pagemap.h>
#include <pagestack.h>
#include <limits.h>

#define PAGE_COUNT 5 
#define SET_PAGE 0
#define SET_PAGE_RANGE 1
#define MAX_CONSECUTIVE_TEST_PAGES 3 

#define PAGEMAP_NPAGES	64

uck_pagemap_t pagemap;

Pagestack* pagestack;

void 
print_set_page(void* p)
{
	lprintf(LALLC, "%#X is currently set\n", p);
}

const int page_size_shift = 15;
const ULONG page_size = 1<<15;

void 
setup_pagemap()
{
#if 0
	lprintf(LALLC, "setting up for a pagemap test\n");
	printf("malloc_size is %d\n", malloc_size);
        pagemap = PAGEMAP_NEW(0, 128*page_size);
#endif
	pagemap = malloc(uck_pmap_calc_sizeof(PAGEMAP_NPAGES *
			     page_size, page_size));
	
	uck_pmap_init(pagemap,0, PAGEMAP_NPAGES * page_size,page_size);
	
#if 0
	pagemap_foreach_set_page(pagemap, print_set_page);
	printf("Returned %#lX\n", (ULONG) pagemap);
	perror("Malloc failed");
#endif
}



void 
teardown_pagemap()
{
	/* need to call a pagemap free function */
	free((void*)pagemap);
	pagemap=NULL;
}


START_TEST(test_is_page_addr)
{
	/* assuming that all relevant architectures are 4KB pages */
	void *page_addr = (void *)0x00007000;
	int i;
	
	fail_unless(uck_pmap_is_page_addr(page_addr), NULL);

	for(i=0;i<4095;i++)
	{
		fail_unless(!uck_pmap_is_page_addr((++page_addr)),NULL);
	}
	
	/* test the wrap */
	fail_unless(uck_pmap_is_page_addr((++page_addr)),NULL);
}
END_TEST

START_TEST(test_page_addr_utils)
{
	ULONG page_addr;
        ULONG bit_in_map;
	
	/* Loop through every page_addr in range and therefore every
	 * bit in the map
	 */

	/* Tests whether we can calculate the correct bit for each page. */
	for( page_addr = (ULONG) uck_pmap_base_address(pagemap), bit_in_map = 0;
	     page_addr < uck_pmap_last_page_addr(pagemap);
	     page_addr += (1 << page_size_shift), bit_in_map++)
	{
		/* test pagemap_bit */
		fail_unless(uck_pmap_bit(pagemap, (void *)page_addr) 
				== bit_in_map, 
				"uck_pmap_bit(%#x) == %u\n", 
				page_addr, bit_in_map);
	}
}
END_TEST

struct page_ref
{
	void* page_addr; /* the address of the first page */
	ULONG page_count;  /* the number of pages over 1 addressed */
};

typedef struct page_ref PageRef;


void 
set_random_pages(uck_pagemap_t pmap, PageRef** pages, UBYTE test_flag)
{
	ULONG i;
	ULONG page_interval, max_count = 0;
	void *addr_in_interval;
	PageRef *pg_itr, *prev_pg; /* iterator to go thru pageref list */

	if(test_flag == SET_PAGE)
	{
		max_count = 1;
	}
	else if(test_flag == SET_PAGE_RANGE)
	{
		max_count = MAX_CONSECUTIVE_TEST_PAGES;
	}
#if 0
	lprintf(LALLC, "set_random_pages\n");
	pagemap_foreach_set_page(pmap, print_set_page);
	lprintf(LALLC, "into set_random_pages\n");
#endif
	
	/* we will randomly set PAGE_COUNT page ranges as set
	 * if max_count == 1 then it is PAGE_COUNT pages
	 */
	*pages = malloc(PAGE_COUNT * sizeof(PageRef));

	/* change it up each test */
	//srand(time(NULL));

	/* we want to set page_count pages as set, but we want them to be in 
	 * ascending order,so we can check that only those page_count pages are
	 * recorded as set
	 */
	page_interval = (RAND_MAX > (uck_pmap_range(pmap)/PAGE_COUNT)) 
		? (uck_pmap_range(pmap)/PAGE_COUNT): RAND_MAX;

	/*lprintf(LALLC, "Rand_max %#X page_interval %#X\n", RAND_MAX, 
			page_interval);
	*/
	/* pagemap_foreach_set_page(pmap, print_set_page); */
	
	for(i=0, pg_itr=(*pages);i<PAGE_COUNT;i++, pg_itr++)
	{

		/* get an address that fits within our interval, 
		 * we should add in code that will somehow flex the entire
		 * range, even when range/PAGE_COUNT > RAND_MAX
		 */
		addr_in_interval = (void *)(rand() % page_interval);

		/* quick hack to make sure we don't overlap an interval with 
		 * a range
		 */
		if( (ULONG) addr_in_interval < (max_count * page_size))
		{
			addr_in_interval = (void *) ((max_count * page_size) 
							+ 1);
		}
		else if ( (ULONG) addr_in_interval > 
				(page_interval - (max_count * page_size)))
		{
			addr_in_interval = (void *) (page_interval 
					- ( max_count * page_size ));
		}

		/* shift the address up to the proper interval */
		addr_in_interval += ( i * page_interval);
		
		addr_in_interval += (ULONG) pagemap->base_addr;

		pg_itr->page_addr = uck_pmap_page_addr_fwd_align(
				addr_in_interval, pagemap->page_size_shift);
		pg_itr->page_count = rand()%max_count;

	
		/*
    		lprintf(LALLC, "Page range of %lu pages starting at %#lX\n", 
				pg_itr->page_count, pg_itr->page_addr);
		*/
		
		/* slap in a little meta-test ;-) */
		fail_unless(uck_pmap_is_page_addr(pg_itr->page_addr), 
				"Non-integral page address was generated\n");

		/* make sure there is no overlap */
		if(i!=0)
		{ 
			prev_pg = pg_itr-1;
			
			if( pg_itr->page_addr == 
			    (void*) ( (ULONG)(prev_pg->page_addr) 
				      +  0x00001000 * prev_pg->page_count))
			{
				/*
			  	printf("Index: %u %#x == %#x\n", i, 
				(*page_addrs)[i],(*page_addrs)[i-1]);
			  	*/
				
			  	pg_itr->page_addr = (void*)( 
					  (ULONG) pg_itr->page_addr 
					  + 0x00001000);

	      			/* slap in a little meta-test ;-) */
		    		fail_unless( ( pg_itr->page_addr >
				(void*) ( (ULONG)prev_pg->page_addr 
				+ 0x00001000 * prev_pg->page_count)) , 
				         "Dirty page was generated in a \
					 non-increasing order\n");
		  	}
		}

		/* Although this could be done with a SET_PAGE_RANGE all the 
		 * time, since 1 page is a valid amount, this function is used 
		 * in two seperate test cases, one to test pmap_set_page_alloc,
		 * and one to test pagemap_set_page_range, we leave it up to 
		 * the calling test to indicate which case it is, and use that 
		 * case exclusively
		 */
		if(test_flag == SET_PAGE)
		{
			/* there should always only be 1 page in this case */
			fail_unless( (pg_itr->page_count == 0), 
			    "Multiple pages were requested set in setting up\
			     SET_PAGE test");
		  	
			uck_pmap_set_page(pagemap, pg_itr->page_addr,
			    UCK_PMAP_BMAPPOS_DEFAULT);
		  	
			/*
			printf("Page %#lX is now set to set\n", 
			pg_itr->page_addr);
			*/
		  
			fail_unless(uck_pmap_page_is_set(pagemap, 
			    pg_itr->page_addr, UCK_PMAP_BMAPPOS_DEFAULT), 
				"%#X was set set but shows up as clear", 
				pg_itr->page_addr);
		}
		else if(test_flag == SET_PAGE_RANGE)
		{
			/* need to add one to page count since it is the 
			 * number of pages after the first one
			 */
			/* printf("Setting range %#x %u : byte size %u \n", 
			 * pg_itr->page_addr, pg_itr->page_count+1, 
			 * (pg_itr->page_count+1) * page_size);
			 */
			uck_pmap_set_page_range(pagemap, pg_itr->page_addr, 
			    (pg_itr->page_count+1) * page_size,
			    UCK_PMAP_BMAPPOS_DEFAULT);
		}
	}
	
	/*
	printf("Done random\n");
	pagemap_foreach_set_page(pmap, print_set_page);
        printf("return random");
	printf("\n\n");
	*/
}


void 
check_set_pages(uck_pagemap_t pagemap, PageRef* set_pages)
{
	ULONG addr_itr;
	PageRef* pg_itr;
	ULONG i;

	/* make sure the marked pages all show up as set and none others do */
	
	/* printf("The last page is: %#lX\n", 
	 * pagemap_last_page_addr(pagemap)); 
	 */

	for( addr_itr = (ULONG) pagemap->base_addr, pg_itr = set_pages; 
	     addr_itr < uck_pmap_last_page_addr(pagemap);  
	     addr_itr += page_size)
	{
		
		if(addr_itr == (ULONG)(pg_itr->page_addr))
		{ 
			/* this is one of the randomly selected addresses */
			
			/*
			if(!pagemap_page_is_alloc)
			{
				printf("Dirty page %#X shows up as clear\n", 
				(ULONG)pg_itr->page_addr);
			}
			printf("\tChecking to ensure page range is set: %#X \
			== %#X , %u pgs\n", addr_itr, (ULONG)pg_itr->page_addr,
			pg_itr->page_count);
			*/
			
			/* We need to ensure that all pages in the range are 
			 * showing up as set
			 */
			i=0;
			do
			{
				/* printf("\t\tChecking that page %#X shows up\
				 	as set\n", addr_itr);
				*/
				fail_unless(uck_pmap_page_is_set(pagemap, 
				(void*)addr_itr, UCK_PMAP_BMAPPOS_DEFAULT), 
				"%#X was set but shows up as clear", addr_itr);
				addr_itr += page_size;
			}
			while(i++ < pg_itr->page_count);
			
			/* need to compensate for the increment that will take 
			 * place at the end of loop execution
			 */
			addr_itr -= page_size; 

			/* this range checked out, get the next range on 
			 * deck 
			 */
			pg_itr++;

		}
		else
		{
			/*
			printf("\tNext set range starts at %#x \n", 
			(ULONG)pg_itr->page_addr);
			printf("\tChecking to ensure page is clear: %#X\n", 
			addr_itr);
			*/
		 	fail_unless(!uck_pmap_page_is_set(pagemap, 
			    (void *) addr_itr, UCK_PMAP_BMAPPOS_DEFAULT), 
				"%#lX was never set but shows up as set", 
				addr_itr);
		}
	}
}


/* used to ensure (page-by-page) that the entire pagemap is empty */
void 
check_clear_pages(uck_pagemap_t pagemap)
{
	ULONG addr_itr;

	/* check and make sure no page is set */
	for(addr_itr = (ULONG) pagemap->base_addr; 
			addr_itr < uck_pmap_last_page_addr(pagemap); 
			addr_itr += page_size)
	{
		fail_unless(!uck_pmap_page_is_set(pagemap, (void *) addr_itr,
			UCK_PMAP_BMAPPOS_DEFAULT), 
                "Page addr %#lX is set and should be clear\n", addr_itr);
	}
}

/* 
 * this is a big test, it is going to stress test pagemap_set_page_alloc, 
 * IS_PAGE_DIRTY, and pagemap_set_page_free. Normally I would like to keep 
 * things seperate, but these three methods are fairly intertwined, verbose 
 * error messages should keep things straight
 */
START_TEST(test_set_page)
{
  	PageRef  *pages,
	         *pg_itr;   /* iterator to go thru the page reference list */
	ULONG i;

	/* populate the pagemap */
	set_random_pages(pagemap, &pages, SET_PAGE);


	/* make sure the marked all show up as set and none others do */
	check_set_pages(pagemap, pages);

	/* printf("Sweeeeeeet ... made it through the set test.\n"); */
	
	/* attempt to unmark all the set pages */
	for(i=0, pg_itr=pages; i<PAGE_COUNT; i++, pg_itr++)
	{
		//lprintf(LALLC, "About to clear %#X \n",pg_itr->page_addr);
		uck_pmap_clear_page(pagemap, pg_itr->page_addr,
		    UCK_PMAP_BMAPPOS_DEFAULT);
	}

	/* check that no page shows up as set */
	check_clear_pages(pagemap);

	/* WHEW! free the memory ... */
	free(pages);
}
END_TEST

PageRef *set_pages;
PageRef *dp_itr;

void record_page(void* p)
{
	(dp_itr++)->page_addr = p;
}

START_TEST(test_foreach_set_page)
{
	int i;
	PageRef *pages, *pg_itr;
	
	/* populate the Pagemap */
	set_random_pages(pagemap, &pages, SET_PAGE);

	/* set up globals */
	set_pages = malloc(PAGE_COUNT*sizeof(PageRef));
	memset(set_pages, 0x00, PAGE_COUNT*sizeof(PageRef));
	dp_itr = set_pages;

	/* record all set pages in set_pages */
	uck_pmap_foreach_set_page(pagemap, (void*)record_page,
	    UCK_PMAP_BMAPPOS_DEFAULT);
	
	/* page_addrs and set_pages should now be identical */
	for(i=0, pg_itr=pages, dp_itr=set_pages;
			i<PAGE_COUNT;
			i++, pg_itr++, dp_itr++)
	{
		/*
		 * lprintf(LALLC, "%#x == %#x\n", pg_itr->page_addr, 
		 * dp_itr->page_addr);
		 */
		
		fail_unless( (pg_itr->page_addr == dp_itr->page_addr), NULL);
		uck_pmap_clear_page(pagemap, pg_itr->page_addr,
		    UCK_PMAP_BMAPPOS_DEFAULT);
		
		/* lprintf(LALLC, "%#x set clear\n", pg_itr->page_addr); */
	}
	
	/* free the memory */
	free(pages);
	free(set_pages);
}
END_TEST

START_TEST(test_set_page_range)
{
	PageRef	*pages,
	        *pg_itr;   /* iterator to go thru the page reference list */
	ULONG i;

	/* populate the pagemap */
	set_random_pages(pagemap, &pages, SET_PAGE_RANGE);

	/* make sure all and only all pages that were set set are
	 * showing up as set
	 */
	check_set_pages(pagemap, pages);

	/* set all the set pages to clear
	 * printf("Sweeeeeeet ... made it through the set test.\n");
	 * attempt to unmark all the set pages
	 */
	for(i=0, pg_itr=pages; i<PAGE_COUNT; i++, pg_itr++)
	{
		uck_pmap_clear_page_range(pagemap, pg_itr->page_addr, 
		    (pg_itr->page_count+1) * page_size,
		    UCK_PMAP_BMAPPOS_DEFAULT);
	}
	
	/* check that no page shows up as set */
	check_clear_pages(pagemap);
	free(pages);

}
END_TEST

START_TEST(test_first_open_page)
{

	ULONG i;
  	void *curr_addr, *expected_addr;

	for (i = 0; i < PAGEMAP_NPAGES; i++) {

		expected_addr = (void *)((char *)pagemap->base_addr 
		    + ((1 << page_size_shift) * i));

		curr_addr = (void *)uck_pmap_first_clear_page(pagemap,
		    NULL, UCK_PMAP_BMAPPOS_DEFAULT);

		/* test */
		fail_unless(curr_addr == expected_addr, 
		    "Expected: %P, Received: %P (i: %d)",
		    curr_addr, expected_addr, i);

		uck_pmap_set_page(pagemap, curr_addr, UCK_PMAP_BMAPPOS_DEFAULT);
	}
}
END_TEST 

START_TEST(test_page_addr_align)
{

	ULONG addr_itr;

	/* Loop through every possible byte address between two page addresses 
	 */
	for(addr_itr = (ULONG) uck_pmap_base_address(pagemap) + 1;
			addr_itr < ((ULONG)uck_pmap_base_address(pagemap) + 
				uck_pmap_page_size(pagemap));
			addr_itr++)
	{
		
		/* check page_addr_bk_align */
		fail_unless(uck_pmap_page_addr_bk_align( (void *) addr_itr,
					pagemap->page_size_shift) 
				== uck_pmap_base_address(pagemap), 
				"uck_pmap_page_addr_bk_align(%#lX) == %#lX\n", 
				addr_itr, 
				uck_pmap_page_addr_bk_align( (void *) addr_itr,
					pagemap->page_size_shift));
		
		/* check page_addr_fwd_align */
		fail_unless( uck_pmap_page_addr_fwd_align((void *) addr_itr,
					pagemap->page_size_shift) 
				== (uck_pmap_base_address(pagemap) + 
				uck_pmap_page_size(pagemap)), 
				"page_addr_fwd_align(%#lX) == %#lX\n",
				addr_itr, uck_pmap_page_addr_fwd_align(
					(void *) addr_itr, 
					pagemap->page_size_shift));
	}
					
	/* check page_addr_bk_align on a page address */
	fail_unless(uck_pmap_page_addr_bk_align( (void *) addr_itr,
				pagemap->page_size_shift) == 
			uck_pmap_base_address(pagemap)
			+ uck_pmap_page_size(pagemap), 
			"uck_pmap_page_addr_bk_align(%#lX) == %#lX\n", 
			addr_itr, 
			uck_pmap_page_addr_bk_align((void *) addr_itr,
				pagemap->page_size_shift));
			
	
	/* check page_addr_fwd_align on a page address */
	fail_unless(uck_pmap_page_addr_fwd_align( (void *) addr_itr,
				pagemap->page_size_shift) 
			== uck_pmap_base_address(pagemap)
			+ (uck_pmap_page_size(pagemap)),
			"page_addr_fwd_align(%#lX) == %#lX\n",
			addr_itr, uck_pmap_page_addr_fwd_align(
				(void *)addr_itr,
				pagemap->page_size_shift));
}
END_TEST


Suite *
pagemap_suite (void)
{
	Suite *s = suite_create ("Pagemap");

  	/* 
   	 * add the Pagemap tests
	 */
	TCase *tc_pagemap = tcase_create ("Pagemap");
	suite_add_tcase(s, tc_pagemap);
	tcase_add_checked_fixture(tc_pagemap, setup_pagemap, 
			teardown_pagemap);
	
	/* actual pagemap unit tests */
	tcase_add_test(tc_pagemap, test_is_page_addr);
	tcase_add_test(tc_pagemap, test_page_addr_align);
	tcase_add_test(tc_pagemap, test_page_addr_utils);
	tcase_add_test(tc_pagemap, test_first_open_page);
	tcase_add_test(tc_pagemap, test_set_page);
	tcase_add_test(tc_pagemap, test_foreach_set_page);
	tcase_add_test(tc_pagemap, test_set_page_range);

	return s;
}

