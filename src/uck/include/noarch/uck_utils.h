/*
 * $Id: uck_utils.h 3571 2005-06-27 19:27:43Z njones $
 */

#ifndef __UCK_UTILS_H__
#define __UCK_UTILS_H__

#include <errno.h>
#include <sys/types.h>	/* size_t */
#include <time.h>
#include <uck_assert.h>

void	uck_hexdump(int fd, void *start, size_t len);

static inline int
uck_sleep_timespec(struct timespec *ts)
{
	struct timespec req, rem;
	int ret;

	ret = 0;
	req = *ts;
	while (req.tv_sec > 0 || req.tv_nsec > 0) {
		ret = nanosleep(&req, &rem);

		if (ret == -1 && errno == EINTR) {
			req = rem;
			continue;
		} else
			break;
	}

	return ret;
}

/* Takes sleep time in floating point seconds. */
static inline int
uck_sleep_double(double sleep_secs)
{
	struct timespec ts;

	ts.tv_sec = (time_t)sleep_secs;
	ts.tv_nsec = (long) ((sleep_secs - (double)ts.tv_sec) * 1.0e+9);

	return uck_sleep_timespec(&ts);
}

/*
 * Sleep for a specified period of time, use non-deprecated system
 * calls and allow the user to specify the sleep in whichever format
 * he prefers
 */
typedef enum{SEC, MSEC, USEC, NSEC} time_unit_t;

static inline int
uck_sleep(time_unit_t unit, int time)
{
	struct timespec sleep_interval;

	switch(unit) {
		case SEC:
			sleep_interval.tv_sec = time;
			sleep_interval.tv_nsec = 0;
			break;

			/*XXX: break out hacker's handbook and
			 * get rid of multiplication
			 */
		case MSEC:
			sleep_interval.tv_sec = 0;
			sleep_interval.tv_nsec = time * 1000000;
			break;

		case USEC:
			sleep_interval.tv_sec = 0;
			sleep_interval.tv_nsec = time * 1000;
			break;
			
		case NSEC:
			sleep_interval.tv_sec = 0;
			sleep_interval.tv_nsec = time;
			break;

		default:
			assert(0);
			sleep_interval.tv_sec = 0;
			sleep_interval.tv_nsec = 0;
			break;
	}

	return uck_sleep_timespec(&sleep_interval);
}

/* branch-free implementation of a "Number of leading zeros"
 * taken verbatim from pg 80 of "Hackers Delight"
 * Depends on sizeof(int) == 32 bits */
static inline int
uck_nlz(unsigned int x)
{
	int y, m, n;

	assert(sizeof(x) == 4);

	y = 0 - (x >> 16);	/* if left half of x is 0 		*/
	m = (y >> 16) & 16;	/* set n=16. If left half 		*/
	n = 16 - m;		/* is nonzero, set n=0 and 		*/
	x = x >> m;		/* shift x right 16.			*/
				/* Now x is of the form 0000xxxx. 	*/

	y = x - 0x100;		/* if positions 8-15 are 0,		*/
	m = (y >> 16) & 8;	/* add 8 to n and shift x left 8	*/
	n = n + m;
	x = x << m;

	y = x - 0x1000;		/* if positions 12-15 are 0,		*/
	m = (y >> 16) & 4;	/* add 4 to n and shift x left 4	*/
	n = n + m;
	x = x << m;

	y = x - 0x4000;		/* if positions 14-15 are 0,		*/
	m = (y >> 16) & 2;	/* add 2 to n and shift x left 2	*/
	n = n + m;
	x = x << m;

	y = x >> 14;		/* set y = 0, 1, 2, or 3.		*/
	m = y & ~(y >> 1);	/* set m = 0, 1, 2, or 2 resp.		*/
	return n + 2 - m;
}

/* branch/multiply/divide free implementation of floor[LOG2(X)]
 * when X is a 32 bit number
 */
static inline int
uck_ilog2(unsigned int x)
{
	assert(sizeof(x) == 4);
	return 31 - uck_nlz(x);
}

/* branch-free implementation to round a number down to the
 * nearest power of two when X is a 32 bit number
 */
static inline int
uck_flp2(unsigned int x)
{
	assert(sizeof(x) == 4);
	
	x |= (x >> 1);
	x |= (x >> 2);
	x |= (x >> 4);
	x |= (x >> 8);
	x |= (x >> 16);

	return (x - (x >> 1));
}

/* branch-free implementation to round a number up to the
 * nearest power of two when X is a 32 bit number
 */
static inline int
uck_clp2(unsigned int x)
{
	assert(sizeof(x) == 4);
	
	x = x - 1;
	x = x | (x >>  1);
	x = x | (x >>  2);
	x = x | (x >>  4);
	x = x | (x >>  8);
	x = x | (x >> 16);

	return x + 1;
}

#endif /* !__UCK_UTILS_H__ */
