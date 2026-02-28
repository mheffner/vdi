/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: ll_check.c 3592 2005-06-28 14:29:10Z mheffner $");


#include <check.h>
#include <uck_check.h>

#include "linklist.h"
#include <uck_iter.h>
#include <uck_list_iter.h>

static uck_linklist_t ll_fwd;
static uck_linklist_t ll_rev;
static uck_linklist_t ll;

#define LIST_COUNT 16
#define LIST_MIDDLE 8
#define LIST_START 1

#define LIST_MAX 16

static void
li_setup(void)
{
	intptr_t i;

	ll_fwd = uck_ll_create();
	ll_rev = uck_ll_create();
	ll = uck_ll_create();

	/* create two lists with mirrored contents */
	for(i = LIST_START; i < LIST_COUNT; i++){
		uck_ll_add_tail(ll_fwd, (void *)(i));
		uck_ll_add_tail(ll_rev, (void *)(LIST_COUNT - i));
	}

}

static void
li_teardown(void)
{
	uck_ll_free(ll_fwd);
	uck_ll_free(ll_rev);
	uck_ll_free(ll);
}

START_TEST(ll_check)
{
	uck_linklist_t lla, llb;
	uck_linklist_iter_t lli;
	void *a;

	lla = uck_ll_create();
	llb = uck_ll_create();

	fail_unless(lla->len == 0 && llb->len == 0,
	    "Created lists without zero length");

	a = (void *)0xa;
	uck_ll_add_tail(lla, a);
	uck_ll_add_tail(lla, a);

	uck_ll_add_tail(llb, a);
	uck_ll_add_tail(llb, a);
	uck_ll_add_tail(llb, a);

	fail_unless(lla->len == 2 && llb->len == 3,
	    "List lengths are wrong");

	lli = uck_ll_iter_head(llb);
	lli = uck_ll_iter_extract(llb, lli);

	fail_unless(llb->len == 2,
	    "List len wrong after iter extract");

	uck_ll_iter_insert_at_head(lla, lli);

	fail_unless(lla->len == 3,
	    "List len wrong (%d) after iter insert at head", lla->len);

	uck_ll_free(lla);
	uck_ll_free(llb);

}
END_TEST

static void
li_check(uck_li_t *li)
{
	intptr_t i;

	for(i = LIST_START; !(UCK_ITER_ISDONE(li)) && i < LIST_COUNT;
				li = UCK_ITER_NEXT(li), i++){
		fail_unless(UCK_ITER_DATA(li) == (void *)i,
				"fwd list iter failed (%d == %d)",
				i, (intptr_t) UCK_ITER_DATA(li));
	}

	fail_unless( (NULL == li), "List iter not NULL");
	fail_unless(i == LIST_COUNT, "Iter stopped short (%d == %d)",
			i, LIST_COUNT);
}

/* test that we can allocate and use iterators on the stack */
START_TEST(li_static)
{
	uck_li_t list_iter;
	uck_li_t *li;

	/* all we need to do is initialize it */
	li = uck_list_iter_init(ll_fwd, UCK_ITER_FWD, &list_iter);

	if(NULL == li){
		fail("Init failed");
		goto exit;
	}

	li_check(li);

exit:
	return;
}
END_TEST

/* test that we can allocate and use iterators on the heap */
START_TEST(li_dynamic)
{
	uck_li_t *li;

	/* all we need to do is initialize it */
	li = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);

	if(NULL == li){
		fail("Init failed");
		goto exit;
	}

	li_check(li);

exit:
	return;
}
END_TEST

/* test that we can use reverse iterators,
 * note that the function doing the checking has no
 * clue about the li polarity ;-)
 */
START_TEST(li_reverse)
{
	uck_li_t *li;

	/* all we need to do is initialize it */
	li = uck_list_iter_create(ll_rev, UCK_ITER_REV);

	if(NULL == li){
		fail("Init failed");
		goto exit;
	}

	li_check(li);

exit:
	return;
}
END_TEST

