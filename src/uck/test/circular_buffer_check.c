/******************************************************************************
 * File Name: circular_buffer_check.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   9/16/2004
 * Modified:  $Id: circular_buffer_check.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: Contains the unit tests for circular buffer 
 * 
 ******************************************************************************
 */
#include <circular_buffer.h>
#include <check.h>

/* The total amount of data to read and write, should be a multiple of 8 
 * as we'll use a buffer 1/8 the size to ensure lots of wrapping goodness
 * */
#define CB_DATA_SIZE 8192
#define CB_TEST_SIZE (CB_DATA_SIZE >> 3)

/*
 * Test fixture
 */
uck_circular_buffer_t core_cb;
char *pre_cb_data, *post_cb_data;

void 
cb_core_setup(void)
{
	char *pre;
	size_t i, lc, uc, num;

	core_cb = uck_cb_create(CB_TEST_SIZE);
	
	/* create some not so random data to diff */
	pre = pre_cb_data  = malloc(CB_DATA_SIZE);
	post_cb_data = malloc(CB_DATA_SIZE);

	/* loop to repeatedly fill in pre with the pattern [0-9][a-z][A-Z]*/
	for(i = 0; i< CB_DATA_SIZE;)
	{
		/* ascii value for [0-9] is 30-39 */
		for(num = 0; (num < 10) && (i < CB_DATA_SIZE); num++, i++)
			*pre++ = num + '0';

		/* ascii value for [a-z] is 97-122 */
		for(lc = 0; (lc < 26) && (i < CB_DATA_SIZE); lc++, i++)
			*pre++ = lc + 'a';
		
		/* ascii value for [A-Z] is 65-90 */
		for(uc = 0; (uc < 26) && (i < CB_DATA_SIZE); uc++, i++)
			*pre++ = uc + 'A';
	}
}

void 
cb_core_teardown(void)
{
	uck_cb_free(core_cb);
	free(pre_cb_data);
	free(post_cb_data);
}

/*
 * Test Utilities
 */
int pre_post_match(size_t range)
{
	char *pre, *post;
	size_t i;

	pre  = pre_cb_data;
	post = post_cb_data;
	
	for(i = 0 ; i < range; i++)
		if(*pre++ != *post++) return FALSE;

	return TRUE;
}

/* 
 * Creation test
 */
START_TEST(test_create_cb)
{
	uck_circular_buffer_t cb = uck_cb_create(CB_TEST_SIZE);
	
	/* test init stuff */
	fail_unless( uck_cb_empty(cb), "New cb not empty\n");
	fail_unless( uck_cb_capacity(cb) == CB_TEST_SIZE,
			"New list the wrong capacity\n");

	uck_cb_free(cb);
}
END_TEST

/*
 * Core tests
 */
START_TEST(test_read_write_cb)
{
	char *pre, *post;
	size_t total_wr, curr_max_wr, curr_wr, wr = 0;
	size_t total_rd, curr_max_rd, curr_rd, rd;
	

	total_rd=0; total_wr=0;
	pre = pre_cb_data; 
	post = post_cb_data;

	/* test read on empty buffer */
	fail_unless(uck_cb_read(core_cb, post, rand()%CB_TEST_SIZE, FALSE) == 0, 
			"empty buffer processed a read");

	/* test write on empty buffer */
	total_wr = uck_cb_write(core_cb, pre, CB_TEST_SIZE);
	fail_unless( total_wr == CB_TEST_SIZE, "Unable to fill empty buffer\n");
	pre += CB_TEST_SIZE; 
	
	/* test write on full buffer */
	fail_unless(uck_cb_write(core_cb, pre, (rand()%CB_TEST_SIZE)) == 0, 
			"full buffer processed a write");
	
	/* test read on full buffer */
	total_rd = uck_cb_read(core_cb, post, CB_TEST_SIZE, FALSE);
	fail_unless(total_rd == CB_TEST_SIZE, "Unable to empty full buffer\n");
	post += CB_TEST_SIZE;

	/* ensure that buffer shows empty again */
	fail_unless( uck_cb_empty(core_cb), "cb not empty\n");
	fail_unless(uck_cb_read(core_cb, post, (rand()%CB_TEST_SIZE), FALSE) 
			== 0, 
			"empty buffer processed a read");
	
	/* Interleave reads and writes until all data has been stored in the 
	 * buffer and retreived into post
	 */
	while(total_wr < CB_DATA_SIZE)
	{
		/* Most we could right is total buffer
		 * capacity - current amount of data
		 */
		curr_max_wr = CB_TEST_SIZE - (total_wr - total_rd); 
		

		/* pick a random amount and 
		 * ensure we don't exceed the end of data */
		curr_wr = rand()%curr_max_wr;
		curr_wr = (curr_wr < (CB_DATA_SIZE - total_wr)) 
			? curr_wr : (CB_DATA_SIZE - total_wr);
		
		
		/* now write some in and read some out */
		wr = uck_cb_write(core_cb, pre, curr_wr);
		fail_unless( curr_wr == wr,
		    "Write of %d that would not exceed buffer with %d left failed\n",
		    wr, curr_max_wr);

		total_wr += curr_wr;
		pre += curr_wr;
	
		curr_max_rd = total_wr - total_rd;
		curr_rd = rand() % curr_max_rd;
		fail_unless( curr_rd == (rd = uck_cb_read(core_cb, post, curr_rd, FALSE) ),
				"Read that would not exceed buffered amount failed\n");
		total_rd += curr_rd;
		post += curr_rd;

		if(total_rd == total_wr)
			fail_unless( uck_cb_empty(core_cb), "cb not empty\n");
		else
			fail_unless( uck_cb_size(core_cb) == (total_wr - total_rd), 
					"cb_size is wrong\n");
	}

	/* may be one last read */
	fail_unless(total_rd <= total_wr, "Bug in unit test genius\n");
	if(total_rd < total_wr)
		total_rd += uck_cb_read(core_cb, post, total_wr - total_rd, FALSE);
	
	/* should be empty now */
	fail_unless( uck_cb_empty(core_cb), "cb not empty\n");

	/*
	 * final test, make sure pre and post match up
	 */
	fail_unless(pre_post_match(CB_DATA_SIZE), "Data corrupted in buffering\n");
}
END_TEST

