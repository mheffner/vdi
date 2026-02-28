/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: rbtree_check.c 3799 2005-07-12 20:22:12Z jruscio $
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <check.h>

#include <ctypes.h>
#include <uck_config.h>
#include <uck_assert.h>
#include <uck_check.h>

#include <interval_data.h>
#include "rbtree.h"
#include "inttree.h"

#define RBTREE_TESTSIZE		5024
#define RBTREE_TESTSIZE2	512

static
int rbtree_cmp(const void *a, const void *b)
{
	int _a = *(const int *)a, _b = *(const int *)b;

	return (_a < _b) ? -1 : (_a == _b ? 0 : 1);
}

static void
action(void *data)
{
	static int last = -1;

	fail_unless (last == -1 ||
	    *(int *)data >= last,
	    "In-order action didn't work");
	last = *(int *)data;
}

START_TEST(rbtree_check)
{
	uck_rbtree_t tree;
	uck_rbtree_iter_t ti;
	int testint[RBTREE_TESTSIZE];
	int i, last, count;
	int t, r;

#ifndef CHECK_DEBUG
	srandom(time(NULL));
#endif

	tree = uck_rbtree_create(rbtree_cmp);

	for (i = 0; i < RBTREE_TESTSIZE; i++)
		testint[i] = i;

	for (i = 0; i < RBTREE_TESTSIZE; i++) {
		r = random() % RBTREE_TESTSIZE;
		t = testint[i];
		testint[i] = testint[r];
		testint[r] = t;
	}
		
	
	for (i = 0; i < RBTREE_TESTSIZE; i++)
		fail_unless(
			uck_rbtree_insert(tree, &testint[i]) == &testint[i],
			    "Couldn't insert");

	fail_unless(uck_rbtree_nelems(tree) == RBTREE_TESTSIZE,
		"rbtree reported too few elements (%d)",
			uck_rbtree_nelems(tree));
	
	fail_unless(*(int *)uck_rbtree_min(tree) == 0,
	    "Min failed");
	fail_unless(*(int *)uck_rbtree_max(tree) == RBTREE_TESTSIZE - 1,
	    "Max failed");

	last = -1;
	count = 0;
	ti = uck_rbtree_iter_start(tree, UCK_RBTREE_INORDER);	
	while (ti != NULL) {
		fail_unless(last == -1 ||
			*(int *)uck_rbtree_iter_data(ti) >= last,
			"In-order traversal came up bad (last: %d, curr: %d)",
				last, *(int *)uck_rbtree_iter_data(ti));
		last = *(int *)uck_rbtree_iter_data(ti);
		ti = uck_rbtree_iter_next(ti);
		count++;
	}
	fail_unless(count == RBTREE_TESTSIZE,
		"Count not equal to testsize (count: %d, testsize: %d)",
			count, RBTREE_TESTSIZE);

	for (i = 0; i < RBTREE_TESTSIZE; i++)
		if (testint[i] != *(int *)uck_rbtree_find(tree, &testint[i]))
			printf("finding: %d (got %d)\n",
			    testint[i],
			    *(int *)uck_rbtree_find(tree, &testint[i]));

	for (i = 0; i < RBTREE_TESTSIZE; i++) {
		void *a = uck_rbtree_delete(tree, &testint[i]);
		fail_unless(a == &testint[i],
			    "Couldn't delete node");
	}

	fail_unless(uck_rbtree_nelems(tree) == 0,
		"rbtree not empty (%d)",
			uck_rbtree_nelems(tree));

	ti = uck_rbtree_iter_start(tree, UCK_RBTREE_INORDER);
	fail_unless(ti == NULL,
		"In-order traversal on empty list didn't return NULL");

	fail_unless(uck_rbtree_insert(tree, &testint[0]) == &testint[0],
	    "Couldn't add one");

	ti = uck_rbtree_iter_start(tree, UCK_RBTREE_INORDER);
	fail_unless(ti != NULL,
	    "Failed to iterate list size of 1");
	fail_unless((ti = uck_rbtree_iter_next(ti)) == NULL,
	    "More than one element in list?");

#if 0
	/* add another */
	ti = uck_rbtree_iter_start(tree, UCK_RBTREE_INORDER);

	uck_rbtree_insert(tree, &testint[1]);

	/* this should abort */
	ti = uck_rbtree_iter_next(ti);
#endif

	uck_rbtree_apply(tree, action, UCK_RBTREE_INORDER);

	for (i = 0; i < RBTREE_TESTSIZE; i++)
		fail_unless(
			uck_rbtree_insert(tree, &testint[i]) == &testint[i],
			    "Couldn't insert");

	uck_rbtree_clear(tree);

	fail_unless(uck_rbtree_nelems(tree) == 0,
	    "Didn't clear");

	/* try on empty tree */
	uck_rbtree_clear(tree);

	uck_rbtree_destroy(tree);
}
END_TEST

