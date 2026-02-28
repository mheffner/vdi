/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdilock.h 898 2005-01-14 21:32:59Z mheffner $
 */

#ifndef __VDILOCK_H__
#define __VDILOCK_H__


#define MUTEX_LOCK_RET(m, ret)					\
do {								\
	if (pthread_mutex_lock(&(m)) != 0) {			\
		VDI_LOG("Failed to lock mutex");		\
		return ret;					\
	}							\
} while (0)

#define MUTEX_TRYLOCK_RET(m, ret_busy, ret_fail)		\
do {								\
	int status;						\
	if ((status = pthread_mutex_trylock(&(m))) != 0) {	\
		if (status == EBUSY)				\
			return ret_busy;			\
		VDI_LOG("Failed to attempt to lock mutex");	\
		return ret_fail;				\
	}							\
} while (0)

#define MUTEX_UNLOCK_RET(m, ret)				\
do {								\
	if (pthread_mutex_unlock(&(m)) != 0) {			\
		VDI_LOG("Failed to unlock mutex");		\
		return ret;					\
	}							\
} while (0)

#define COND_SIGNAL_RET(c, ret)					\
do {								\
	if (pthread_cond_signal(&(c)) != 0) {			\
		VDI_LOG("Failed to signal condition variable");	\
		return ret;					\
	}							\
} while (0)

#define COND_BROADCAST_RET(c, ret)				\
do {								\
	if (pthread_cond_broadcast(&(c)) != 0) {		\
		VDI_LOG("Failed to broadcast to condition var");\
		return ret;					\
	}							\
} while (0)

#define COND_WAIT_RET(c, m, ret)				\
do {								\
	if (pthread_cond_wait(&(c), &(m)) != 0) {		\
		VDI_LOG("Failed to wait on condition variable");\
		pthread_mutex_unlock(&(m));			\
		return ret;					\
	}							\
} while (0)

/* Wrappers with default returns. */
#define MUTEX_LOCK(m)						\
	MUTEX_LOCK_RET(m, VDI_RET_ERR_INTERNAL)

#define MUTEX_TRYLOCK(m)					\
	MUTEX_TRYLOCK_RET(m, VDI_RET_ERR_BUSY, VDI_RET_ERR_INTERNAL)

#define MUTEX_UNLOCK(m)						\
	MUTEX_UNLOCK_RET(m, VDI_RET_ERR_INTERNAL)

#define COND_SIGNAL(c)						\
	COND_SIGNAL_RET(c, VDI_RET_ERR_INTERNAL)

#define COND_BROADCAST(c)					\
	COND_BROADCAST_RET(c, VDI_RET_ERR_INTERNAL)

#define COND_WAIT(c, m)						\
	COND_WAIT_RET(c, m, VDI_RET_ERR_INTERNAL)

#endif /* !__VDILOCK_H__ */