START_TEST(test_read_peek_cb)
{
	char *post, *pre;
	pre = pre_cb_data;
	post = post_cb_data;

	/* fill the buffer */
	uck_cb_write(core_cb, pre, CB_TEST_SIZE);
	pre += CB_TEST_SIZE;

	/* read w/peek */
	uck_cb_read(core_cb, post, CB_TEST_SIZE, TRUE);
	fail_unless(uck_cb_full(core_cb), "Read with peek was destructive\n");

	/* read w/o peek */
	uck_cb_read(core_cb, post, CB_TEST_SIZE, FALSE);
	fail_unless(uck_cb_empty(core_cb), "Read without peek failed\n");
	
	/*
	 * final test, make sure pre and post match up
	 */
	fail_unless(pre_post_match(CB_TEST_SIZE), "Data corrupted in buffering\n");
}
END_TEST

START_TEST(test_size_cb)
{
	char *post, *pre;
	pre = pre_cb_data;
	post = post_cb_data;
	
	/* half-fill the buffer */
	uck_cb_write(core_cb, pre, CB_TEST_SIZE>>1);
	pre += (CB_TEST_SIZE>>1);
	fail_unless(uck_cb_size(core_cb) == (CB_TEST_SIZE>>1), 
			"size calced wrong\n");

	/*fill, half-empty and fill to wrap the pointers*/
	uck_cb_write(core_cb, pre, CB_TEST_SIZE>>1);
	pre += (CB_TEST_SIZE>>1);
	fail_unless(uck_cb_size(core_cb) == CB_TEST_SIZE, 
			"size calced wrong\n");

	uck_cb_read(core_cb, post, CB_TEST_SIZE>>1,FALSE);
	post += (CB_TEST_SIZE>>1);
	fail_unless(uck_cb_size(core_cb) == (CB_TEST_SIZE>>1), 
			"size calced wrong\n");
	
	uck_cb_write(core_cb, pre, CB_TEST_SIZE>>1);
	pre += (CB_TEST_SIZE>>1);
	fail_unless(uck_cb_size(core_cb) == CB_TEST_SIZE, 
			"Size calculated wrong %d == %d\n", uck_cb_size(core_cb), CB_TEST_SIZE);
}
END_TEST

Suite *
cb_suite (void)
{
	Suite *s = suite_create ("Circular Buffer");

	/* Add the creation test */
	TCase *tc_create_cb = tcase_create("create_cb");
	suite_add_tcase(s, tc_create_cb);
	tcase_add_test(tc_create_cb, test_create_cb);

	/* Add normal execution tests */
	TCase *tc_core_cb = tcase_create("core_cb");
	suite_add_tcase(s, tc_core_cb);
	tcase_add_checked_fixture(tc_core_cb, cb_core_setup, cb_core_teardown);
	tcase_add_test(tc_core_cb, test_read_write_cb);
	tcase_add_test(tc_core_cb, test_read_peek_cb);
	tcase_add_test(tc_core_cb, test_size_cb);

	return s;
}
