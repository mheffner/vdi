/******************************************************************************
 * File Name: bst_check.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   10/24/2004
 * Modified:  $Id: bst_check.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description:Unit tests for binary_tree, a binary search tree implementation 
 * 
 ******************************************************************************
 */
#include <stdlib.h>
#include <check.h>
#include "int_data.h"
#include <binary_tree.h>


#define BST_TEST_SIZE 16 


/*
 * The Creation Tests
 */

START_TEST(test_create_bst)
{
	uck_bst_t bst = uck_bst_create(less_than, eq_to);

  	/* make sure the list is non-null */
  	fail_unless(bst != NULL, "bst_create returned a NULL pointer");
 
	/* make sure it is empty */
	fail_unless(uck_bst_extract_min(bst) == NULL, 
			"Empty bst returns non-NULL item");

	/* delete it */
	uck_bst_free(bst);
}
END_TEST

/*
 * The Core tests
 */

/* The test fixture */
uck_bst_t core_bst;
int test_data[BST_TEST_SIZE];

void 
bst_core_setup(void)
{
	int i;
	int *rand_int;

	/* create the bst */
	core_bst = uck_bst_create(less_than, eq_to);

	/* populate it */
	for(i = 0; i < BST_TEST_SIZE; i++)
	{
		rand_int = malloc(sizeof(int));
		*rand_int = rand()%359;

		/* insert it into the tree */
		uck_bst_insert(core_bst, rand_int);
		
		/*
		printf("Inserted %d \n", *rand_int);
		uck_bst_dump_tree(core_bst, print_int);
		*/

		/* insert it into the test data array */
		test_data[i] = *rand_int;
	}

	/* sort our copy of the data */
	qsort(test_data, BST_TEST_SIZE, sizeof(int), compare);
}

void 
bst_core_teardown(void)
{
	uck_bst_free(core_bst);
}

START_TEST(test_insert_bst)
{
	int i;
	int *min;

	/* 
	 * The test of correctness is that data was sorted while inserted
	 * and none was lost
	 */
	for(i = 0; i < BST_TEST_SIZE; i++)
	{
		/* meta_test */
		if(i < (BST_TEST_SIZE-1))
		{
			fail_unless((test_data[i] <= test_data[i+1]), 
				"qsort failed: (d[%d]:%d <= d[%d]:%d)", i, 
				test_data[i], i+1, test_data[i+1]);
		}

		min = uck_bst_extract_min(core_bst);
	
		/*
		if(min != NULL)
		{
			printf("Extracted %d\n", *min);
			uck_bst_dump_tree(core_bst, print_int);
		}
		*/
			
		fail_unless((min!=NULL), "Null value returned for "
				"d[%d] = %d element", i, test_data[i]);

		fail_unless( (*min == test_data[i]), "Incorrect ordering of"
				" elements in bst: (%d == d[%d]:%d)", *min,
				i, test_data[i]);

		free(min);
	}

	/* test empty */
	min = uck_bst_extract_min(core_bst);
	fail_unless((min == NULL), "Non-NULL return value from empty bst");
	
}
END_TEST

START_TEST(test_search_bst)
{
	int i;
	int *found;
	int not_found;


	/* test that we can search each item and not find it ++ */
	for(i=0; i < BST_TEST_SIZE; i++)
	{
		/* first search for the item we should find */
		found = uck_bst_search(core_bst, &test_data[i]);

		fail_unless((found != NULL), "NULL return from "
				"search for item in tree d[%d]:%d",
				i, test_data[i]);
		
		fail_unless((*found == test_data[i]), "Incorrect item "
				"returned by search (%d == d[%d]:%d\n",
				*found, i, test_data[i]);

		/* 
		 * now use a simple permute to create an item not in the
		 * tree and ensure that search returns NULL
		 */
		if(test_data[i+1] != test_data[i]+1)
		{
			not_found = test_data[i]+1;
			found = uck_bst_search(core_bst, &not_found);

			/* Need to wrap this test to avoid derefrencing
			 * a NULL pointer on the success case
			 */
			if(found != NULL)
			{
				fail_unless((found == NULL), "item not in the tree "
					"found (%d == %d)", not_found, *found);
			}
		}
	}
}
END_TEST

Suite *
bst_suite (void)
{
	Suite *s = suite_create ("Binary Search Tree");

	/* add the creation tests */
	TCase *tc_create_bst = tcase_create ("Create_BST");
  	suite_add_tcase (s, tc_create_bst);
  	tcase_add_test (tc_create_bst, test_create_bst);

	/* add the normal execution tests */
	TCase *tc_core_bst = tcase_create ("Core_BST");
	suite_add_tcase (s, tc_core_bst);
	tcase_add_checked_fixture(tc_core_bst, bst_core_setup, 
			bst_core_teardown);
	tcase_add_test (tc_core_bst, test_insert_bst);
	tcase_add_test (tc_core_bst, test_search_bst);


	return s;
}