struct rbtree_withup_node {
	int num;
	int lsize, rsize;	/* size of subtree */
};

static int
rbtree_withup_cmp(const void *a, const void *b)
{
	const struct rbtree_withup_node *_a;
	const struct rbtree_withup_node *_b;

	_a = (const struct rbtree_withup_node *)a;
	_b = (const struct rbtree_withup_node *)b;

	return (_a->num < _b->num) ? -1 : (_a->num == _b->num ? 0 : 1);
}

static int
rbtree_update(void *root, void *left, void *right)
{
	struct rbtree_withup_node *_ro;
	struct rbtree_withup_node *_le;
	struct rbtree_withup_node *_ri;

	_ro = (struct rbtree_withup_node *)root;
	_le = (struct rbtree_withup_node *)left;
	_ri = (struct rbtree_withup_node *)right;

	_ro->lsize = (_le == NULL) ? 0 : (_le->lsize + _le->rsize + 1);
	_ro->rsize = (_ri == NULL) ? 0 : (_ri->lsize + _ri->rsize + 1);

	return 0;
}

START_TEST(rbtree_check_withup)
{
	uck_rbtree_t tree;
	struct rbtree_withup_node *n, *n2, *n3;
	int testint[RBTREE_TESTSIZE2];
	int i;
	int t, r;

#ifndef CHECK_DEBUG
	srandom(time(NULL));
#endif

	tree = uck_rbtree_create_withupdate(rbtree_cmp, rbtree_update);

	for (i = 0; i < RBTREE_TESTSIZE2; i++)
		testint[i] = i;

	for (i = 0; i < RBTREE_TESTSIZE2; i++) {
		r = random() % RBTREE_TESTSIZE2;
		t = testint[i];
		testint[i] = testint[r];
		testint[r] = t;
	}

	for (i = 0; i < RBTREE_TESTSIZE2; i++) {

		n = malloc(sizeof(struct rbtree_withup_node));
		n->num = testint[i];
		n->lsize = n->rsize = 0;
		fail_unless(uck_rbtree_insert(tree, n) == n,
			    "Couldn't insert");
	}

	n = uck_rbtree_root(tree);
	fail_unless((n->lsize == n->num &&
	    n->rsize == (RBTREE_TESTSIZE2 - n->num - 1)),
	    "Failed at root (n: %d, l: %d, r: %d)\n",
	    n->num, n->lsize, n->rsize);

	for (i = 0; uck_rbtree_nelems(tree) > 0; i++) {
		/* remove first and last */ 
		n2 = uck_rbtree_delete(tree, uck_rbtree_min(tree));
		fail_unless(n2 != NULL,
		    "Failed to delete");
		n3 = uck_rbtree_delete(tree, uck_rbtree_max(tree));
		fail_unless(n3 != NULL,
		    "Failed to delete");

		if (uck_rbtree_nelems(tree) > 0) {
			n = (struct rbtree_withup_node *)
			    uck_rbtree_root(tree);
			fail_unless((n->lsize == (n->num - (i + 1))
						&& n->rsize
						== (RBTREE_TESTSIZE2 - n->num
							- (i + 1) - 1)),
			    "Failed on removal (i: %d, n: %d, l: %d, r: %d)",
			    i, n->num, n->lsize, n->rsize);
		}

		free(n2);
		free(n3);
	}

	uck_rbtree_destroy(tree);

}
END_TEST