/* test that first works from all positions */
START_TEST(li_first)
{
	uck_li_t *li_fwd, *li_rev;
	intptr_t i, j;

	for(i = LIST_START; i < LIST_COUNT; i++){

		/* get this passes test,
		 * this should give us good memleak tests
		 */
		li_rev = uck_list_iter_create(ll_rev, UCK_ITER_REV);
		li_fwd = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);

		for(j = LIST_START; j < i; j++){
			fail_unless(UCK_ITER_DATA(li_rev) == (void *)j,
					"rev iter data wrong (%d == %d)",
					j, UCK_ITER_DATA(li_rev));

			fail_unless(UCK_ITER_DATA(li_fwd) == (void *)j,
					"fwd iter data wrong (%d == %d)",
					j, UCK_ITER_DATA(li_fwd));

			li_rev = UCK_ITER_NEXT(li_rev);
			li_fwd = UCK_ITER_NEXT(li_fwd);
		}

		/* set them to first and check'em */
		UCK_ITER_FIRST(li_rev);
		UCK_ITER_FIRST(li_fwd);

		li_check(li_rev);
		li_check(li_fwd);
	}
}
END_TEST

START_TEST(li_empty_list)
{
	uck_li_t *li, *li_fwd;

	fail_unless( NULL == uck_list_iter_create(ll, UCK_ITER_FWD));

	li_fwd = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);
	li_fwd = UCK_ITER_MOVETO(li_fwd, ll);

	fail_if(NULL == (li = uck_list_iter_create(ll, UCK_ITER_FWD)));
	fail_unless((void*)LIST_START == UCK_ITER_DATA(li));

	li = UCK_ITER_NEXT(li);
	fail_unless(UCK_ITER_ISDONE(li));

	UCK_ITER_FINISH(li_fwd);
}
END_TEST

/* tests moving an element from the head of a list to a second list */
START_TEST(li_moveto_from_head)
{
	uck_li_t *li_fwd, *li_rev;

	/* get an iter to rev */
	li_rev = uck_list_iter_create(ll_rev, UCK_ITER_REV);

	/* test moveto on the head */
	li_rev = UCK_ITER_MOVETO(li_rev, ll_fwd);
	fail_unless(UCK_ITER_DATA(li_rev) == (void *)(LIST_START + 1),
			"Move head failed (%d == %d)", (LIST_START + 1),
			UCK_ITER_DATA(li_rev));
	UCK_ITER_FINISH(li_rev);

	/* test that the moveto occured */
	li_fwd = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);
	fail_unless(UCK_ITER_DATA(li_fwd) == (void *) LIST_START,
			"move from head failed\n");

	li_fwd = UCK_ITER_NEXT(li_fwd);
	fail_unless(UCK_ITER_DATA(li_fwd) == (void *)LIST_START,
			"move from head (%d == %d)", LIST_START,
			UCK_ITER_DATA(li_fwd));
	li_check(li_fwd);
}
END_TEST

START_TEST(li_moveto_from_tail)
{
	uck_li_t *li_frev, *li_fwd;
	int i;

	/* test moveto on the tail */
	li_frev = uck_list_iter_create(ll_rev, UCK_ITER_FWD);

	for( i = LIST_START; i < LIST_COUNT-1; i++){
		li_frev = UCK_ITER_NEXT(li_frev);
		fail_if(UCK_ITER_ISDONE(li_frev));
	}


	fail_if(UCK_ITER_ISDONE(li_frev));
	fail_unless((void *)LIST_START == UCK_ITER_DATA(li_frev));

	/* moveto */
	li_frev = UCK_ITER_MOVETO(li_frev, ll_fwd);
	fail_unless(UCK_ITER_ISDONE(li_frev),
			"Cancellation on tail moveto fail");

	/* check double finish */
	UCK_ITER_FINISH(li_frev);

	/* test that the moveto occured */
	li_fwd = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);
	fail_unless(UCK_ITER_DATA(li_fwd) == (void *) LIST_START,
			"move from tail failed\n");

	li_fwd = UCK_ITER_NEXT(li_fwd);
	fail_unless(UCK_ITER_DATA(li_fwd) == (void *)LIST_START,
			"move from tail (%d == %d)", LIST_START,
			UCK_ITER_DATA(li_fwd));
	li_check(li_fwd);
}
END_TEST

