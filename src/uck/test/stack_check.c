/******************************************************************************
 * File Name: stack_check.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   9/18/2004
 * Modified:  $Id: stack_check.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: Tests the stack 
 * 
 ******************************************************************************
 */
#include <check.h>
#include <uck_stack.h>

#define ELEM_COUNT 1024

/******************************************************************************
 * Name: Test fixture
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 9/18/2004
 ******************************************************************************
 */
uck_stack_t core_stk;
int64_t pre_stk_data[1024], post_stk_data[1024];

void
stk_core_setup(void)
{
	int64_t i;

	core_stk = uck_stk_create();

	/* seed pre_stk_data */
	for(i = 0; i < ELEM_COUNT; i++)
		pre_stk_data[i] = rand();
}

void
stk_core_teardown(void)
{
	uck_stk_free(core_stk);
}

/******************************************************************************
 * Name: test_create_stk
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 9/18/2004
 * Description:
 *
 ******************************************************************************
 */
START_TEST(test_create_stk)
{
	uck_stack_t stk;

	stk = uck_stk_create();

	fail_unless(uck_stk_depth(stk) == 0, "Created stack isn't empty");

	uck_stk_free(stk);
}
END_TEST

/******************************************************************************
 * Name: test_push_pop_stk
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 9/18/2004
 * Description: Tests the pushing and popping capabilities of the stack
 *
 ******************************************************************************
 */
START_TEST(test_push_pop_stk)
{
	int64_t i;

	/* test empty stack case */
	fail_unless(uck_stk_pop(core_stk) == NULL, "Empty stack pops non-NULL");
	
	/* load the stack */
	for(i = 0;i < ELEM_COUNT; i++)
	{
		uck_stk_push(core_stk, &(pre_stk_data[i]));
		fail_unless(uck_stk_depth(core_stk) == i+1, 
				"Stack reports wrong depth");
	}

	/* unload the stack */
	for(i = ELEM_COUNT-1; i >= 0; i--)
	{
		post_stk_data[i] = *((int64_t *) uck_stk_pop(core_stk));
		fail_unless(uck_stk_depth(core_stk) == i, 
				"Stack reports wrong depth %d != %d",
				uck_stk_depth(core_stk),i);
	}
	
	/* check elements */
	for(i = 0; i < ELEM_COUNT; i++)
		fail_unless(pre_stk_data[i] == post_stk_data[i], 
				"Stack corrupted data");
	
	/* test empty stack case */
	fail_unless(uck_stk_pop(core_stk) == NULL, "Empty stack pops non-NULL");
}
END_TEST

/******************************************************************************
 * Name: Suite generation
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 9/18/2004
 ******************************************************************************
 */
Suite *
stack_suite (void)
{
	Suite *s = suite_create ("Stack");

	/* Add the creation test */
	TCase *tc_create_stk = tcase_create("create_stk");
	suite_add_tcase(s, tc_create_stk);
	tcase_add_test(tc_create_stk, test_create_stk);

	/* Add normal execution tests */
	TCase *tc_core_stk = tcase_create("core_stk");
	suite_add_tcase(s, tc_core_stk);
	tcase_add_checked_fixture(tc_core_stk, stk_core_setup, stk_core_teardown);
	tcase_add_test(tc_core_stk, test_push_pop_stk);

	return s;
}



