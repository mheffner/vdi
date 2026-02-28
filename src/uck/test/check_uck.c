/*
 * $Id: check_uck.c 3884 2005-07-19 16:11:00Z mheffner $
 */

#include <uck_check.h>

/***************************************************
 * Forward declaration of all the suite() methods. *
 ***************************************************
 *
 * Add the suite definition using the DECLARE_SUITE_FUNC() macro.
 */
DECLARE_SUITE_FUNC(dvtimer_suite);
DECLARE_SUITE_FUNC(pq_suite);
DECLARE_SUITE_FUNC(bst_suite);
DECLARE_SUITE_FUNC(cb_suite);
DECLARE_SUITE_FUNC(cfg_suite);
DECLARE_SUITE_FUNC(ivb_suite);
DECLARE_SUITE_FUNC(stack_suite);
DECLARE_SUITE_FUNC(rbtree_suite);
DECLARE_SUITE_FUNC(linklist_suite);
DECLARE_SUITE_FUNC(hashtable_suite);
DECLARE_SUITE_FUNC(hashbin_suite);
DECLARE_SUITE_FUNC(reclock_suite);

DECLARE_SUITE_FUNC(uck_str_suite);
DECLARE_SUITE_FUNC(uck_range_suite);

DECLARE_SUITE_FUNC(thrpool_suite);
/* DECLARE_SUITE_FUNC(pagemap_suite);	*/



int
main (void)
{
	/*************************************************************
	 * Definition of suite methods to run. Add methods here with *
	 * fork and print mode.                                      *
	 *************************************************************
	 */

#ifndef TEST_VERBOSE
//#define TEST_VERBOSE CK_VERBOSE
#define TEST_VERBOSE CK_NORMAL
#endif

#ifndef TEST_MODE
#define TEST_MODE CK_NOFORK
//#define TEST_MODE CK_FORK
#endif

	struct uck_test tests[] =
	    {
		    {	dvtimer_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	bst_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	rbtree_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	reclock_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	pq_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	cb_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	cfg_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	ivb_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	stack_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	hashtable_suite,	TEST_MODE,	TEST_VERBOSE },
		    {	hashbin_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	linklist_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	uck_range_suite,	TEST_MODE,	TEST_VERBOSE },
		    {	uck_str_suite,		TEST_MODE,	TEST_VERBOSE },
		    {	thrpool_suite,		CK_NOFORK,	TEST_VERBOSE },
#if 0
		    {	pagemap_suite,		TEST_MODE,	TEST_VERBOSE },
#endif



		    {	NULL,			TEST_MODE,	TEST_VERBOSE },
	    };

	/****************************************************************
	 *              NOTHING BELOW HERE SHOULD BE CHANGED!           *
	 ****************************************************************
	 */
	int nfail, i;
	SRunner *run;

	for (i = 0, nfail = 0; tests[i].s != NULL; i++) {
		run = srunner_create(tests[i].s());
		srunner_set_fork_status(run, tests[i].fstat);

		srunner_run_all(run, tests[i].pmode);
		nfail += srunner_ntests_failed(run);

		srunner_free(run);
	}

	/* uncomment for MallocDebug */
	/* while(1); */

	return (nfail == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
