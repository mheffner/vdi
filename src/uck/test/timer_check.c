/*
 * $Id: timer_check.c 3164 2005-05-30 14:44:15Z jruscio $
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
#include <timercmp.h>
#include <uck_timer.h>
#include <uck_utils.h>

//will be used to test how many timers have gone off
int timer_count;
struct timeval init_time;

//will be called every 10 ms
static void timer_increment(void){
	timer_count++;
}

/*
 * The Util tests
 */

START_TEST(test_timer_cmp_lt)
{
	struct uck_timer t1, t2;

	/* get two differing times to compare */
	gettimeofday(&(t1.time), NULL);
	uck_sleep(MSEC, 300);
	gettimeofday(&(t2.time), NULL);

	/* check the only usec differ case */
	fail_unless(uck_tv_cmp(&t1.time, &t2.time, <), NULL);
	fail_unless(!uck_tv_cmp(&t1.time, &t1.time, <), NULL);
	fail_unless(!uck_tv_cmp(&t2.time, &t1.time, <), NULL);

	/* check the sec differ case */
	t2.time.tv_sec += 4;
	fail_unless(uck_tv_cmp(&t1.time, &t2.time, <), NULL);
	fail_unless(!uck_tv_cmp(&t1.time, &t1.time, <), NULL);
	fail_unless(!uck_tv_cmp(&t2.time, &t1.time, <), NULL);
}
END_TEST


/*
 * The Core tests
 */

int reg_test_idx = 0;
int reg_test_arr[6]={-1};

static int ms_512 = 5;
static int ms_256 = 4;
static int ms_128 = 3;
static int ms_64  = 2;
static int ms_32  = 1;
static int ms_16  = 0;

static void
dvtimer_core_setup(void)
{
	int i;
	timer_count = 0;

	for(i=0;i<6;i++)
		reg_test_arr[i] = -1;

	reg_test_idx = 0;

	gettimeofday(&init_time, NULL);
	uck_timer_init(timer_increment);
}

static void dvtimer_core_teardown(void)
{
	uck_timer_shutdown();
	timer_count = 0;
}

/* The unit tests */
START_TEST(test_10_ms_timer){
	int count;
	struct timeval start, end, result;

	gettimeofday(&start, NULL);

	/* should be about 30 increments to the timer */
	uck_sleep(MSEC, 305);
	count = timer_count;

	/* get the current time */
	gettimeofday(&end, NULL);

	uck_tv_sub(&end, &start, &result);

	/* The amount of times the function was called can be one more then
	 * we expected in the case that the timer was set less than 10ms before
	 * the kernel timer goes off, so the first timer can go off early and
	 * throw the count off by one
	 */
	fail_unless( 29 <= timer_count && 31 >= timer_count,
			"The 10 ms timer failed with %d\n", timer_count);

#if 0
	printf("Had %d iterations of the counter, expected 30\n", timer_count);
#endif
}
END_TEST


static void
add_val_to_sum(uck_timer_t timer)
{
	int val = *((int*)timer->data);
	reg_test_arr[reg_test_idx++] = val;
	free(timer);
}


