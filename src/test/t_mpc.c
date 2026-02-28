/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: t_mpc.c 3775 2005-07-11 16:51:54Z mheffner $");


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <check.h>

#include "mpc.h"

#include "suites.h"

#define MAX_PROC	15
static pthread_t thrs[MAX_PROC];
static int port;

#define THR_FAIL_IF(cond, msg, arg...)		\
do {						\
	if ((cond)) {				\
		printf(msg "\n" , ##arg);	\
		mpc_kill_thrs();		\
		return NULL;			\
	}					\
} while (0)


static void	 mpc_kill_thrs(void);
static void	*mpc_thr_run(void *data);

static void
mpc_kill_thrs(void)
{
	int i;

	/* Cancel all threads but ourselves. */
	for (i = 0; i < MAX_PROC; i++)
		if (thrs[i] != pthread_self())
			pthread_cancel(thrs[i]);
}

static void *
mpc_thr_run(void *data)
{
	mpc_conn_t conn;
	int collect[MAX_PROC];
	int datav[MAX_PROC];
	int i, me;

	conn = (mpc_conn_t)data;

	if (mpc_get_rank(conn) == 0)
		THR_FAIL_IF(mpc_startup(conn, NULL, -1) != 0,
		    "Failed to startup master");
	else
		THR_FAIL_IF(mpc_startup(conn, "127.0.0.1", port) != 0,
		    "Failed to startup slave");

	memset(collect, 0xd0, sizeof(collect));
	me = mpc_get_rank(conn);
	THR_FAIL_IF(mpc_scatter_all(conn, &me, sizeof(me), collect) != 0,
	    "Failed to scatter all");

	for (i = 0; i < MAX_PROC; i++)
		THR_FAIL_IF(collect[i] != i,
		    "Incorrect collect in scatter() (at %d, got %d)",
		    i, collect[i]);

	/* test matrix tranpose
	 *
	 * Send out a vector of monotonically increasing integers
	 * added to our current rank. We should get back exactly the
	 * same. ;-)
	 */
	memset(collect, 0xd0, sizeof(collect));
	for (i = 0; i < MAX_PROC; i++)
		datav[i] = i + me;

	THR_FAIL_IF(mpc_scatterv_all(conn, datav, sizeof(int), collect) != 0,
	    "Failed to execute scatterv()");

	for (i = 0; i < MAX_PROC; i++)
		THR_FAIL_IF(collect[i] != datav[i],
		    "Rank %d: Collect result from scatterv incorrect (at %d: want: %d, got %d)",
		    me, i, datav[i], collect[i]);

	THR_FAIL_IF(mpc_barrier(conn) != 0, "Barrier failed");

	return conn;
}

START_TEST(mpc_core)
{
	mpc_conn_t conn[MAX_PROC];
	int i;
	void *ret;

	conn[0] = mpc_create(0, MAX_PROC, &port);
	fail_if(conn[0] == NULL,
	    "Failed to create connection");
	if (conn[0] == NULL)
		return;

	for (i = 1; i < MAX_PROC; i++) {
		conn[i] = mpc_create(i, MAX_PROC, NULL);
		if (conn[i] == NULL) {
			fail_if(conn[i] == NULL,
			    "Failed to create slave server");
			return;
		}
	}

	for (i = 0; i < MAX_PROC; i++) {
		fail_if(pthread_create(&thrs[i], NULL, mpc_thr_run, conn[i]),
		    "Failed to start thread %d", i);
	}

	for (i = 0; i < MAX_PROC; i++) {
		pthread_join(thrs[i], &ret);
		fail_if(ret == NULL, "Thread %d failed", i);
		if (ret == NULL)
			return;
	}

	for (i = 0; i < MAX_PROC; i++) {
		mpc_shutdown(conn[i]);
		mpc_destroy(conn[i]);
	}
}
END_TEST

Suite *
mpc_suite(void)
{
	Suite *s = suite_create("MPC");
	TCase *tc_core = tcase_create("Core");

	suite_add_tcase(s, tc_core);

	tcase_add_test(tc_core, mpc_core);

	return s;
}



