/*
 * $Id: pq_check.c 3486 2005-06-17 19:17:46Z jruscio $
 */
/******************************************************************************
* File Name: pq_check.c
* Author:    Joseph Ruscio
* Created:   11/03/2003
* 
* Description: For a detailed module description refer to pq_check.h
* 
*******************************************************************************
* Copyright (C) 2003  Joseph Ruscio  http://csrl.cs.vt.edu
******************************************************************************/
#include <time.h>
#include <check.h>
#include <uck_check.h>
#include <priority_queue.h>
#include "int_data.h"

#define PQ_TEST_SIZE 1024


/*
 * The Creation Tests
 */

START_TEST(test_create_pq)
{
	uck_priority_queue_t pq = uck_pq_create(less_than, eq_to);

  	/* make sure the list is non-null */
  	fail_unless(pq != NULL, "new_priority_queue returned a NULL pointer");
 
	/* make sure it is empty */
	fail_unless(uck_pq_remove_next(pq) == NULL, "Empty queue returns non-NULL item");
	
	uck_pq_free(pq);

}
END_TEST

/*
 * The Core tests
 */

/* The test fixture */
uck_priority_queue_t core_pq;

static void
core_setup(void)
{
	core_pq = uck_pq_create(less_than, eq_to);
}

static void
core_teardown(void)
{
	uck_pq_free(core_pq);
}

/* The unit tests */
START_TEST(test_insert_remove_next_pq)
{
	int i;
	int *val;
	int *prev_elem;
	int *curr_elem;
	int *exam_elem;
	
	/* seed rand() so we get different case everytime test runs */
	//srand(time(NULL));

	//printf("\n");

	/* insert PQ_TEST_SIZE items in the queue */
	for( i = 0 ; i < PQ_TEST_SIZE ; i++ )
	{
		val = malloc(sizeof(int));
		*val = (rand()%32000)+1;
		
		//printf( "Inserting %d\n", *val);
	  	
		uck_pq_insert(core_pq, (void *)val);
		
		//printf("Current list:\n");
		//uck_pq_dump_list(core_pq, print_queue_int);
		//printf("\n");
		 
	}

	//printf("Final list:\n");
	//uck_pq_dump_list(core_pq, print_queue_int);
	

	i=0;
	prev_elem = (int*) uck_pq_remove_next(core_pq);
	
	//printf("\n\nRemoved %d element: %d\n", i, *prev_elem);

	for( i = 1 ; i < PQ_TEST_SIZE ; i++ )
	{
		exam_elem = (int*) uck_pq_examine_next(core_pq);
		curr_elem = (int*) uck_pq_remove_next(core_pq);

		/* should not be NULL */
		fail_unless(exam_elem != NULL, "examine_next returns a NULL value");
		fail_unless(curr_elem != NULL, "remove_next returns a NULL value");

		/* test that examine didn't actually remove the element */
		fail_unless(exam_elem == curr_elem, NULL);

		//printf("Removed %d element: %d\n", i, *curr_elem);
		
		/* test that items are in order */
		fail_unless(*prev_elem <= *curr_elem, "Elements in the queue out of order");
		free(prev_elem);
		prev_elem = curr_elem;
	}

	free(prev_elem);

}
END_TEST

START_TEST(test_remove_elem_pq)
{
	int e1 = 1;
	int e2 = 2;
	int e3 = 3;
	int e4 = 4;
	int e5 = 5;
	int e6 = 6;

	/* the test fixture should be an empty queue right now */
	fail_unless(uck_pq_remove_next(core_pq) == NULL, NULL);

	/* add six items, remove two, and ensure that there 
	 * are only the proper four remaining, in the correct order
	 */
  	uck_pq_insert(core_pq, &e1);	
  	uck_pq_insert(core_pq, &e4);	
 	uck_pq_insert(core_pq, &e2);	
  	uck_pq_insert(core_pq, &e5);	
  	uck_pq_insert(core_pq, &e3);	
	uck_pq_insert(core_pq, &e6);

	uck_pq_remove(core_pq, &e2);
	uck_pq_remove(core_pq, &e4);

	fail_unless( *((int*)uck_pq_remove_next(core_pq)) == e1, NULL);
	fail_unless( *((int*)uck_pq_remove_next(core_pq)) == e3, NULL);
	fail_unless( *((int*)uck_pq_remove_next(core_pq)) == e5, NULL);
	fail_unless( *((int*)uck_pq_remove_next(core_pq)) == e6, NULL);

	/* queue should be empty now */
	fail_unless(uck_pq_remove_next(core_pq) == NULL, NULL);
}
END_TEST

DECLARE_SUITE_FUNC(pq_suite);

Suite *
pq_suite (void)
{
	Suite *s = suite_create ("Priority Queue");

	/* add the creation tests */
	TCase *tc_create_pq = tcase_create ("Create_PQ");
  	suite_add_tcase (s, tc_create_pq);
  	tcase_add_test (tc_create_pq, test_create_pq);

	/* add the normal execution tests */
	TCase *tc_core_pq = tcase_create ("Core_PQ");
	suite_add_tcase (s, tc_core_pq);
	tcase_add_checked_fixture(tc_core_pq, core_setup, core_teardown);
	tcase_add_test (tc_core_pq, test_insert_remove_next_pq);
	tcase_add_test (tc_core_pq, test_remove_elem_pq);

	/* add the boundary condition tests */
	
	/* add the deletion test */

	return s;
}

