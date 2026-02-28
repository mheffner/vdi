/*
 * $Id: uck_str_t.c 4109 2005-08-03 16:19:35Z mheffner $
 */
#include <stdlib.h>
#include <check.h>
#include <sys/resource.h>

Suite* uck_str_suite();

int
main (void)
{
	int number_failed = 0;
	struct rlimit rlim;

	rlim.rlim_cur = 50 * 1024 * 1024;
	rlim.rlim_max = 50 * 1024 * 1024;
	
	setrlimit(RLIMIT_DATA, &rlim);

	/*
	 * create all the suite_runners
	 * for some reason a single srunner with multiple suite only outputs the
	 * message "All 1 tests passed"
	 */

	/*
	 * choose the fork mode, set this to CK_NOFORK if you wish to
	 * gdb the unit tests for segfault resolution
	 * CK_FORK otherwise
	 */

	/*
	 * THERE IS A BUG IN 0.8.4 in CK_NOFORK WHERE A LARGE NUMBER OF
	 * FAILED TESTS WILL OVERFLOW AND SHOW UP AS PASSING
	 * SUCCESSFULLY
	 * 
	 * CK_NOFORK SHOULD ONLY BE USED TO DEBUG A SEGFAULT AND
	 * THEN SWITCHED BACK
	 */
	Suite *hls = uck_str_suite();
	SRunner *uck_str_run = srunner_create (hls);
#ifndef NOFORK
	srunner_set_fork_status(uck_str_run, CK_FORK);
#else
	srunner_set_fork_status(uck_str_run, CK_NOFORK);
#endif
	srunner_run_all (uck_str_run, CK_VERBOSE);

	number_failed += srunner_ntests_failed (uck_str_run);

	return (number_failed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;

}