START_TEST(li_moveto_from_middle)
{
	intptr_t i;
	uck_li_t *li_fwd;

	li_fwd = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);

	for( i = LIST_START; i < LIST_MIDDLE; i++){
		li_fwd = UCK_ITER_NEXT(li_fwd);
		fail_if(UCK_ITER_ISDONE(li_fwd));
	}

	fail_unless((void *)LIST_MIDDLE == UCK_ITER_DATA(li_fwd), "%d == %d",
			LIST_MIDDLE, UCK_ITER_DATA(li_fwd));

	li_fwd = UCK_ITER_MOVETO(li_fwd, ll);

	fail_unless((void *)(LIST_MIDDLE + 1) == UCK_ITER_DATA(li_fwd), "%d == %d",
			LIST_MIDDLE + 1, UCK_ITER_DATA(li_fwd));

	li_fwd = UCK_ITER_FIRST(li_fwd);

	for( i = LIST_START; i < LIST_COUNT; i++){

		/* skip item we removed */
		if(LIST_MIDDLE == i)
			i++;

		fail_unless((void *) i == UCK_ITER_DATA(li_fwd));
		li_fwd = UCK_ITER_NEXT(li_fwd);
	}

	fail_unless(UCK_ITER_ISDONE(li_fwd));

}
END_TEST

START_TEST(li_moveto_from_single)
{
	uck_li_t *li, *li_fwd;

	uck_ll_add_tail(ll, (void *) LIST_START);

	li = uck_list_iter_create(ll, UCK_ITER_FWD);

	fail_unless(NULL == UCK_ITER_MOVETO(li, ll_fwd));

	li_fwd = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);

	fail_unless((void*) LIST_START == UCK_ITER_DATA(li_fwd));
	li_fwd = UCK_ITER_NEXT(li_fwd);
	fail_unless((void*) LIST_START == UCK_ITER_DATA(li_fwd));
	li_check(li_fwd);

}
END_TEST

START_TEST(li_moveto_from_double)
{
	uck_li_t *li, *li_fwd;

	uck_ll_add_tail(ll, (void *) LIST_START);
	uck_ll_add_tail(ll, (void *) (LIST_START+1));

	li = uck_list_iter_create(ll, UCK_ITER_FWD);

	li = UCK_ITER_MOVETO(li, ll_fwd);
	fail_unless((void *)(LIST_START + 1) == UCK_ITER_DATA(li));
	fail_unless(NULL == UCK_ITER_NEXT(li));

	li_fwd = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);

	fail_unless((void*) LIST_START == UCK_ITER_DATA(li_fwd));
	li_fwd = UCK_ITER_NEXT(li_fwd);
	fail_unless((void*) LIST_START == UCK_ITER_DATA(li_fwd));
	li_check(li_fwd);

}
END_TEST

START_TEST(li_remove_single)
{
	uck_li_t *li;
	void *data;

	uck_ll_add_tail(ll, (void *) LIST_START);
	li = uck_list_iter_create(ll, UCK_ITER_FWD);

	fail_unless(NULL == UCK_ITER_REMOVE(li, &data));
	fail_unless((void*) LIST_START == data);

	fail_unless(NULL == uck_list_iter_create(ll, UCK_ITER_FWD));

}
END_TEST

