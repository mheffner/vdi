/*
 * $Id: uck_macros.h 2797 2005-05-16 14:02:57Z mheffner $
 */
#ifndef __UCK_MACROS_H__
#define __UCK_MACROS_H__

/*
 * Malloc wrappers -- add debugging? (preferably handled locally)
 */
#define wcalloc(a, b)		calloc(a, b)
#define wmalloc(a)		malloc(a)
#define wfree(a)		free(a)
#define wrealloc(a, b)		realloc(a, b)

/*
 * Error code checks (should be handled locally).
 */

#ifdef DEBUG

#define ec_cmp(expr, err)				\
do {							\
	if ((intptr_t) (expr) == (intptr_t) (err)) {	\
		fprintf(stderr, "%s", #expr);		\
		assert(0);				\
	}						\
} while (0)
#define ec_nzero(expr)					\
do {							\
	if ((intptr_t) (expr) != 0) {			\
		fprintf(stderr, "%s", #expr);		\
		assert(0);				\
	}						\
} while (0)

#define ec_neg1(expr)		ec_cmp(expr, -1)
#define ec_null(expr)		ec_cmp(expr, NULL)
#define ec_zero(expr)		ec_cmp(expr, 0)
#define ec_eof(expr)		ec_cmp(expr, EOF)

#else

#define ec_cmp(expr, err)	expr
#define ec_nzero(expr)		expr
#define ec_neg1(expr)		expr
#define ec_null(expr)		expr
#define ec_zero(expr)		expr
#define ec_eof(expr)		expr

#endif

/*
 * POSIX threads shorthand.
 */
#ifdef DEBUG

#define pcreate(t, f)		ec_nzero(pthread_create(t, NULL, f, NULL))
#define pjoin(t)		ec_nzero(pthread_join(t, NULL))
#define pminit(m)		ec_nzero(pthread_mutex_init(m, NULL))
#define pmlock(m)		ec_nzero(pthread_mutex_lock(m))
#define pmunlock(m)		ec_nzero(pthread_mutex_unlock(m))
#define pcinit(c)		ec_nzero(pthread_cond_init(c, NULL))
#define pcsignal(c)		ec_nzero(pthread_cond_signal(c))
#define pcwait(c, m)		ec_nzero(pthread_cond_wait(c, m))

#else

#define pcreate(t, f)		pthread_create(t, NULL, f, NULL)
#define pjoin(t)		pthread_join(t, NULL)
#define pminit(m)		pthread_mutex_init(m, NULL)
#define pmlock(m)		pthread_mutex_lock(m)
#define pmunlock(m)		pthread_mutex_unlock(m)
#define pcinit(c)		pthread_cond_init(c, NULL)
#define pcsignal(c)		pthread_cond_signal(c)
#define pcwait(c, m)		pthread_cond_wait(c, m)

#endif

#endif /* !__UCK_MACROS_H__ */
