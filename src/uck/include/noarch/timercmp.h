/*
 *
 *  $Id: timercmp.h 976 2005-01-24 17:25:29Z mheffner $
 */
#ifndef __TIMERCMP_H__
#define __TIMERCMP_H__

/* Misc. macros for comparing and manipulating struct timevals. */

/*
 * Clear a timeval and check whether a timeval has been set.
 */
#define uck_tv_clear(tvp)	(tvp)->tv_sec = (tvp)->tv_usec = 0
#define uck_tv_isset(tvp)	((tvp)->tv_sec || (tvp)->tv_usec)

/*
 * Compare two timevals: tvp <cmp> uvp
 * 	where cmp is: ==, <, >, <=, >=
 */
#define uck_tv_cmp(tvp, uvp, cmp)					\
	(((tvp)->tv_sec == (uvp)->tv_sec) ?				\
		((tvp)->tv_usec cmp (uvp)->tv_usec) :			\
		((tvp)->tv_sec cmp (uvp)->tv_sec))

/*
 * Add two timevals: vvp = tvp + uvp
 */
#define uck_tv_add(tvp, uvp, vvp)					\
	do {								\
		(vvp)->tv_sec = (tvp)->tv_sec + (uvp)->tv_sec;		\
		(vvp)->tv_usec = (tvp)->tv_usec + (uvp)->tv_usec;	\
		if ((vvp)->tv_usec >= 1000000) {			\
			(vvp)->tv_sec++;				\
			(vvp)->tv_usec -= 1000000;			\
		}							\
	} while (0)

/*
 * Subtract two timevals: vvp = tvp - uvp
 */
#define uck_tv_sub(tvp, uvp, vvp)					\
	do {								\
		(vvp)->tv_sec = (tvp)->tv_sec - (uvp)->tv_sec;		\
		(vvp)->tv_usec = (tvp)->tv_usec - (uvp)->tv_usec;	\
		if ((vvp)->tv_usec < 0) {				\
			(vvp)->tv_sec--;				\
			(vvp)->tv_usec += 1000000;			\
		}							\
	} while (0)


#endif /* __TIMERCMP_H__ */
