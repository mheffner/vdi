/*
 * $Id: uck_str_check.c 4109 2005-08-03 16:19:35Z mheffner $
 */

/*
gcc -W -o uck_str -DCHECK -g -ggdb -DDEBUG -fno-inline -Wall -I../include/noarch -I ../include/amd64 ../src/uck_str.c ./uck_str_t.c ./uck_str_check.c -lcheck
*/

#include <check.h>
#include <stdio.h>
#include <string.h>

#include "uck_str.h"

struct hl_test {
	long  key;
	long  count;
};

START_TEST(basic_condense1)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_ll_add_tail(ll, strdup("amd1"));
	uck_ll_add_tail(ll, strdup("amd2"));
	uck_ll_add_tail(ll, strdup("amd3"));

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 1);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd[1-3]") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(basic_condense2)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_ll_add_tail(ll, strdup("amd3"));
	uck_ll_add_tail(ll, strdup("amd2"));
	uck_ll_add_tail(ll, strdup("amd1"));

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 1);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd[1-3]") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(basic_condense3)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_ll_add_tail(ll, strdup("amd3"));
	uck_ll_add_tail(ll, strdup("amd2"));
	uck_ll_add_tail(ll, strdup("amd1"));
	uck_ll_add_tail(ll, strdup("ppc3"));
	uck_ll_add_tail(ll, strdup("ppc2"));
	uck_ll_add_tail(ll, strdup("ppc1"));

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 2);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd[1-3]") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "ppc[1-3]") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(basic_condense4)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_ll_add_tail(ll, strdup("amd3"));
	uck_ll_add_tail(ll, strdup("marlin"));
	uck_ll_add_tail(ll, strdup("amd2"));
	uck_ll_add_tail(ll, strdup("amd"));
	uck_ll_add_tail(ll, strdup("ppc3"));
	uck_ll_add_tail(ll, strdup("ppc2"));
	uck_ll_add_tail(ll, strdup("ppc1"));

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 4);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd[2-3]") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "marlin") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "ppc[1-3]") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(basic_condense5)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_ll_add_tail(ll, strdup("amd1"));
	uck_ll_add_tail(ll, strdup("ppc1"));
	uck_ll_add_tail(ll, strdup("foo1"));
	uck_ll_add_tail(ll, strdup("bar1"));

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 4);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd1") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "bar1") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "foo1") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "ppc1") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(basic_condense6)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_ll_add_tail(ll, strdup("ppc1"));
	uck_ll_add_tail(ll, strdup("amd2"));
	uck_ll_add_tail(ll, strdup("foo3"));
	uck_ll_add_tail(ll, strdup("bar4"));

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 4);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd2") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "bar4") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "foo3") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "ppc1") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(basic_condense7)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_ll_add_tail(ll, strdup("amd1"));
	uck_ll_add_tail(ll, strdup("bar2"));
	uck_ll_add_tail(ll, strdup("foo3"));
	uck_ll_add_tail(ll, strdup("ppc4"));

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 4);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd1") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "bar2") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "foo3") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "ppc4") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(advanced_condense1)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_ll_add_tail(ll, strdup("c2h6"));
	uck_ll_add_tail(ll, strdup("H2SO4"));
	uck_ll_add_tail(ll, strdup("C2H4OH"));
	uck_ll_add_tail(ll, strdup("C2H2OH"));

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 4);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "C2H2OH") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "C2H4OH") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "H2SO4") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "c2h6") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(advanced_condense2)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_ll_add_tail(ll, strdup("amd1"));
	uck_ll_add_tail(ll, strdup("amd3"));
	uck_ll_add_tail(ll, strdup("c2h6"));
	uck_ll_add_tail(ll, strdup("H2SO4"));
	uck_ll_add_tail(ll, strdup("C2H4OH"));
	uck_ll_add_tail(ll, strdup("C2H2OH"));
	uck_ll_add_tail(ll, strdup("foo3"));
	uck_ll_add_tail(ll, strdup("amd4"));

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 6);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "C2H2OH") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "C2H4OH") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "H2SO4") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd[1,3-4]") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "c2h6") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "foo3") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(advanced_condense3)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;
	int i;
	char buf[512];

	for(i = 0; i < 1000; i++) {
		sprintf(buf, "amd%d", i);
		uck_ll_add_tail(ll, strdup(buf));
	}

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 1);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd[0-999]") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(advanced_condense4)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;
	int i;
	char buf[512];

	for(i = 0; i < 1000; i++) {
		sprintf(buf, "amd%03d", i);
		uck_ll_add_tail(ll, strdup(buf));
	}

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 1);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd[000-999]") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(advanced_condense5)
{
  uck_linklist_t      ll   = uck_ll_create();
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_ll_add_tail(ll, strdup("amd01"));
	uck_ll_add_tail(ll, strdup("amd03"));
	uck_ll_add_tail(ll, strdup("amd05"));
	uck_ll_add_tail(ll, strdup("amd07"));
	uck_ll_add_tail(ll, strdup("amd002"));
	uck_ll_add_tail(ll, strdup("amd004"));
	uck_ll_add_tail(ll, strdup("amd006"));
	uck_ll_add_tail(ll, strdup("amd008"));

	uck_str_range_condense(ll, out);

	fail_if(uck_ll_size(out) != 1);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd[01,002,03,004,05,006,07,008]") != 0);
	free(str);

	uck_ll_clear(ll);
	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand1)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("amd[0-3]", out, 0);

	fail_if(uck_ll_size(out) != 4);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd0") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd1") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd2") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd3") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand2)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("amd[1,3,5-7]", out, 0);

	fail_if(uck_ll_size(out) != 5);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd1") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd3") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd5") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd6") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd7") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand3)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("amd[8-10]", out, 0);

	fail_if(uck_ll_size(out) != 3);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd8") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd9") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd10") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand4)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("amd[08-10]", out, 0);

	fail_if(uck_ll_size(out) != 3);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd08") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd09") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd10") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand5)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;
	int i;
	int j;

	uck_str_range_expand_to_ll("[0-100]", out, 0);

	fail_if(uck_ll_size(out) != 101);

	for (i = 0; i < 101; i++) {
		str = uck_ll_pop_head(out);
		fail_if(sscanf(str, "%d", &j) != 1);
		fail_if(i != j);
		free(str);
	}

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand6)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("[1-3]bar", out, 0);

	fail_if(uck_ll_size(out) != 3);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "1bar") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "2bar") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "3bar") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand7)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("amd[09-10]foo[1,2]", out, 0);

	fail_if(uck_ll_size(out) != 4);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd09foo1") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd09foo2") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd10foo1") != 0);
	free(str);
	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "amd10foo2") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand8)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("7", out, 0);

	fail_if(uck_ll_size(out) != 1);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "7") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand9)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("foo9", out, 0);

	fail_if(uck_ll_size(out) != 1);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "foo9") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand10)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("[0-100", out, 0);

	fail_if(uck_ll_size(out) != 1);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "[0-100") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand11)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("[bar1-3]", out, 0);

	fail_if(uck_ll_size(out) != 1);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "[bar1-3]") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand12)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("bar[1-3", out, 0);

	fail_if(uck_ll_size(out) != 1);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "bar[1-3") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand13)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;

	uck_str_range_expand_to_ll("bar[1-3,foo]", out, 0);

	fail_if(uck_ll_size(out) != 1);

	str = uck_ll_pop_head(out);
	fail_if(strcmp(str, "bar[1-3,foo]") != 0);
	free(str);

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand14)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;
	int i;
	char buf[255];

	uck_str_range_expand_to_ll("amd[1-9,11-99,100,10]", out, 0);

	fail_if(uck_ll_size(out) != 100);

	for (i = 1; i < 101; i++) {
		snprintf(buf, sizeof(buf), "amd%d", i);
		str = uck_ll_pop_head(out);
		fail_if(strcmp(str, buf) != 0);
		free(str);
	}

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand15)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;
	int i;
	char buf[255];

	uck_str_range_expand_to_ll("amd[100,10-99,0-9]", out, 0);

	fail_if(uck_ll_size(out) != 101);

	for (i = 0; i < 101; i++) {
		snprintf(buf, sizeof(buf), "amd%d", i);
		str = uck_ll_pop_head(out);
		fail_if(strcmp(str, buf) != 0);
		free(str);
	}

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand16)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;
	int i;
	char buf[255];

	uck_str_range_expand_to_ll("amd[001-009,011-099,101,100,010]", out, 0);

	fail_if(uck_ll_size(out) != 101);

	for (i = 1; i < 102; i++) {
		snprintf(buf, sizeof(buf), "amd%03d", i);
		str = uck_ll_pop_head(out);
		fail_if(strcmp(str, buf) != 0);
		free(str);
	}

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand17)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;
	int i;
	char buf[255];

	uck_str_range_expand_to_ll("amd[100,010-099,000-009]", out, 0);

	fail_if(uck_ll_size(out) != 101);

	for (i = 0; i < 101; i++) {
		snprintf(buf, sizeof(buf), "amd%03d", i);
		str = uck_ll_pop_head(out);
		fail_if(strcmp(str, buf) != 0);
		free(str);
	}

	uck_ll_free(out);
}
END_TEST