START_TEST(li_remove_double)
{
	uck_li_t *li;
	void *data;

	uck_ll_add_tail(ll, (void *) LIST_START);
	uck_ll_add_tail(ll, (void *) (LIST_START+1));

	li = uck_list_iter_create(ll, UCK_ITER_FWD);

	li = UCK_ITER_REMOVE(li, &data);

	fail_unless((void *)(LIST_START) == data);
	fail_unless((void *)(LIST_START + 1) == UCK_ITER_DATA(li));
	fail_unless(NULL == UCK_ITER_NEXT(li));

	/* make it double again */
	uck_ll_add_tail(ll, (void *) (LIST_START+2));
	li = uck_list_iter_create(ll, UCK_ITER_FWD);
	li = UCK_ITER_NEXT(li);
	fail_unless(NULL == UCK_ITER_REMOVE(li, &data));
	fail_unless((void *)(LIST_START+2) == data);
	li = uck_list_iter_create(ll, UCK_ITER_FWD);
	fail_unless((void *)(LIST_START + 1) == UCK_ITER_DATA(li));
	fail_unless(NULL == UCK_ITER_NEXT(li));
}
END_TEST

START_TEST(li_remove_middle)
{
	intptr_t i;
	uck_li_t *li_fwd;
	void *data;

	li_fwd = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);

	for( i = LIST_START; i < LIST_MIDDLE; i++){
		li_fwd = UCK_ITER_NEXT(li_fwd);
		fail_if(UCK_ITER_ISDONE(li_fwd));
	}

	fail_unless((void *)LIST_MIDDLE == UCK_ITER_DATA(li_fwd), "%d == %d",
			LIST_MIDDLE, UCK_ITER_DATA(li_fwd));

	li_fwd = UCK_ITER_REMOVE(li_fwd, &data);
	fail_unless((void *)LIST_MIDDLE == data);

	fail_unless((void *)(LIST_MIDDLE + 1) == UCK_ITER_DATA(li_fwd), "%d == %d",
			LIST_MIDDLE + 1, UCK_ITER_DATA(li_fwd));

	li_fwd = UCK_ITER_FIRST(li_fwd);

	for( i = LIST_START; i < LIST_COUNT; i++){

		/* skip item we removed */
		if(LIST_MIDDLE == i)
			i++;

		fail_unless((void *) i == UCK_ITER_DATA(li_fwd));
		li_fwd = UCK_ITER_NEXT(li_fwd);
	}

	fail_unless(UCK_ITER_ISDONE(li_fwd));
}
END_TEST

START_TEST(li_moveto_single)
{
	uck_li_t *li, *li_fwd;

	uck_ll_add_tail(ll, (void *) LIST_START);

	li_fwd = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);
	li_fwd = UCK_ITER_MOVETO(li_fwd, ll);
	UCK_ITER_FINISH(li_fwd);

	li = uck_list_iter_create(ll, UCK_ITER_FWD);
	fail_unless((void *)(LIST_START) == UCK_ITER_DATA(li));

	li = UCK_ITER_NEXT(li);
	fail_unless((void *)(LIST_START) == UCK_ITER_DATA(li));

	fail_unless(NULL == UCK_ITER_NEXT(li));
}
END_TEST

START_TEST(li_remove_head)
{
	void *data;
	uck_li_t *li_fwd;

	/* test remove of head */
	li_fwd = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);
	li_fwd = UCK_ITER_REMOVE(li_fwd, &data);
	fail_unless((void *)LIST_START == data, "Remove head failed");
	fail_unless((void *)(LIST_START + 1) == UCK_ITER_DATA(li_fwd),
			"Remove head failed");
	UCK_ITER_FINISH(li_fwd);
}
END_TEST