START_TEST(inttree_check)
{
#define INTTREE_CHECK_INTS	10
	/* See Introductions to Algorithms by Thomas H. Cormen, et. al,
	 * Figure 14.4 for these intervals.
	 */
	struct intrvl intervals[INTTREE_CHECK_INTS] =
	    {
		    {	0,	3,	(void *)0x1 },
		    {	5,	3,	(void *)0x2 },
		    {	6,	4,	(void *)0x3 },
		    {	8,	1,	(void *)0x4 },
		    {	15,	8,	(void *)0x5 },
		    {	16,	5,	(void *)0x6 },
		    {	17,	2,	(void *)0x7 },
		    {	19,	1,	(void *)0x8 },
		    {	25,	5,	(void *)0x9 },
		    {	26,	0,	(void *)0x10 },
	    };
	uck_inttree_t inttree;
	int r, i;
	void *magic;

#ifndef CHECK_DEBUG
	srandom(time(NULL));
#endif
	/* randomize order */
	for (i = 0; i < INTTREE_CHECK_INTS; i++) {
		struct intrvl save;

		r = random() % INTTREE_CHECK_INTS;
		save = intervals[r];
		intervals[r] = intervals[i];
		intervals[i] = save;
	}

	/* create int tree and insert */
	inttree = uck_inttree_create(FALSE, NULL);

	fail_unless(inttree != NULL,
	    "failed to create inttree");

	for (i = 0; i < INTTREE_CHECK_INTS; i++)
		fail_unless(uck_inttree_insert(inttree, intervals[i].low,
		    intervals[i].len, intervals[i].magic) ==
		    intervals[i].magic,
		    "Inserted wrong");

	/* test some searches */
	magic = uck_inttree_find(inttree, 5, 1);
	fail_unless(magic == (void *)0x2,
	    "Looking for 5,1 got %p", magic);
	magic = uck_inttree_find(inttree, 9, 1);
	fail_unless(magic == (void *)0x3,
	    "Looking for 9,1 got %p", magic);
	magic = uck_inttree_find(inttree, 16, 6);
	fail_unless(magic == (void *)0x5,
	    "Looking for 16,6 got %p", magic);
	magic = uck_inttree_find(inttree, 5, 5);
	fail_unless(magic == NULL,
	    "Looking for 5, 5 got %p", magic);
	magic = uck_inttree_find(inttree, 26, 0);
	fail_unless(magic == (void *)0x10 || magic == (void *)0x9,
	    "Looking for 26,0 got %p", magic);

	/* test all exact ranges */
	for (i = 0; i < INTTREE_CHECK_INTS; i++) {
		magic = uck_inttree_find_exact(inttree,
		    intervals[i].low, intervals[i].len);
		fail_unless(magic == intervals[i].magic,
		    "Looking for %d,%d got %p", intervals[i].low,
		    intervals[i].len, magic);
	}

	/* now remove each interval */
	for (i = 0; i < INTTREE_CHECK_INTS; i++) {
		magic = uck_inttree_delete(inttree,
		    intervals[i].low, intervals[i].len);
		fail_unless(magic == intervals[i].magic,
		    "Deleting %d,%d got %p", intervals[i].low,
		    intervals[i].len, intervals[i].magic);
	}

	uck_inttree_destroy(inttree);
}
END_TEST

typedef enum {UNDER_LOW, LOW, HIGH, OVER_HIGH, INTERNAL, WHOLE, WHOLE_OVER,
	NUM_DELETE} delete_enum_t;

