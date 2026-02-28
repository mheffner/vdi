
/*
 * $Id: hashbin_check.c 3886 2005-07-19 16:13:49Z jruscio $
 */

/*
gcc -pedantic -o hashlist -DCHECK -g3 -ggdb -DDEBUG -fno-inline -Wall \
	-I../include/noarch hashlist.c hashlist_t.c ../src/hashlist.c \
	../src/hash_table.c ../src/hash_function.c -lm -lcheck 2>&1 | head -n10
valgrind -v --leak-check=yes --tool=memcheck ./hashlist
gdb ./hashlist
*/

#include <math.h>
#include <time.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>

#include <check.h>

#include <uck_check.h>
#include "uck_hashbin.h"
#include "linklist.h"

#define HL_PASS 4
#define HL_HASH_SIZE (1 << 13)	/* 8k */

#define HL_LISTS   1000
#define HL_LISTS_E 100

#define DEBUG_IF 0

enum{LESS_THEN, GREATER_THEN, BIN_COUNT};

/* This should be an odd number */
#define MAX_ELEM_COUNT 1025
#define MAX_MOVETO_COUNT (MAX_ELEM_COUNT >> 2)
#define MAX_BIN_ELEM_COUNT (MAX_ELEM_COUNT >> 1)
#define MAX_ELEM_INITIAL_VALUE (MAX_ELEM_COUNT << 3)

/* even numbers in LESS_THEN, odds in GT */
#define INITIAL_BIN(x) ( (x) % BIN_COUNT )
#define NOT_INITIAL_BIN(x) ( (1+x) % BIN_COUNT )

struct hb_test
{
	intptr_t key;
	int data;
};

static int
comp_lt(void *x, void *y)
{
	struct hb_test *hb_elem_x, *hb_elem_y;

	hb_elem_x = (struct hb_test *)x;
	hb_elem_y = (struct hb_test *)y;

	return (hb_elem_x->data < hb_elem_y->data);
}

static int
comp_gt(void *x, void *y)
{
	struct hb_test *hb_elem_x, *hb_elem_y;

	hb_elem_x = (struct hb_test *)x;
	hb_elem_y = (struct hb_test *)y;

	return (hb_elem_x->data > hb_elem_y->data);
}

static uck_hb_id_t   ids[BIN_COUNT] = {LESS_THEN, GREATER_THEN};
static uck_comp_lt_t* lts[BIN_COUNT] = {comp_lt, comp_gt};

static void
hb_check_bins(uck_hb_t hb)
{
	uck_hb_bi_t *hbi;
	int prev;
	struct hb_test *curr;

	prev = -1;
	for(hbi = uck_hb_bin_iter_create(hb, LESS_THEN, UCK_ITER_FWD);
			!UCK_ITER_ISDONE(hbi);
			hbi = UCK_ITER_NEXT(hbi)){

		curr = UCK_ITER_DATA(hbi);

		fail_unless(curr->data >= prev, "LT list out of order "
				"(%d < %d)", prev, curr->data);

		prev = curr->data;
	}

	prev = -1;
	for(hbi = uck_hb_bin_iter_create(hb, GREATER_THEN, UCK_ITER_REV);
			!UCK_ITER_ISDONE(hbi);
			hbi = UCK_ITER_NEXT(hbi)){

		curr = UCK_ITER_DATA(hbi);

		fail_unless(curr->data >= prev, "LT list out of order "
				"(%d < %d)", prev, curr->data);

		prev = curr->data;
	}
}

static uck_hb_t hb;

static void
hb_setup(void)
{
	hb = uck_hb_create(HL_HASH_SIZE, ids, lts, BIN_COUNT, TRUE);
}

