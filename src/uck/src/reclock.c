/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * This implementation is based upon the post on the Apple mt-smp listserv:
 * http://lists.apple.com/archives/mt-smp/2002/Jun/msg00005.html
 */

#include <ctypes.h>
__RCSID("$Id: reclock.c 4423 2005-09-09 19:41:53Z jruscio $");

#include <stddef.h>
#ifdef __linux__
#define _XOPEN_SOURCE 600
#endif
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

#include <uck_assert.h>

#include "reclock.h"

/*
 * Implement recursive locking using the Pthreads library. In the
 * standard implementation of pthreads there are no mechanisms for
 * recursive locking.  We implement a recursive lock by creating a
 * simple reference counted structure that stores the identity of the
 * current lock owner. To lock the structure we test whether we
 * currently own the lock and if so simply increase the reference
 * counter. If we don't own it, we lock the mutex and set the count at
 * one. When unlocking we decrement the reference count and unlock the
 * mutex only when the reference count equals zero.
 *
 * The tricky part is ensuring that the 'test' operation is atomic. We
 * must ensure that both the identifier for the current thread and the
 * identifier of the current lock owner are aligned on a 64-bit
 * boundary (thread identifiers are 64-bits on AMD64) so that we can
 * move them each atomically into registers for the compare
 * instruction.
 */


/* These macros are used for testing compile time conditionals. */
#define CHECK_COMPILE_TIME(x)	extern char _UNIQUENAME[1 / (int)(x)]
#define _UNIQUENAME		_MAKEUNIQUENAMEWRAP(__LINE__)
#define _MAKEUNIQUENAMEWRAP(x)	_MAKEUNIQUENAME(x)
#define _MAKEUNIQUENAME(str)	_checkcompileunique ## str

/* Test that the word size is a multiple of 64-bits. */
#define CHECK_WORDSIZE_64BIT(x)	(((x) & (8 - 1)) == 0)

/* Test that the word size is a multiple of 32-bits. */
#define CHECK_WORDSIZE_32BIT(x)	(((x) & (4 - 1)) == 0)

#if MACHINE_WORD_LENGTH == 64
#define CHECK_WORDSIZE(x)	CHECK_WORDSIZE_64BIT(x)
#else
#define CHECK_WORDSIZE(x)	CHECK_WORDSIZE_32BIT(x)
#endif

/* Ensure thread identifiers are the right size. */
CHECK_COMPILE_TIME(CHECK_WORDSIZE(offsetof(struct uck_reclock, owner)));
CHECK_COMPILE_TIME(CHECK_WORDSIZE(offsetof(struct uck_reclock, count)));
CHECK_COMPILE_TIME(CHECK_WORDSIZE(offsetof(struct uck_reclock, mutex)));

uck_reclock_t
uck_reclock_create(buword_t (*get_uniq)(void))
{
	uck_reclock_t l;

#ifdef __linux__
	posix_memalign((void **)&l, sizeof(buword_t),
	    sizeof(struct uck_reclock));
#else
	l = (uck_reclock_t)malloc(sizeof(struct uck_reclock));
#endif
	assert(CHECK_WORDSIZE((uintptr_t)l));
	if (l != NULL) {
		l->owner = 0;
		l->count = 0;
		l->get_uniq = get_uniq;
		if (pthread_mutex_init(&l->mutex, NULL) == -1) {
			free(l);
			l = NULL;
		}
	}
	return l;
}

void
uck_reclock_lock(uck_reclock_t l)
{
	buword_t me;

	assert(CHECK_WORDSIZE((uintptr_t)l));
	assert(CHECK_WORDSIZE((uintptr_t)&me));

	me = l->get_uniq();
	if (me == l->owner)
		l->count++;
	else {
#ifdef __APPLE__
		while(pthread_mutex_trylock(&l->mutex));
#else
		if (pthread_mutex_lock(&l->mutex) != 0)
			abort();
#endif
		l->owner = me;
		l->count = 1;
	}
}

void
uck_reclock_unlock(uck_reclock_t l)
{
	buword_t me;

	assert(CHECK_WORDSIZE((uintptr_t)l));
	assert(CHECK_WORDSIZE((uintptr_t)&me));

	me = l->get_uniq();
	assert(me == l->owner);

	l->count--;
	if (l->count == 0) {
		l->owner = 0;
		if (pthread_mutex_unlock(&l->mutex) != 0)
			abort();
	}
}

/* This function assumes we already have the lock. */
int
uck_reclock_count(uck_reclock_t l)
{

	return l->count;
}

void
uck_reclock_destroy(uck_reclock_t l)
{

	/* assume no one is still locked */
	free(l);
}

