/******************************************************************************
 * File Name: uck_check.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   5/13/2005
 *
 * Description: Macros and types that make writing check unit tests easier
 *
 ******************************************************************************
 */
#ifndef UCK_CHECK_H
#define UCK_CHECK_H
#include <stdlib.h>
#include <stdio.h>
#include <check.h>

#include <uck_config.h>

//#define CHECK_DEBUG 1

#ifdef CHECK_DEBUG
#define CD(fmt, args...)\
	do{\
		printf((fmt), ##args);\
	}while(0)
#else
#define CD(fmt, args...) EMPTY_MACRO
#endif

#define DECLARE_SUITE_FUNC(a)	Suite * a (void);

struct uck_test {
	Suite *(*s)(void);
	enum fork_status fstat;
	enum print_output pmode;
};

/* Useful for tests in which a component manages a data buffer of some type and
 * you want to verify it was not corrupted
 */
static inline void 
pattern_fill(char* buffer, size_t sz)
{
	char *buf = buffer;
	size_t i, lc, uc, num;

	/* loop to repeatedly fill in buf with the pattern [0-9][a-z][A-Z]*/
	for(i = 0; i < sz;) {
		/* ascii value for [0-9] is 30-39 */
		for(num = 0; (num < 10) && (i < sz); num++, i++)
			*buf++ = num + '0';

		/* ascii value for [a-z] is 97-122 */
		for(lc = 0; (lc < 26) && (i < sz); lc++, i++)
			*buf++ = lc + 'a';
		
		/* ascii value for [A-Z] is 65-90 */
		for(uc = 0; (uc < 26) && (i < sz); uc++, i++)
			*buf++ = uc + 'A';
	}
}

static inline int
pre_post_pattern_match(const char* pre_test_buf, const char* post_test_buf,
		size_t range)
{
	const char *pre, *post;
	size_t i;

	pre  = pre_test_buf;
	post = post_test_buf;
	
	for(i = 0 ; i < range; i++)
		if(*pre++ != *post++) return FALSE;

	return TRUE;
}


#endif /* UCK_CHECK_H */