START_TEST(test_register_timer)
{
	int i;

	/* register all the timers out of order */
	uck_timer_register(512, add_val_to_sum, (void*)&ms_512);
	uck_timer_register(64,  add_val_to_sum, (void*)&ms_64);
	uck_timer_register(128, add_val_to_sum, (void*)&ms_128);
	uck_timer_register(16,  add_val_to_sum, (void*)&ms_16);
	uck_timer_register(32,  add_val_to_sum, (void*)&ms_32);
	uck_timer_register(256, add_val_to_sum, (void*)&ms_256);

	/* now test that they expired in proper order */
#ifdef DEBUG_OFF
	printf("\n\n");
	print_time();
#endif

	/* biggest timer is 512 ms so we will attempt to wait 600 ms */
	uck_sleep(MSEC, 600);

	for(i=0;i<6;i++)
	  fail_unless(reg_test_arr[i] == i, NULL);

	/* This test currently only tests that the timers expired in the 
	 * proper order, the stricter test, that ensured they were going
	 * off in the proper order AND at approximately proper interval,
	 * is #if 0'd out below.
	 */
#if 0
	/* 16 ms test */
	uck_sleep(MSEC, 25);
	fail_unless(reg_test_sum == 8, NULL);
	printf("\nExpected sum 8, found %d\n", reg_test_sum);
	print_time();

	/* 32 ms test */
	uck_sleep(MSEC, 25);
	fail_unless(reg_test_sum == 15, NULL);
	printf("\nExpected sum 15, found %d\n", reg_test_sum);
	print_time();

	/* 64 ms test */
	uck_sleep(MSEC, 42);
	fail_unless(reg_test_sum == 21, NULL);
	printf("\nExpected sum 21, found %d\n", reg_test_sum);
	print_time();

	/* 128 ms test */
	uck_sleep(MSEC, 74);
	fail_unless(reg_test_sum == 26, NULL);
	printf("\nExpected sum 26, found %d\n", reg_test_sum);
	print_time();

	/* 256 ms test */
	uck_sleep(MSEC, 140);
	fail_unless(reg_test_sum == 30, NULL);
	printf("\nExpected sum 30, found %d\n", reg_test_sum);
	print_time();

	/* 512 ms test */
	uck_sleep(MSEC, 270);
	fail_unless(reg_test_sum == 33, NULL);
	printf("\nExpected sum 33, found %d\n", reg_test_sum);
	print_time();
#endif

}
END_TEST


START_TEST(test_unuck_timer_register)
{
	uck_timer_t timers[6];
	int i;

	/* register all the timers out of order */
	timers[5] = uck_timer_register(512, add_val_to_sum, (void*)&ms_512);
	timers[2] = uck_timer_register(64, add_val_to_sum, (void*)&ms_64);
	timers[3] = uck_timer_register(128, add_val_to_sum, (void*)&ms_128);
	timers[0] = uck_timer_register(16, add_val_to_sum, (void*)&ms_16);
	timers[1] = uck_timer_register(32, add_val_to_sum, (void*)&ms_32);
	timers[4] = uck_timer_register(256, add_val_to_sum, (void*)&ms_256);

	/* now remove two of them */
	uck_timer_unregister(timers[2]);
	uck_timer_unregister(timers[4]);

	/* now test that they expired in proper order */
#ifdef DEBUG_OFF
	printf("\n\n");
	print_time();
#endif

	/* biggest timer is 512 ms so we will attempt to wait at least 600 ms */
	uck_sleep(MSEC, 600);

	i=0;
	fail_unless(reg_test_arr[i++] == 0, NULL);
	fail_unless(reg_test_arr[i++] == 1, NULL);
	fail_unless(reg_test_arr[i++] == 3, NULL);
	fail_unless(reg_test_arr[i++] == 5, NULL);
	fail_unless(reg_test_arr[4] == reg_test_arr[5], NULL);
	fail_unless(reg_test_arr[4] == -1, NULL);
}
END_TEST


Suite *dvtimer_suite (void)
{
	Suite *s = suite_create ("uck_timer");

	/* add the util tests */
	TCase *tc_util_timer = tcase_create ("uck_timer_util");
	suite_add_tcase (s, tc_util_timer);
	tcase_add_test(tc_util_timer, test_timer_cmp_lt);

	/* add the normal execution tests */
	TCase *tc_core_timer = tcase_create ("uck_timer_core");
	suite_add_tcase (s, tc_core_timer);
	tcase_add_checked_fixture(tc_core_timer, dvtimer_core_setup,
			dvtimer_core_teardown);
	tcase_add_test(tc_core_timer, test_10_ms_timer);
	tcase_add_test(tc_core_timer, test_register_timer);
	tcase_add_test(tc_core_timer, test_unuck_timer_register);

	return s;
}

