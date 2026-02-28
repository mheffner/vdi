/*
 * $Id: uck_range_check.c 4109 2005-08-03 16:19:35Z mheffner $
 */

/*
gcc -W -o uck_str -DCHECK -g -ggdb -DDEBUG -fno-inline -Wall -I../include/noarch -I ../include/amd64 ../src/uck_str.c ./uck_str_t.c ./uck_str_check.c -lcheck
*/

#include <check.h>
#include <stdio.h>
#include <string.h>

#include <check.h>

#include "uck_range.h"
#include "inttree.h"

uck_inttree_t           tree;
enum uck_range_result   range_result;
enum uck_range_errors   range_errors;


START_TEST(expand1)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1-5", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(range_errors != UCK_RANGE_ERR_NONE);
	fail_if(uck_inttree_total_length(tree) != 5);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand2)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1-5,6", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(range_errors != UCK_RANGE_ERR_NONE);
	fail_if(uck_inttree_total_length(tree) != 6);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand3)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1,3,5,7,6,4,2", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(range_errors != UCK_RANGE_ERR_NONE);
	fail_if(uck_inttree_total_length(tree) != 7);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand4)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1-3,4-6", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(range_errors != UCK_RANGE_ERR_NONE);
	fail_if(uck_inttree_total_length(tree) != 6);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand5)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1-3,4,5-6", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(range_errors != UCK_RANGE_ERR_NONE);
	fail_if(uck_inttree_total_length(tree) != 6);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand6)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1-3,4,5-6,8", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(range_errors != UCK_RANGE_ERR_NONE);
	fail_if(uck_inttree_total_length(tree) != 7);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand7)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("4,5-6,8,1-3", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(range_errors != UCK_RANGE_ERR_NONE);
	fail_if(uck_inttree_total_length(tree) != 7);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand8)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("5-6,8,1-3,4", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(range_errors != UCK_RANGE_ERR_NONE);
	fail_if(uck_inttree_total_length(tree) != 7);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand9)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1-100,100-1000", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(range_errors != UCK_RANGE_ERR_NONE);
	fail_if(uck_inttree_total_length(tree) != 1000);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_noerr1)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1-3", tree, NULL);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(uck_inttree_total_length(tree) != 3);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_noerr2)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1,2,3", tree, NULL);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(uck_inttree_total_length(tree) != 3);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_noerr3)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1a,2,3", tree, NULL);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_noerr4)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1,2,3a", tree, NULL);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_noerr5)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1,2a,3", tree, NULL);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_noerr6)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1,a,3", tree, NULL);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_noerr7)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand(",4", tree, NULL);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_noerr8)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("-4", tree, NULL);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_noerr9)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand(",-4", tree, NULL);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_noerr10)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("--4", tree, NULL);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err1)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1,,3", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_SUCCESS);
	fail_if(range_errors != UCK_RANGE_ERR_EMPTY_FIELD);
	fail_if(uck_inttree_total_length(tree) != 2);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err2)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(range_errors != UCK_RANGE_ERR_EMPTY_STR);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err3)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("5-1", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(range_errors != UCK_RANGE_ERR_REVERSE);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err4)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1,2,3,4,5,6,7,8,5-1", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(range_errors != UCK_RANGE_ERR_REVERSE);
	fail_if(uck_inttree_total_length(tree) != 8);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err5)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("a1,2-4", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(range_errors != UCK_RANGE_ERR_SYNTAX);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err6)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1-3,4a", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(range_errors != UCK_RANGE_ERR_SYNTAX);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err7)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1-3,4,a", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(range_errors != UCK_RANGE_ERR_SYNTAX);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err8)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("a,1-3", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(range_errors != UCK_RANGE_ERR_SYNTAX);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err9)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("a1-3", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(range_errors != UCK_RANGE_ERR_SYNTAX);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err10)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("a1,2-3", tree, &range_errors);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(range_errors != UCK_RANGE_ERR_SYNTAX);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err11)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand(NULL, tree, &range_errors);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(range_errors != UCK_RANGE_ERR_NULL);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

START_TEST(expand_err12)
{
	tree = uck_inttree_create(1, NULL);
	range_result = uck_range_expand("1-3", NULL, &range_errors);
	fail_if(range_result != UCK_RANGE_FAILURE);
	fail_if(range_errors != UCK_RANGE_ERR_NULL);
	fail_if(uck_inttree_total_length(tree) != 0);
	uck_inttree_destroy(tree);
}
END_TEST

Suite *uck_range_suite (void);
Suite *uck_range_suite (void)
{
  Suite *s = suite_create ("uck_range");

  TCase *tc;

  tc = tcase_create ("expand_successfully");
	suite_add_tcase (s, tc);
	tcase_add_test (tc,expand1);
	tcase_add_test (tc,expand2);
	tcase_add_test (tc,expand3);
	tcase_add_test (tc,expand4);
	tcase_add_test (tc,expand5);
	tcase_add_test (tc,expand6);
	tcase_add_test (tc,expand7);
	tcase_add_test (tc,expand8);
	tcase_add_test (tc,expand9);

  tc = tcase_create ("expand_no_reporting");
	suite_add_tcase (s, tc);
	tcase_add_test (tc,expand_noerr1);
	tcase_add_test (tc,expand_noerr2);
	tcase_add_test (tc,expand_noerr3);
	tcase_add_test (tc,expand_noerr4);
	tcase_add_test (tc,expand_noerr5);
	tcase_add_test (tc,expand_noerr6);
	tcase_add_test (tc,expand_noerr7);
	tcase_add_test (tc,expand_noerr8);
	tcase_add_test (tc,expand_noerr9);
	tcase_add_test (tc,expand_noerr10);

  tc = tcase_create ("expand_failure");
	suite_add_tcase (s, tc);
	tcase_add_test (tc,expand_err1);
	tcase_add_test (tc,expand_err2);
	tcase_add_test (tc,expand_err3);
	tcase_add_test (tc,expand_err4);
	tcase_add_test (tc,expand_err5);
	tcase_add_test (tc,expand_err6);
	tcase_add_test (tc,expand_err7);
	tcase_add_test (tc,expand_err8);
	tcase_add_test (tc,expand_err9);
	tcase_add_test (tc,expand_err10);
	tcase_add_test (tc,expand_err11);
	tcase_add_test (tc,expand_err12);

  return s;
}