#define INTERVAL_COUNT 16384
#define INTERVAL_RANGE_HIGH (INTERVAL_COUNT*64)

static void
check_inttree_contents(uck_inttree_t tree, struct intrvl *intervals,
		long count)
{
	uck_inttree_iter_t tree_iter;
	int i;
	buword_t low, len, total_len;

	total_len = 0;

	tree_iter = uck_inttree_iter_start(tree, UCK_INTTREE_INORDER);

	for(i=0; i < count; i++){

		/* get the data associated with the iter */
		if(tree_iter == NULL){
			fail_if(NULL == tree_iter, "Index %d <= %d and tree is"
					" empty\n", i, count);
			break;
		}

		uck_inttree_iter_interval(tree_iter, &low, &len);

		total_len += len;

		CD("\nExpecting interval %ld -> %ld\n",
				intervals[i].low,
				interval_high(intervals[i]));

		if(intervals[i].low != low || intervals[i].len != len){
			CD("ERROR: ");
		}
		CD("Found interval %ld -> %ld\n", low, low + len);



		/* perform the check */
		fail_unless( low == intervals[i].low,
				"Tree match low (%d == %d)", low,
				intervals[i].low);

		fail_unless( len == intervals[i].len,
				"Tree match len (%d == %d)", len,
				intervals[i].len),

		/* increment the iterator */
		tree_iter = uck_inttree_iter_next(tree_iter);
	}

	fail_unless(total_len == uck_inttree_total_length(tree),
			"Tree length failed (%ld == %ld)",
			total_len, uck_inttree_total_length(tree));

	fail_unless(tree_iter == NULL, "Tree iterator not NULL");
}

static int
populate_inttree(uck_inttree_t tree, struct intrvl *ordered_intervals)
{
	struct intrvl *intervals, *comp_intervals;
	int i, m_count, c_count;

	/*
	int none, single, dual, l, h ;
	none = single = dual = l = h = 0;
	*/

	/* create space for randomly generated interval list */
	intervals = calloc(INTERVAL_COUNT, sizeof(*intervals));

	m_count = create_interval_data(intervals, ordered_intervals,
			INTERVAL_COUNT, INTERVAL_RANGE_HIGH);

	/* insert the randomly ordered, unmerged intervals into the three */
	CD("\n");
	for(i=0; i < INTERVAL_COUNT; i++){
		CD("Inserting Interval[%d] %ld -> %ld\n", i, intervals[i].low,
				interval_high(intervals[i]));

		uck_inttree_insert(tree, intervals[i].low,
					intervals[i].len,
					(void *)((intptr_t)i));
	}

	/* we also want some completely overlapping entries */
	c_count = intrvl_comp_count(m_count);
	comp_intervals = calloc(c_count, sizeof(*comp_intervals));
	m_count = create_complete_overlaps(ordered_intervals, m_count,
			comp_intervals);

	/* insert the randomly ordered, completely overlapping unmerged
	 * intervals into the three */
	for(i = 0; i < c_count; i++){
		CD("Inserting Interval[%d] %ld -> %ld\n", i,
				comp_intervals[i].low,
				interval_high(comp_intervals[i]));

		uck_inttree_insert(tree, comp_intervals[i].low,
					comp_intervals[i].len,
					(void *)((intptr_t)i));

	}


	free(intervals);
	free(comp_intervals);

	return m_count + 1;
}

uck_inttree_t tree;
struct intrvl *intervals;
long count;

static void
inttree_setup(void)
{
	tree = uck_inttree_create(TRUE, NULL);

	/* get a tree that was randomly populated and its matching ordered
	 * interval list
	 */
	intervals = calloc(INTERVAL_COUNT, sizeof(*intervals));
	count = populate_inttree(tree, intervals);
}

static void
inttree_teardown(void)
{
	uck_inttree_destroy(tree);
	free(intervals);
}

