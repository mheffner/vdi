/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: reclock_check.c 4190 2005-08-09 14:49:06Z mheffner $
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#ifdef __linux__
#include <sys/types.h>
#include <unistd.h>
#endif

#include <check.h>

#include "reclock.h"

void
foorec(uck_reclock_t lock, int a)
{

	if (a > 5)
		return;
	uck_reclock_lock(lock);

	if (uck_reclock_count(lock) != a)
		printf("Lock count bad: want: %d, got: %d\n",
		    a, uck_reclock_count(lock));

	foorec(lock, a+1);

	uck_reclock_unlock(lock);
}

void *
foostart(void *l)
{
	struct timespec ts;

	ts.tv_sec = 0;
	ts.tv_nsec = ((long)random() % 5) * 1000000;
	nanosleep(&ts, NULL);
	
	foorec((uck_reclock_t)l, 1);
	return NULL;
}

static buword_t
get_uniq(void)
{

#ifdef __linux__
	return (buword_t)getpid();
#elif defined(__APPLE__)
	return (buword_t)pthread_self();
#else
	#error "No such unique function."
#endif
}

#define NUMTHREADS	5240

START_TEST(reclock_check)
{
	struct uck_reclock lock = UCK_RECLOCK_CONSTRUCTOR(get_uniq);
	pthread_t threads[NUMTHREADS];
	int i;

	srandom(time(NULL));

	for (i = 0; i < NUMTHREADS; i++)
		fail_unless(pthread_create(&threads[i],
				NULL, foostart, &lock) != -1,
		    "Can't create thread (%d)\n", i);

	for (i = 0; i < NUMTHREADS; i++)
		pthread_join(threads[i], NULL);
}
END_TEST

Suite *
reclock_suite(void)
{
	Suite *s = suite_create("Recursive Lock");

	TCase *tc = tcase_create("reclock check");

	tcase_add_test(tc, reclock_check);

	suite_add_tcase(s, tc);

	return s;
}