static void
hb_teardown(void)
{
	uck_hb_bi_t *bin_it;
	void *ptr;

	bin_it = uck_hb_bin_iter_create(hb, LESS_THEN, UCK_ITER_FWD);
	if(NULL != bin_it){
		do{
			bin_it = UCK_ITER_REMOVE(bin_it, &ptr);
			free(ptr);
		}while(!UCK_ITER_ISDONE(bin_it));
	}

	bin_it = uck_hb_bin_iter_create(hb, GREATER_THEN, UCK_ITER_FWD);
	if(NULL != bin_it){
		do{
			bin_it = UCK_ITER_REMOVE(bin_it, &ptr);
			free(ptr);
		}while(!UCK_ITER_ISDONE(bin_it));
	}

	uck_hb_free(hb);
}

static void
hb_load_hashbin(void)
{
	intptr_t pass;
	struct hb_test *test_entry_1;
	int lens[BIN_COUNT];
	int i;

	memset(lens, 0, sizeof(lens));

	/* randomly insert a ton of data into random bins */
	for (pass = 1; pass < MAX_ELEM_COUNT; pass++) {
		test_entry_1 = malloc(sizeof(struct hb_test));
		test_entry_1->key = pass;
		test_entry_1->data = rand() % MAX_ELEM_INITIAL_VALUE;

		uck_hb_insert(hb, INITIAL_BIN(pass), (void *)(&pass),
				sizeof(pass), test_entry_1);
		lens[INITIAL_BIN(pass)]++;
	}

	for (i = 0; i < BIN_COUNT; i++)
		fail_if(uck_hb_bin_length(hb, i) != lens[i],
		    "Invalid bin length for %d (want: %d, got %d)",
		    i, lens[i], uck_hb_bin_length(hb, i));
}

/* Create a massive number of entries, and read them out sequentially. */
START_TEST(hb_remove)
{
	intptr_t pass;
	struct hb_test *test_entry_1;
	void *data;


	hb_load_hashbin();

	fail_if(uck_hb_length(hb) != MAX_ELEM_COUNT - 1,
	    "Wrong element count (want: %d, got: %d)",
	    MAX_ELEM_COUNT - 1, uck_hb_length(hb));

	for (pass = 1; pass < MAX_ELEM_COUNT; pass++) {
		uck_hb_remove(hb, (void *)(&pass), sizeof(pass), &data);
		test_entry_1 = (struct hb_test *) data;

		fail_unless(test_entry_1->key == pass,
				"Remove returned wrong data (%d == %d)",
				pass, test_entry_1->key);
		free(test_entry_1);

		/* after each remove, the bins should be ordered properly */
		hb_check_bins(hb);
	}

	/* test for clear functionality...this actually tests both
	 * bin and full clear..
	 */
	hb_load_hashbin();

	uck_hb_clear(hb);

	fail_if(uck_hb_length(hb) != 0,
	    "Failed to clear hashbin, still at size %d",
	    uck_hb_length(hb));
}
END_TEST

static void
hb_iter_delete_random(uck_hb_id_t bin_id, int bin_size)
{
	void *data;
	uck_hb_bi_t *bin_it;
	int i, x;

	bin_it = uck_hb_bin_iter_create(hb, bin_id, UCK_ITER_FWD);
	fail_if(NULL == bin_it);

	x = rand() % bin_size;

	for(i = 0; (i < x) && !UCK_ITER_ISDONE(bin_it); i++){
		bin_it = UCK_ITER_NEXT(bin_it);
	}

	fail_unless(x == i);
	fail_if(NULL == bin_it);

	bin_it = UCK_ITER_REMOVE(bin_it, &data);
	fail_if(NULL == data);
	free(data);

	/* only can be NULL if it was the last one */
	fail_if((NULL == bin_it) && (x < (bin_size-1)));

	if(NULL != bin_it){
		UCK_ITER_FINISH(bin_it);
	}
}

