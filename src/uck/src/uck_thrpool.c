/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: uck_thrpool.c 3744 2005-07-08 18:27:19Z mheffner $");

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>

#include <uck_stack.h>
#include <uck_utils.h>
#include <uck_thrpool.h>

struct uck_thrpool_pool {
	int		s;		/* listen(2) socket */
	pthread_t	thr;		/* main thread */

	pthread_mutex_t	mut;		/* protect this struct */
	pthread_cond_t	cond;		/* wait condition for enabling thrs */

	uck_queue_t    	queue;		/* work queue */

	uck_thrpool_connfunc_t	connfunc;

	int		min, max_total, max_idle;

	int		idle_thrs, total_thrs;	/* active thread count */

	int		shutdown;		/* shutdown threads? */

	pthread_t	*thrs;		/* threads in STATIC model */

	uck_thrpool_model_t	model;
};

struct uck_thrpool_fddesc {
	int			fd;
	struct sockaddr_storage	sin;
	socklen_t		sinlen;

	uck_thrpool_t		pool;
};

typedef struct uck_thrpool_fddesc	*uck_thrpool_fddesc_t;

static pthread_key_t	thrpool_key;
static pthread_once_t	thrpool_once = PTHREAD_ONCE_INIT;

static void		*uck_thrpool_start_spawn(void *data);
static void		 uck_thrpool_initkey(void);
static void		*uck_thrpool_run(void *data);
static int		 uck_thrpool_spawn_thr(uck_thrpool_t thrpool);
static uck_thrpool_fddesc_t	uck_thrpool_fddesc(int fd,
				    struct sockaddr *sin, socklen_t sinlen);

/* See header file (uck_thrpool.h) for documentation. */
uck_thrpool_t
uck_thrpool_start(int s, uck_thrpool_model_t model, int spawn,
    uck_thrpool_connfunc_t connfunc, int min, int max_idle, int max_total)
{
	uck_thrpool_t thrpool;
	int i;

	/* Argument check */
	if (model == UCK_THRPOOL_STATIC) {
		if (min < 0)
			return NULL;
	} else {
		if (min < 0 || max_total < min || max_idle < min ||
		    max_total < max_idle)
			return NULL;
	}

	/* Create the thread specific key. */
	if (pthread_once(&thrpool_once, uck_thrpool_initkey) != 0)
		return NULL;

	/*
	 * Create and initialize thread pool data structure.
	 */
	thrpool = (uck_thrpool_t)calloc(1, sizeof(*thrpool));
	if (thrpool == NULL)
		return NULL;

	thrpool->model = model;

	if (pthread_mutex_init(&thrpool->mut, NULL) != 0) {
		free(thrpool);
		return NULL;
	}

	if (pthread_cond_init(&thrpool->cond, NULL) != 0) {
		pthread_mutex_destroy(&thrpool->mut);
		free(thrpool);
		return NULL;
	}

	if (model == UCK_THRPOOL_STATIC) {
		thrpool->thrs = calloc(min, sizeof(pthread_t));
		if (thrpool->thrs == NULL) {
			pthread_mutex_destroy(&thrpool->mut);
			pthread_cond_destroy(&thrpool->cond);
			free(thrpool);
			return NULL;
		}
	} else {
		thrpool->queue = uck_queue_create();
		if (thrpool->queue == NULL) {
			pthread_mutex_destroy(&thrpool->mut);
			pthread_cond_destroy(&thrpool->cond);
			free(thrpool);
			return NULL;
		}
	}

	thrpool->s = s;

	thrpool->min = min;
	thrpool->max_total = max_total;
	thrpool->max_idle = max_idle;

	thrpool->connfunc = connfunc;
	thrpool->shutdown = FALSE;

	thrpool->idle_thrs = thrpool->total_thrs = 0;

	/*
	 * Start up our minimum number of threads.
	 */
	for (i = 0; i < thrpool->min; i++)
		if (uck_thrpool_spawn_thr(thrpool) != 0) {
			uck_thrpool_shutdown(thrpool);
			return NULL;
		}

	/*
	 * Wait for the threads to startup.
	 */
	pthread_mutex_lock(&thrpool->mut);
	while (thrpool->idle_thrs < thrpool->min)
		pthread_cond_wait(&thrpool->cond, &thrpool->mut);
	pthread_mutex_unlock(&thrpool->mut);

	/* Now either spawn the listening process or block on it. */
	if (spawn) {
		if (pthread_create(&thrpool->thr, NULL, uck_thrpool_start_spawn,
		    thrpool) != 0) {
			uck_thrpool_shutdown(thrpool);
			return NULL;
		}
		return thrpool;
	} else {
		uck_thrpool_start_spawn(thrpool);
		uck_thrpool_shutdown(thrpool);

		/* XXX: this special value prevents !=NULL checks from
		 * failing, but also prevents us from returning
		 * something not allocated.
		 */
		return (uck_thrpool_t)1;
	}
}