START_TEST(inttree_merge_insert)
{
#if CHECK_DEBUG
	long i;
	CD("\n");
	for (i = 0; i < count; i++){
		CD("ordered interval[%ld] =  %ld -> %ld\n", i,
				intervals[i].low,
				intervals[i].low + intervals[i].len);
	}
#endif

	/* Now the inorder walk of the tree should match our ordered list of
	 * intervals
	 */
	check_inttree_contents(tree, intervals, count);

}
END_TEST

START_TEST(inttree_total_length)
{
	int i;
	size_t total;

	total = 0;
	for(i = 0; i < count; i++){
		total += intervals[i].len;
	}

	/* test calculation on insert */
	fail_unless(uck_inttree_total_length(tree) == total,
			"Total length is wrong: (%d == %d)\n",
			total, uck_inttree_total_length(tree));

	/* test on clear */
	uck_inttree_clear(tree);
	fail_unless(0 == uck_inttree_total_length(tree),
			"Tree length not cleared");

}
END_TEST

START_TEST(inttree_merge_delete_multiple)
{
	struct intrvl *ord;
	long i, z, del_low, del_len;

	ord = intervals;

	/* printf("\n"); */

	/* delete two large intervals */
	i = (count >> 3);
	z = i + (count >> 4);
	del_low = ord[i].low;
	del_len = ord[z].low - ord[i].low;
	/* printf("Deleting %ld -> %ld\n", del_low, del_low + del_len); */

	uck_inttree_delete(tree, del_low, del_len);
	memmove(ord+i, ord+z, (count - z) * sizeof(struct intrvl));
	count -= (z - i);

	memset(intervals+count, 0x00, (INTERVAL_COUNT - count)
			* sizeof(struct intrvl));


	i = count - (count >> 3);
	z = i + (count >> 4);
	del_low = ord[i].low;
	del_len = ord[z].low - ord[i].low;
	/* printf("Deleting %ld -> %ld\n", del_low, del_low + del_len);*/

	uck_inttree_delete(tree, del_low, del_len);
	memmove(ord+i, ord+z, (count - z) * sizeof(struct intrvl));
	count -= (z - i);

	/* Now the inorder walk of the tree should match our ordered list of
	 * intervals
	 */
	check_inttree_contents(tree, intervals, count);
}
END_TEST

