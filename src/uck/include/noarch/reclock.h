/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * This implementation is based upon the post on the Apple mt-smp listserv:
 * http://lists.apple.com/archives/mt-smp/2002/Jun/msg00005.html
 *
 * $Id: reclock.h 2208 2005-04-12 19:58:00Z mheffner $
 */

#ifndef __RECLOCK_H__
#define __RECLOCK_H__

#include <stdint.h>
#include <pthread.h>

#include <ctypes.h>

/*
 * Recursive lock structure. This must be allocated so that it is
 * aligned on a 64/32-bit address. The fields should also be aligned
 * on 64/32-bit boundaries.
 */
struct uck_reclock {
	volatile buword_t	owner;
	volatile buword_t	count;
	pthread_mutex_t		mutex;
	buword_t		(*get_uniq)(void);
};

typedef struct uck_reclock *uck_reclock_t;

#define UCK_RECLOCK_CONSTRUCTOR(uniq_func)				\
	{ 0, 0, PTHREAD_MUTEX_INITIALIZER, uniq_func }

uck_reclock_t	uck_reclock_create(buword_t (*get_uniq)(void));
void		uck_reclock_lock(uck_reclock_t l);
void		uck_reclock_unlock(uck_reclock_t l);
int		uck_reclock_count(uck_reclock_t l);
void		uck_reclock_destroy(uck_reclock_t l);


#endif /* !__RECLOCK_H__ */