static void *
uck_thrpool_start_spawn(void *data)
{
	uck_thrpool_t thrpool;
	uck_thrpool_fddesc_t fddesc;
	struct sockaddr_storage sin;
	socklen_t sinlen;
	int fd;

	thrpool = (uck_thrpool_t)data;

	/* For a static model, we simply block... */
	if (thrpool->model == UCK_THRPOOL_STATIC) {

		pthread_mutex_lock(&thrpool->mut);
		while (!thrpool->shutdown)
			pthread_cond_wait(&thrpool->cond, &thrpool->mut);
		pthread_mutex_unlock(&thrpool->mut);
		return NULL;
	}

	/*
	 * Now block on accept and wait for connections.
	 */
	sinlen = sizeof(sin);
	while ((fd = accept(thrpool->s, (struct sockaddr *)&sin, &sinlen)) > 0){

		fddesc = uck_thrpool_fddesc(fd, (struct sockaddr *)&sin,
		    sinlen);
		if (fddesc == NULL)
			break;

		/* Signal thread or create a new thread if there's space. */
		pthread_mutex_lock(&thrpool->mut);

		uck_queue_enqueue(thrpool->queue, fddesc);
		if (thrpool->idle_thrs > 0) {
			thrpool->idle_thrs--;

			pthread_cond_broadcast(&thrpool->cond);
		} else if (thrpool->total_thrs < thrpool->max_total) {
			/* spawn thread */
			if (uck_thrpool_spawn_thr(thrpool) != 0) {
				pthread_mutex_unlock(&thrpool->mut);
				break;
			}

			/* decrease idle count */
			thrpool->idle_thrs--;
		} else {
			/* we must block until a thread becomes avail. and
			 * removes the entry from the work queue.
			 */
			while (uck_queue_size(thrpool->queue) > 0)
				pthread_cond_wait(&thrpool->cond,
				    &thrpool->mut);
			thrpool->idle_thrs--;
		}

		pthread_mutex_unlock(&thrpool->mut);
		sinlen = sizeof(sin);
	}

	return NULL;
}

/* See header file (uck_thrpool.h) for documentation. */
void
uck_thrpool_shutdown(uck_thrpool_t thrpool)
{
	int i;

	/* check special value and return */
	if (thrpool == (uck_thrpool_t)(void *)(intptr_t)1)
		return;

	pthread_mutex_lock(&thrpool->mut);

	/* Signal shutdown and wake all threads. */
	thrpool->shutdown = TRUE;
	pthread_cond_broadcast(&thrpool->cond);

	if (thrpool->model == UCK_THRPOOL_DYNAMIC) {
		pthread_mutex_unlock(&thrpool->mut);

		if (thrpool->thr != (pthread_t)0) {
			pthread_cancel(thrpool->thr);
			pthread_join(thrpool->thr, NULL);
		}

		pthread_mutex_lock(&thrpool->mut);

		/* wait for threads to exit */
		while (thrpool->total_thrs > 0)
			pthread_cond_wait(&thrpool->cond, &thrpool->mut);

		pthread_mutex_unlock(&thrpool->mut);
		uck_queue_free(thrpool->queue);
	} else {
		pthread_mutex_unlock(&thrpool->mut);

		if (thrpool->thr != (pthread_t)0)
			pthread_join(thrpool->thr, NULL);

		for (i = 0; i < thrpool->total_thrs; i++)
			pthread_cancel(thrpool->thrs[i]);

		free(thrpool->thrs);
	}

	pthread_cond_destroy(&thrpool->cond);
	pthread_mutex_destroy(&thrpool->mut);

	free(thrpool);
}

