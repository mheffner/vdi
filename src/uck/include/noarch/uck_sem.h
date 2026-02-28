/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: uck_sem.h 2107 2005-04-04 18:45:07Z mheffner $
 */

#ifndef __UCK_SEM_H__
#define __UCK_SEM_H__

#include <ctypes.h>
#include <uck_assert.h>

#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/sem.h>

/*
 * Wait for (n).
 *
 * XXX: Not too useful, but included for completeness.
 */
#define SEM_WAIT_NUM(s, n)						\
do {									\
	struct sembuf sop;						\
									\
	sop.sem_num = 0;						\
	sop.sem_op = -(n);						\
	sop.sem_flg = 0;						\
									\
	SYS_ASSERT(semop((s), &sop, 1));				\
} while (0)

#define SEM_WAIT(s)		SEM_WAIT_NUM(s, 1)

/*
 * Release (n) waiters.
 */
#define SEM_POST_NUM(s, n)						\
do {									\
	struct sembuf sop;						\
									\
	sop.sem_num = 0;						\
	sop.sem_op = (n);						\
	sop.sem_flg = 0;						\
									\
	SYS_ASSERT(semop((s), &sop, 1));				\
} while (0)

#define SEM_POST(s)		SEM_POST_NUM(s, 1)

/*
 * Create semaphore intialized for (n) waiters.
 */
#define SEM_CREATE_NUM(_sem, n)						\
do {									\
	union semun {							\
		int val;						\
		struct semid_ds *buf;					\
		unsigned short *array;					\
	} arg;								\
	struct sembuf sop;						\
	key_t key;							\
									\
	/* Create */							\
	key = IPC_PRIVATE;						\
	do {								\
		_sem = semget(key++, 1, 0644|IPC_CREAT|IPC_EXCL);	\
	} while (_sem == -1);						\
									\
	/* Initialize */						\
	arg.val = 0;							\
	SYS_ASSERT(semctl(_sem, 0, SETVAL, arg));			\
									\
	/* Set */							\
	sop.sem_num = 0;						\
	sop.sem_op = (n);						\
	sop.sem_flg = 0;						\
	SYS_ASSERT(semop(_sem, &sop, 1));				\
} while (0)

#define SEM_CREATE(s)		SEM_CREATE_NUM(s, 1)

#define SEM_DESTROY(s)							\
	SYS_ASSERT(semctl((s), 0, IPC_RMID))

#endif /* !__UCK_SEM_H__ */
