#ifndef UCK_ASSERT_H
#define UCK_ASSERT_H
/******************************************************************************
 * File Name: uck_assert.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   12/21/2004
 * Modified:  $Id: uck_assert.h 4087 2005-08-02 20:34:51Z njones $
 *
 * Description: 
 *
 ******************************************************************************
 */

#include "ctypes.h"

#include <stdlib.h>

#ifdef PPID_ASSERT_SIGNAL
#include <stdlib.h>
#include <stdio.h>
#include <signal.h>
#  define ASSERT_SIGNALER() \
	do { \
		char *ppid_sig_getenv_str = getenv("DEJAQU_PPID"); \
		char *signum_sig_getenv_str = getenv("DEJAQU_ASSERT_SIGNUM"); \
		int   ppid_int; \
		int   signum_int; \
		if ((ppid_sig_getenv_str != NULL) && \
		    (1 == sscanf(ppid_sig_getenv_str, "%d", &ppid_int))) { \
			if ((signum_sig_getenv_str != NULL) && \
			    (1 == sscanf(signum_sig_getenv_str, "%d", &signum_int))) { \
				kill(ppid_int, signum_int); \
			} \
		} \
	} while(0)
#else
#  define ASSERT_SIGNALER()	EMPTY_MACRO
#endif

#ifdef DEBUG
#include <stdio.h>
#include <errno.h>
/* 
 * SYS_ASSERT works like assert for system calls,
 * it checks if the return values is less than zero and
 * dumps perror if it is, also aborts so the core file is
 * available
 */
#define SYS_ASSERT(x)\
	do{\
  		long M_ret = (long) (x);\
  		if(M_ret < 0){\
			fprintf(stdout, "%s:%d %s (ret: %ld errno: %d)\n", __FILE__,\
					__LINE__, #x, (long)M_ret, errno);\
    			perror("Assertion due to System Call Failed: ");\
			fflush(NULL); \
			ASSERT_SIGNALER(); \
			while(1);\
    			abort();\
  		}\
	}while(0)

/*
 * ELSE Guard can be used when the condition an if body is checking must be
 * exact, i.e. there is no catchall action that can be performed, It prints
 * the formatted error string to stderr and then asserts(0);
 *
 * if(cond == 1)
 * 	{..}
 * else if(cond == 2)
 * 	{..}
 * ELSE_GUARD("Unacceptable condition: %d\n", cond);
 */
#define ELSE_GUARD(fmt, args...)\
else \
do{\
	fprintf(stdout,"%s:%d ELSE_GUARD:", __FILE__, __LINE__);\
	fprintf(stdout, fmt, ##args);\
	assert(0);\
}while(0)

/* 
 * We do not include assert.h if we want an assert that doesn't use malloc().
 */
#ifdef STATIC_ASSERT

#	include<stdlib.h>

#	ifdef UCK_LOGGER

#		include<logger.h>
#		define assert(x)\
			do{\
				if(!(x)){\
					lprintf(LASRT, "Assert failed: (%s)\n", #x);\
					ASSERT_SIGNALER(); \
					while(1);\
					abort();\
				}\
			}while(0)

#	else /* Not UCK_LOGGER */

#		define assert(x)\
			do{\
				if(!(x)){\
					fprintf(stderr, "Static-Assert failed: (%s)\n", #x);\
					fprintf(stderr, "Static-Assert from:   %s:%d %s()\n", __FILE__, __LINE__, __FUNCTION__);\
					ASSERT_SIGNALER(); \
					while(1);\
					abort();\
				}\
			}while(0)

#	endif /* UCK_LOGGER */
#else /* Not STATIC_ASSERT */
#	include <assert.h>
#endif /* STATIC_ASSERT */

#else /* DEBUG not defined */
	#include <assert.h>
	#define SYS_ASSERT(x) (x)
	#define ELSE_GUARD(fmt, args...)	EMPTY_MACRO
#endif



#endif /* UCK_ASSERT_H */