START_TEST(hb_remove_iter)
{
	intptr_t pass;
	struct hb_test *test_entry_1;
	uck_hb_bi_t *bin_lt, *bin_gt;

	/* check empty iterator */
	bin_lt = uck_hb_bin_iter_create(hb, LESS_THEN, UCK_ITER_FWD);
	fail_unless(UCK_ITER_ISDONE(bin_lt));

	hb_load_hashbin();

	/* try removing the first element in sequence */
	bin_lt = uck_hb_bin_iter_create(hb, LESS_THEN, UCK_ITER_FWD);
	fail_if(NULL == bin_lt);

	bin_lt = UCK_ITER_REMOVE(bin_lt, (void **) &test_entry_1);
	free(test_entry_1);
	fail_if(NULL == bin_lt);
	fail_if(NULL == test_entry_1);
	UCK_ITER_FINISH(bin_lt);

	/* sanity check */
	hb_check_bins(hb);

	/* try removing the last element in sequence */
	bin_gt = uck_hb_bin_iter_create(hb, GREATER_THEN, UCK_ITER_FWD);
	fail_if(NULL == bin_gt);

	for(pass = 0; (pass < (MAX_BIN_ELEM_COUNT-1)) && !UCK_ITER_ISDONE(bin_gt);
			pass++){
		bin_gt = UCK_ITER_NEXT(bin_gt);
	}

	fail_if(NULL == bin_gt);
	fail_unless(pass == (MAX_BIN_ELEM_COUNT-1),
			"Remove stopped short (%d == %d", pass,
			(MAX_BIN_ELEM_COUNT-1));

	bin_gt = UCK_ITER_REMOVE(bin_gt, (void **) &test_entry_1);
	free(test_entry_1);
	fail_unless(NULL == bin_gt);
	fail_if(NULL == test_entry_1);

	/* sanity check */
	hb_check_bins(hb);

	/* try removing all elements */
	bin_gt = uck_hb_bin_iter_create(hb, GREATER_THEN, UCK_ITER_FWD);
	for(pass = 0; (pass < (MAX_BIN_ELEM_COUNT)) && !UCK_ITER_ISDONE(bin_gt);
			pass++){
		bin_gt = UCK_ITER_REMOVE(bin_gt, (void **) &test_entry_1);
		free(test_entry_1);
	}

	fail_unless(NULL == bin_gt);
	fail_unless(pass == (MAX_BIN_ELEM_COUNT-1),
			"Remove stopped short (%d == %d", pass,
			(MAX_BIN_ELEM_COUNT-1));

	/* sanity check */
	hb_check_bins(hb);

	/* remove two random elements */
	hb_iter_delete_random(LESS_THEN, MAX_BIN_ELEM_COUNT - 1);
	hb_check_bins(hb);
	hb_iter_delete_random(LESS_THEN, MAX_BIN_ELEM_COUNT - 2);
	hb_check_bins(hb);
}
END_TEST

/* Create N lists of X elements, rotate them and check values. */
START_TEST(hb_find_update)
{
	intptr_t pass;
	struct hb_test *test_entry_1;
	void *ptr;

	CD("\nAbout to load the bins\n");
	hb_load_hashbin();
	CD("Loaded the bins\n");

	CD("About to check the bins\n");
	hb_check_bins(hb);
	CD("Checked the bins\n");

	/* update the state of each element, should simulate LRU
	 * style rotation
	 */
	for (pass = 1; pass < MAX_ELEM_COUNT; pass++) {
		fail_if(0 > uck_hb_find(hb, (void *) &pass, sizeof(pass),
					&ptr));
		fail_if(NULL == ptr);
		test_entry_1 = (struct hb_test*) ptr;
		fail_unless(test_entry_1->key == pass,
				"Remove returned wrong data (%d == %d)",
				pass, test_entry_1->key);
		test_entry_1->data += MAX_ELEM_INITIAL_VALUE;
		fail_if(0 > uck_hb_lock_for_update(hb, (void *) &pass,
					sizeof(pass)));
		fail_if(0 > uck_hb_update(hb, (void *) &pass, sizeof(pass)));
	}

	/* verify we're kosher */
	hb_check_bins(hb);

}
END_TEST

