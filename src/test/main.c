/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: main.c 3773 2005-07-11 16:31:35Z mheffner $
 */

#include <stdlib.h>
#include <check.h>

#include "suites.h"


int main(int ac, char **av)
{
	int nf;
	Suite *s = vbuf_suite();
	SRunner *sr = srunner_create(s);

	srunner_set_fork_status(sr, CK_NOFORK);
	srunner_run_all(sr, CK_NORMAL);
	nf = srunner_ntests_failed(sr);
	srunner_free(sr);

	s = mpc_suite();
	sr = srunner_create(s);

	srunner_set_fork_status(sr, CK_NOFORK);
	srunner_run_all(sr, CK_NORMAL);
	nf += srunner_ntests_failed(sr);
	srunner_free(sr);

	return (nf == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