static void *
uck_thrpool_run(void *data)
{
	uck_thrpool_t thrpool;
	uck_thrpool_fddesc_t fddesc;
	int fd;
	struct sockaddr_storage sin;
	socklen_t sinlen;

	thrpool = (uck_thrpool_t)data;

	pthread_detach(pthread_self());

	pthread_mutex_lock(&thrpool->mut);

	if (thrpool->model == UCK_THRPOOL_STATIC)
		thrpool->thrs[thrpool->total_thrs] = pthread_self();

	thrpool->total_thrs++;
	thrpool->idle_thrs++;

	/* master thread might want to know that we've started. */
	pthread_cond_broadcast(&thrpool->cond);

	/* If this is the static model, life is simple. */
	if (thrpool->model == UCK_THRPOOL_STATIC) {
		pthread_mutex_unlock(&thrpool->mut);
		sinlen = sizeof(sin);
		while ((fd = accept(thrpool->s, (struct sockaddr *)&sin,
			    &sinlen)) > 0){
			fddesc = uck_thrpool_fddesc(fd, (struct sockaddr *)&sin,
			    sinlen);
			if (fddesc == NULL)
				return NULL;

			pthread_setspecific(thrpool_key, fddesc);

			thrpool->connfunc(fddesc->fd,
			    (struct sockaddr *)&fddesc->sin, fddesc->sinlen);

			pthread_setspecific(thrpool_key, NULL);
			close(fd);
			free(fddesc);

			sinlen = sizeof(sin);
		}

		return NULL;
	}

	/* loop on messages until it is time to exit */
	while (1) {
		/* wait for something to do */
		while (uck_queue_size(thrpool->queue) == 0 &&
		    thrpool->idle_thrs <= thrpool->max_idle &&
		    !thrpool->shutdown)
			pthread_cond_wait(&thrpool->cond, &thrpool->mut);

		if (thrpool->shutdown)
			break;
		else if (uck_queue_size(thrpool->queue) > 0) {
			fddesc = (uck_thrpool_fddesc_t)
			    uck_queue_dequeue(thrpool->queue);

			/* inform master we're handling this fd and unblock */
			pthread_cond_broadcast(&thrpool->cond);
			pthread_mutex_unlock(&thrpool->mut);

			fddesc->pool = thrpool;

			pthread_setspecific(thrpool_key, fddesc);

			/* call user handle */
			thrpool->connfunc(fddesc->fd,
			    (struct sockaddr *)&fddesc->sin, fddesc->sinlen);

			/* destroy handle */
			pthread_setspecific(thrpool_key, NULL);
			close(fddesc->fd);
			free(fddesc);

			/* active again */
			pthread_mutex_lock(&thrpool->mut);
			thrpool->idle_thrs++;
		} else if (thrpool->idle_thrs > thrpool->max_idle)
			/* There are too many idle threads so take it
			 * upon ourselves to exit.
			 */
			break;
	}

	thrpool->idle_thrs--;
	thrpool->total_thrs--;
	pthread_cond_broadcast(&thrpool->cond);
	pthread_mutex_unlock(&thrpool->mut);

	return NULL;
}

static int
uck_thrpool_spawn_thr(uck_thrpool_t thrpool)
{
	pthread_t thr;

	return pthread_create(&thr, NULL, uck_thrpool_run, thrpool);
}

static void
uck_thrpool_initkey(void)
{

	pthread_key_create(&thrpool_key, NULL);
}

/* See header file (uck_thrpool.h) for documentation. */
int
uck_thrpool_getfd(void)
{
	uck_thrpool_fddesc_t fddesc;

	fddesc = (uck_thrpool_fddesc_t)pthread_getspecific(thrpool_key);
	if (fddesc == NULL)
		return -1;
	else
		return fddesc->fd;
}

/* See header file (uck_thrpool.h) for documentation. */
void
uck_thrpool_getpeername(struct sockaddr *sin, socklen_t *socklen)
{
	uck_thrpool_fddesc_t fddesc;

	fddesc = (uck_thrpool_fddesc_t)pthread_getspecific(thrpool_key);
	if (fddesc == NULL || *socklen < fddesc->sinlen)
		*socklen = 0;
	else {
		memcpy(sin, &fddesc->sin, fddesc->sinlen);
		*socklen = fddesc->sinlen;
	}
}

static uck_thrpool_fddesc_t
uck_thrpool_fddesc(int fd, struct sockaddr *sin, socklen_t sinlen)
{
	uck_thrpool_fddesc_t fddesc;

	fddesc = (uck_thrpool_fddesc_t)calloc(1, sizeof(*fddesc));
	if (fddesc == NULL)
		return NULL;

	fddesc->fd = fd;
	memcpy(&fddesc->sin, sin, sinlen);
	fddesc->sinlen = sinlen;

	return fddesc;
}