START_TEST(inttree_merge_delete_single)
{
	struct intrvl *ord;
	long i, del_low, del_len;
	int gapsize;

	/* get a tree that was randomly populated and its matching ordered
	 * interval list
	 */
	ord = intervals;

	gapsize = intrvl_gapsize(INTERVAL_COUNT, INTERVAL_RANGE_HIGH);

	//printf("\n");
	/* delete a portion of every other interval of size (gapsize << 1) */
	ord = intervals;
	for(i=0; i<count; i++, ord++){
		if( (gapsize) == ord->len && (ord->low > (ord->len>>3))) {
			//printf("\nDeleting portion of interval %lu : %lu\n",
			//		ord->low, ord->len);
			switch(random()%NUM_DELETE){

				case UNDER_LOW:
					del_low = ord->low - (ord->len>>3);
					del_len = (ord->len>>2);
					uck_inttree_delete(tree, del_low,
							del_len);
					//printf("UL: Deleting %lu : %lu\n",
					//		del_low, del_len);
					ord->low += ((ord->len>>2)
						- (ord->len>>3));
					ord->len -= ((ord->len>>2)
							- (ord->len>>3));
					break;

				case LOW:
					del_low = ord->low;
					del_len = (ord->len>>2);
					/*
					printf("L: Deleting %lu : %lu\n",
							del_low, del_len);
					*/
					uck_inttree_delete(tree, del_low,
							del_len);
					ord->low += del_len;
					ord->len -= del_len;
					break;

				case HIGH:
					del_len = (ord->len>>2);
					del_low = (ord->low + ord->len)
						- del_len;
					/*
					printf("Current ord %ld : %ld\n",
							ord->low, ord->len);
					printf("H: Deleting %lu : %lu\n",
							del_low, del_len);
					*/
					uck_inttree_delete(tree, del_low,
							del_len);
					ord->len -= del_len;
					/*
					printf("Current ord %ld : %ld\n",
							ord->low, ord->len);
					*/
					break;

				case OVER_HIGH:
					del_len = (ord->len>>2);
					del_low = (ord->low + ord->len)
						- del_len;
					del_len += (ord->len>>3);

					uck_inttree_delete(tree, del_low,
							del_len);
					//printf("OH: Deleting %lu : %lu\n",
					//		del_low, del_len);
					ord->len -= (ord->len>>2);
					break;

				case INTERNAL:
					del_low = ord->low + (ord->len>>2);
					del_len = (ord->len>>1);
					/*
					printf("I: Deleting %lu : %lu\n",
							del_low, del_len);
					*/
					uck_inttree_delete(tree, del_low,
							del_len);
					ord->len -= (del_len
							+ (ord->len>>2));
					memmove(ord+2, ord+1, (count-i)
							*sizeof(*ord));
					(ord+1)->low = del_low + del_len;
					(ord+1)->len = ord->len;
					count++;
					i++; ord++;
					break;

				case WHOLE:
					/*
					printf("W: Deleting %lu : %lu\n",
							ord->low, ord->len);
					*/
					uck_inttree_delete(tree, ord->low,
							ord->len);
					/*
					printf("Current ord %ld : %ld\n",
							ord->low, ord->len);
					*/
					memmove(ord, (ord+1),
					    (count-i)*sizeof(*ord));
					/*
					printf("Moving %ld items from %ld to %ld\n",
							(count-i), i+1, i);
					printf("Current ord %ld : %ld\n",
							ord->low, ord->len);
					*/
					count--;
					break;
				case WHOLE_OVER:
					del_low = ord->low - (ord->len>>3);
					del_len = ord->len + (ord->len>>2);
					/*
					printf("W: Deleting %lu : %lu\n",
							del_low, del_len);
					*/
					uck_inttree_delete(tree, del_low,
							del_len);
					/*
					printf("Current ord %ld : %ld\n",
							ord->low, ord->len);
					*/
					memmove(ord, (ord+1),
					    (count-i)*sizeof(*ord));
					/*
					printf("Moving %ld items from %ld to %ld\n",
							(count-i), i+1, i);
					printf("Current ord %ld : %ld\n",
							ord->low, ord->len);
					*/
					count--;
					break;
				default:
					abort();
					break;
			}
		} /* else {
			printf("Leaving interval %ld : %ld untouched\n",
					ord->low, ord->len);
		} */
	}

	/* Now the inorder walk of the tree should match our ordered list of
	 * intervals
	 */
	check_inttree_contents(tree, intervals, count);
}
END_TEST

Suite *
rbtree_suite(void)
{
	Suite *s = suite_create("Red-Black/Interval Tree");

	TCase *tc = tcase_create("Red-Black Tree check");
	TCase *tc_intrvl;

	tcase_add_test(tc, rbtree_check);
	tcase_add_test(tc, rbtree_check_withup);

	suite_add_tcase(s, tc);

	tc_intrvl = tcase_create("Interval Tree check");

	tcase_add_test(tc_intrvl, inttree_check);
	tcase_add_test(tc_intrvl, inttree_merge_insert);
	tcase_add_test(tc_intrvl, inttree_merge_delete_single);
	tcase_add_test(tc_intrvl, inttree_merge_delete_multiple);
	tcase_add_test(tc_intrvl, inttree_total_length);
	tcase_add_checked_fixture(tc_intrvl, inttree_setup, inttree_teardown);

	suite_add_tcase(s, tc_intrvl);

	return s;
}