START_TEST(hb_moveto)
{
	intptr_t i;
	intptr_t key;

	hb_load_hashbin();

	/* randomly move a bunch of entries from one bin to another */
	for(i=0; i < MAX_MOVETO_COUNT; i++){
		key = rand() % MAX_ELEM_COUNT;
		if(0 == key){
			fail_unless( -1 == uck_hb_lock_for_moveto(hb,
						(void *) &key, sizeof(key)));
		} else {
			fail_if(-1 == uck_hb_lock_for_moveto(hb, (void *) &key,
						sizeof(key)));
			uck_hb_moveto(hb, NOT_INITIAL_BIN(key), (void *) &key,
					sizeof(key));
		}
	}

	/* verify we're kosher */
	hb_check_bins(hb);

	/* move some entries to the same bin */
	for(i = 0; i < MAX_MOVETO_COUNT; i++){
		key = rand() % MAX_ELEM_COUNT;
		if(0 == key){
			fail_unless( -1 == uck_hb_lock_for_moveto(hb,
						(void *) &key, sizeof(key)));
		} else {
			fail_if(-1 == uck_hb_lock_for_moveto(hb, (void *) &key,
						sizeof(key)));
			uck_hb_moveto(hb, INITIAL_BIN(key), (void *) &key,
					sizeof(key));
		}
	}

	/* verify we're kosher */
	hb_check_bins(hb);

}
END_TEST

START_TEST(hb_moveto_iter)
{
	uck_hb_bi_t *lt, *gt;
	struct hb_test *test_entry;

	hb_load_hashbin();

	/* move all odd entries into gt, and all even entries into lt */
	lt = uck_hb_bin_iter_create(hb, LESS_THEN, UCK_ITER_FWD);
	do{
		test_entry = UCK_ITER_DATA(lt);
		fail_if(NULL == test_entry);

		if(test_entry->data % 2){
			lt = UCK_ITER_MOVETO(lt, GREATER_THEN);
			continue;
		}

		lt = UCK_ITER_NEXT(lt);

	}while(!UCK_ITER_ISDONE(lt));

	/* verify we're kosher */
	hb_check_bins(hb);

	gt = uck_hb_bin_iter_create(hb, GREATER_THEN, UCK_ITER_FWD);
	do{
		test_entry = UCK_ITER_DATA(gt);
		fail_if(NULL == test_entry);

		if(!(test_entry->data % 2)){
			gt = UCK_ITER_MOVETO(gt, LESS_THEN);
			continue;
		}

		gt = UCK_ITER_NEXT(gt);

	}while(!UCK_ITER_ISDONE(gt));

	/* verify we're kosher */
	hb_check_bins(hb);

	for( lt = uck_hb_bin_iter_create(hb, LESS_THEN, UCK_ITER_FWD);
			!UCK_ITER_ISDONE(lt);
			lt = UCK_ITER_NEXT(lt)){
		test_entry = UCK_ITER_DATA(lt);
		fail_if((test_entry->data %2));
	}

	for( gt = uck_hb_bin_iter_create(hb, GREATER_THEN, UCK_ITER_FWD);
			!UCK_ITER_ISDONE(gt);
			gt = UCK_ITER_NEXT(gt)){
		test_entry = UCK_ITER_DATA(gt);
		fail_if(!(test_entry->data %2));
	}
}
END_TEST

DECLARE_SUITE_FUNC(hashbin_suite);

Suite * hashbin_suite(void)
{
	Suite *s = suite_create("hashbin");

	TCase *tc_hb;
	tc_hb = tcase_create("Hashbin");
	tcase_add_checked_fixture(tc_hb, hb_setup, hb_teardown);
	tcase_set_timeout(tc_hb, 30);
	tcase_add_test(tc_hb, hb_find_update);
	tcase_add_test(tc_hb, hb_remove);
	tcase_add_test(tc_hb, hb_remove_iter);
	tcase_add_test(tc_hb, hb_moveto);
	tcase_add_test(tc_hb, hb_moveto_iter);

	suite_add_tcase(s, tc_hb);

	return s;
}