START_TEST(li_remove_tail)
{
	void *data;
	intptr_t i;
	uck_li_t *li_fwd;

	/* test remove of head */
	li_fwd = uck_list_iter_create(ll_fwd, UCK_ITER_FWD);

	for(i=LIST_START; i < (LIST_COUNT-1); i++)
		li_fwd = UCK_ITER_NEXT(li_fwd);

	fail_unless((void *)(LIST_COUNT - 1) == UCK_ITER_DATA(li_fwd));
	fail_unless(NULL == UCK_ITER_REMOVE(li_fwd, &data),
			"Remove tail failed");
	fail_unless((void *)(LIST_COUNT - 1) == data);
}
END_TEST

static int
cmp_lt(void *x, void *y)
{
	intptr_t xval, yval;

	fail_if(NULL == x || NULL == y, "Data corrupted in ll");

	xval = (intptr_t) x;
	yval = (intptr_t) y;

	return (xval < yval);
}

START_TEST(ll_ordered)
{
	uck_linklist_t ll_ord;
	uck_li_t *li;
	int i;
	intptr_t prev;

	ll_ord = uck_ll_ordered_create(cmp_lt);

	/* randomly insert a ton of numbers
	 * n^2 algo's rule!!! :-p */
	for(i = 0; i < LIST_MAX; i++){
		uck_ll_insert(ll_ord, (void *) ((intptr_t)(rand()+1)));
	}

	fail_unless(uck_ll_size(ll_ord) == LIST_MAX, "Inserts failed");

	/* make sure that they were ordered */
	prev = -1;
	UCK_LI_FOREACH_FWD(ll_ord, li) {
		fail_if(prev > (intptr_t) UCK_ITER_DATA(li),
				"List unordered (%d <= %d)", prev,
				UCK_ITER_DATA(li));
	}

	uck_ll_free(ll_ord);
}
END_TEST

START_TEST(li_traverse)
{
	uck_li_t li;
	uck_linklist_t ll_mine;
	int i;
	const int stop = 100;

	ll_mine = uck_ll_create();

	for (i = 0; i < stop; i++)
		uck_ll_add_tail(ll_mine, (void *)(intptr_t)i);

	for (i = 0, uck_list_iter_init(ll_mine, UCK_ITER_FWD, &li);
	     !UCK_LI_ISDONE_STATIC(&li); i++) {
		fail_if((intptr_t)UCK_ITER_DATA(&li) != i,
		    "Element at %d didn't retain value");
		if ((i % 2) == 0)
			UCK_ITER_REMOVE(&li, NULL);
		else
			UCK_ITER_NEXT(&li);
	}

	uck_ll_free(ll_mine);
}
END_TEST

DECLARE_SUITE_FUNC(linklist_suite);

Suite *
linklist_suite(void)
{
	Suite *s = suite_create("Linklist");

	TCase *tc = tcase_create("Linklist check");
	tcase_add_test(tc, ll_check);
	tcase_add_test(tc, ll_ordered);

	TCase *tc_li = tcase_create("list_iter check");
	tcase_add_checked_fixture(tc_li, li_setup, li_teardown);
	tcase_add_test(tc_li, li_empty_list);
	tcase_add_test(tc_li, li_static);
	tcase_add_test(tc_li, li_first);
	tcase_add_test(tc_li, li_dynamic);
	tcase_add_test(tc_li, li_reverse);
	tcase_add_test(tc_li, li_moveto_from_head);
	tcase_add_test(tc_li, li_moveto_from_tail);
	tcase_add_test(tc_li, li_moveto_from_middle);
	tcase_add_test(tc_li, li_moveto_from_single);
	tcase_add_test(tc_li, li_moveto_from_double);
	tcase_add_test(tc_li, li_moveto_single);
	tcase_add_test(tc_li, li_remove_head);
	tcase_add_test(tc_li, li_remove_tail);
	tcase_add_test(tc_li, li_remove_middle);
	tcase_add_test(tc_li, li_remove_single);
	tcase_add_test(tc_li, li_remove_double);
	tcase_add_test(tc_li, li_traverse);

	suite_add_tcase(s, tc);
	suite_add_tcase(s, tc_li);
	return s;
}