START_TEST(basic_expand18)
{
  uck_linklist_t      out  = uck_ll_create();
	char *str;
	int i;
	char buf[255];

	uck_str_range_expand_to_ll("amd[100,010-099,000-009]", out, 1);

	fail_if(uck_ll_size(out) != 101);

	for (i = 0; i < 101; i++) {
		snprintf(buf, sizeof(buf), "amd%d", i);
		str = uck_ll_pop_head(out);
		fail_if(strcmp(str, buf) != 0);
		free(str);
	}

	uck_ll_free(out);
}
END_TEST

Suite *uck_str_suite (void)
{
  Suite *s = suite_create ("uck_str");

  TCase *tc;


  tc = tcase_create ("Basic Condense 1");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_condense1);

  tc = tcase_create ("Basic Condense 2");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_condense2);

  tc = tcase_create ("Basic Condense 3");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_condense3);

  tc = tcase_create ("Basic Condense 4");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_condense4);

  tc = tcase_create ("Basic Condense 5");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_condense5);

  tc = tcase_create ("Basic Condense 6");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_condense6);

  tc = tcase_create ("Basic Condense 7");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_condense7);

  tc = tcase_create ("Advanced Condense 1");
	suite_add_tcase (s, tc); tcase_add_test (tc,advanced_condense1);

  tc = tcase_create ("Advanced Condense 2");
	suite_add_tcase (s, tc); tcase_add_test (tc,advanced_condense2);

  tc = tcase_create ("Advanced Condense 3");
	suite_add_tcase (s, tc); tcase_add_test (tc,advanced_condense3);

  tc = tcase_create ("Advanced Condense 4");
	suite_add_tcase (s, tc); tcase_add_test (tc,advanced_condense4);

  tc = tcase_create ("Advanced Condense 5");
	suite_add_tcase (s, tc); tcase_add_test (tc,advanced_condense5);

  tc = tcase_create ("Basic Expand 1");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand1);

  tc = tcase_create ("Basic Expand 2");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand2);

  tc = tcase_create ("Basic Expand 3");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand3);

  tc = tcase_create ("Basic Expand 4");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand4);

  tc = tcase_create ("Basic Expand 5");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand5);

  tc = tcase_create ("Basic Expand 6");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand6);

  tc = tcase_create ("Basic Expand 7");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand7);

  tc = tcase_create ("Basic Expand 8");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand8);

  tc = tcase_create ("Basic Expand 9");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand9);

  tc = tcase_create ("Basic Expand 10");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand10);

  tc = tcase_create ("Basic Expand 11");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand11);

  tc = tcase_create ("Basic Expand 12");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand12);

  tc = tcase_create ("Basic Expand 13");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand13);

  tc = tcase_create ("Basic Expand 14");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand14);

  tc = tcase_create ("Basic Expand 15");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand15);

  tc = tcase_create ("Basic Expand 16");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand16);

  tc = tcase_create ("Basic Expand 17");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand17);

  tc = tcase_create ("Basic Expand 18");
	suite_add_tcase (s, tc); tcase_add_test (tc,basic_expand18);

  return s;
}


