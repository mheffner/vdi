/*
 * $Id: hashbin_t.c 3632 2005-06-30 14:15:31Z mheffner $
 */
#include <stdlib.h>
#include <check.h>

Suite* hashbin_suite();

int
main (void)
{

	int number_failed = 0;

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
	Suite *hls = hashbin_suite();
	SRunner *hashbinrun = srunner_create (hls);
	srunner_set_fork_status(hashbinrun, CK_FORK);
	srunner_run_all (hashbinrun, CK_NORMAL);

	number_failed += srunner_ntests_failed (hashbinrun);

	return (number_failed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;

}
