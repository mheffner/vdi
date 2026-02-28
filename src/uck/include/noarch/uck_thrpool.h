/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: uck_thrpool.h 3609 2005-06-28 21:59:41Z mheffner $
 */

#ifndef __UCK_THRPOOL_H__
#define __UCK_THRPOOL_H__

#include <sys/types.h>
#include <sys/socket.h>

/* See definition below. */
typedef enum {
	UCK_THRPOOL_DYNAMIC,
	UCK_THRPOOL_STATIC,
} uck_thrpool_model_t;

typedef struct uck_thrpool_pool		*uck_thrpool_t;

/* This function will be called to actually handle a connection. */
typedef void	(*uck_thrpool_connfunc_t)(int fd, struct sockaddr *,
		    socklen_t socklen);

/* uck_thrpool_start()
 *
 * Create a thread pool to handle connections incoming on socket 's'.
 *
 * The thread pool supports two models:
 *
 *	UCK_THRPOOL_DYNAMIC
 *	-------------------
 *
 *	The thread will block in an accept(2) loop waiting for socket
 *	connections; connections are handled by communicating the
 *	socket to a waiting thread which will call the user's
 *	connection callback in its context. This affectively allows
 *	multiple client connections to be serviced in parallel easily
 *	-- the user application only needs to ensure thread
 *	safety. This model has the disadvantage that service startup
 *	time can be slower because it must communicate the file
 *	descriptor to another thread and wake it up. However, this
 *	model allows for a dynamic number of service threads without
 *	having to worry about a huge number of idle threads.
 *
 *	UCK_THRPOOL_STATIC
 *	------------------
 *
 *	The routine will spawn off 'min' number of threads which will
 *	all block on a call to accept(2). When a thread returns from
 *	an accept(2) with a valid file descriptor it will service the
 *	connection by calling the user's connection callback in the
 *	context of the thread. This model has the disadvantage that
 *	the number of service threads is fixed at 'min' and all of
 *	them must be spawned beforehand. However, startup time to
 *	service a connection is faster than the dynamic model.
 *
 *
 * Parameters:
 *	s		A socket that has had bind(2) and listen(2) invoked on
 *			it.
 *
 *	model		Which thread pool model do we want to use.
 *
 *	spawn		Whether this function should spawn a thread to perform
 *			the blocking operation or should it simply block.
 *
 *	connfunc	User callback that's invoked to service connection.
 *
 *	min		Minimum number of threads to keep active at all times
 *			in the DYNAMIC model, pre-spawn number in STATIC model.
 *
 *	max_idle	Maximum number of threads to keep idle (N/A in STATIC).
 *
 *	max_total	Maximum number of threads to spawn ever (N/A in STATIC).
 *
 * Returns:
 *	pool handle	On success !=NULL and parameter to shutdown, on failure
 *			it will return NULL.
 */
uck_thrpool_t	uck_thrpool_start(int s, uck_thrpool_model_t model, int spawn,
    uck_thrpool_connfunc_t connfunc, int min, int max_idle, int max_total);

/* uck_thrpool_shutdown()
 *
 * Shutdown an active thread pool. To correctly shutdown the socket,
 * the user must first call close(2) on the socket passed to
 * uck_thrpool_start() then they should call uck_thrpool_shutdown() on
 * the thread pool returned by the start routine. This will cancel all
 * threads and cleanup remaining resources.
 */
void	uck_thrpool_shutdown(uck_thrpool_t thrpool);

/* uck_thrpool_getfd()
 *
 * Return the file descriptor associated with the connection the
 * current thread is servicing.
 */
int	uck_thrpool_getfd(void);

/* uck_thrpool_getpeername()
 *
 * Return the peer name associated with the connection the current
 * thread is servicing.
 */
void	uck_thrpool_getpeername(struct sockaddr *sin, socklen_t *socklen);


#endif /* !__UCK_THRPOOL_H__ */
