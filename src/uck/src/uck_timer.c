/******************************************************************************
 * File Name: uck_timer.c
 * Author:    Joseph Ruscio
 * Created:   09/24/2003
 * 
 * Description: For a detailed module description refer to uck_timer.h
 * 
 *******************************************************************************
 */
#include <ctypes.h>
__RCSID("$Id: uck_timer.c 3164 2005-05-30 14:44:15Z jruscio $");

#ifdef DEJAVU
#include <dv_signal.h>
#include <uck_syscall.h>
#else
#include <signal.h>
#endif

#include <timercmp.h>
#include <priority_queue.h>
#include <uck_timer.h>

#define SELECT_INTERRUPT_INTERVAL 10000

/* The function that is called every 10 ms */
void (*ten_ms_action)(void);

/* The prioritized queue that keeps track of all registered timers */
uck_priority_queue_t timer_queue;

#ifdef VERBOSE
static void
dump_timer(uck_timer_t*timer)
{
	print_time();
	vlprintf(LTIME, "Expired Time: s=%ld us=%ld\n", timer->time.tv_sec, 
			   timer->time.tv_usec);
}
#else
#define dump_timer(x)
#endif

static void
uck_timer_handle_SIGALRM(int sig __argunused, siginfo_t *info __argunused,
		void *context __argunused)
{
	uck_timer_t next_timer;
	struct uck_timer curr_time;

#if defined(DEBUG) && defined(DEJAVU)
	extern uint8_t dv_freeze;
	vlprintf(LSIGN, "Entering alarm signal handler\n");
	/* SIG_ALRM is supposed to be blocked by a checkpoint handler */
	if(dv_freeze)
		abort();
#endif

	/* call the 10 ms function */
	if(ten_ms_action != NULL)
		ten_ms_action();

	/* get the current time */
	SYS_ASSERT(gettimeofday(&(curr_time.time), NULL));

	/* Examine the next timer in queue to determine if it needs attention */
	next_timer = (uck_timer_t) uck_pq_examine_next(timer_queue);

	while( next_timer != NULL && uck_tv_cmp(&(next_timer->time),
				&(curr_time.time), <)) {
		assert( next_timer != NULL );
		/* pull the timer that went off out of the queue */
		next_timer = (uck_timer_t) uck_pq_remove_next(timer_queue);
		assert( next_timer != NULL );

#if defined(DEBUG) && defined(DEJAVU)
		dump_timer(next_timer);
#endif

		/* call the action specified with this timer */
		next_timer->action(next_timer);

		/* check the next in queue */
		next_timer = (uck_timer_t) uck_pq_examine_next(timer_queue);

	}

	vlprintf(LSIGN, "Exiting alarm signal handler\n");
}

/*
 * wrappers to pass to the priority queue
 * lt = t1 < t2
 * eq = t1 == t2
 */
static int
uck_timer_cmp_lt(void *t1, void *t2)
{
	uck_timer_t timer1, timer2;

	timer1 = (uck_timer_t) t1;
	timer2 = (uck_timer_t) t2;
	return uck_tv_cmp(&timer1->time, &timer2->time, <);
}

static int
uck_timer_cmp_eq(void *t1, void *t2)
{
	uck_timer_t timer1, timer2;

	timer1 = (uck_timer_t) t1;
	timer2 = (uck_timer_t) t2;
	return uck_tv_cmp(&timer1->time, &timer2->time, ==);
}

/*
 * Initialize the timer framework. Allows a callback to be set
 * that will be called everytime the timer framework executes
 * ~10 ms
 */
void
uck_timer_init(void (*func)(void))
{
	struct sigaction action;
	sigset_t block_mask;
	struct itimerval new_timer;

	/* SETUP THE SIGNAL HANDLER FOR SIGALARM */

	/* Block other signals while handler runs. */
	sigfillset (&block_mask);
	sigdelset (&block_mask, SIGSEGV);
	sigdelset (&block_mask, SIGBUS);
	//sigdelset (&block_mask, SIGUSR2);

	action.sa_sigaction = uck_timer_handle_SIGALRM;
	action.sa_mask = block_mask;
	action.sa_flags = SA_RESTART|SA_SIGINFO;

#ifdef DEJAVU
	/* If the timer framework is being used in dejavu we need to call 
	 * the explicit system call version, not the dejavu version
	 */
	dv_sig_override(SIGALRM, TRUE);
	SYS_ASSERT(uck_sys_sigaction(SIGALRM, &action ,NULL));
#else
	SYS_ASSERT(sigaction(SIGALRM, &action ,NULL));
#endif

	/* assign the timer function */
	ten_ms_action = func;

	/* create the priority_queue 
	 * This may be called after a listener fork, so free it
	 * just in case
	 */
	if(timer_queue != NULL)
		uck_pq_free(timer_queue);

	timer_queue = uck_pq_create(uck_timer_cmp_lt, uck_timer_cmp_eq);

	/* setup the system timer to generate sigalrm */
	new_timer.it_value.tv_sec = 0;
	new_timer.it_value.tv_usec = SELECT_INTERRUPT_INTERVAL;
	new_timer.it_interval = new_timer.it_value;

#ifdef DEJAVU
	SYS_ASSERT(uck_sys_setitimer(ITIMER_REAL, &new_timer, NULL));
#else
	SYS_ASSERT(setitimer(ITIMER_REAL, &new_timer, NULL));
#endif
}

void
uck_timer_shutdown()
{
	struct itimerval timer;
	timer.it_value.tv_sec = 0;
	timer.it_value.tv_usec = 0;
	timer.it_interval = timer.it_value;
#ifdef DEJAVU
	SYS_ASSERT(uck_sys_setitimer(ITIMER_REAL, &timer, NULL));
#else
	SYS_ASSERT(setitimer(ITIMER_REAL, &timer, NULL));
#endif
	if(NULL != timer_queue){
		uck_pq_free(timer_queue);
		timer_queue = NULL;
	}
}

/*
 * Register a new timer with the framework to expire in ms milliseconds from now
 * When the timer expires, call the callback function timer_expired_action
 */
uck_timer_t
uck_timer_register(int ms, void (*timer_expired_action)(uck_timer_t timer),
		void* data)
{
	/* translate from ms into s,us */
	int s = ms/1000;
	int us = (ms%1000)*1000;

	/* Translate the request into internal format */
	uck_timer_t new_timer = malloc(sizeof(*new_timer));

	/* get the current time, and calculate the future time this 
	 * timer is to go off
	 */
	gettimeofday(&(new_timer->time), NULL);

	/*
	lprintf(LTIME, "Current time      s=%ld, us=%ld\n",
			new_timer->time.tv_sec, new_timer->time.tv_usec);
	*/

	new_timer->time.tv_sec  += s;
	new_timer->time.tv_usec += us;

	/* store the expired_action and the data */
	new_timer->action = timer_expired_action;
	new_timer->data = data;

	/*
	lprintf(LTIME, "Registering timer s=%ld, us=%ld\n",
			new_timer->time.tv_sec, new_timer->time.tv_usec);
	*/

	/* insert the timer into the queue */
	uck_pq_insert(timer_queue, new_timer);

	/* now return the reference to uck_timer_t*/
	return new_timer;
}

/*
 * Defuse a timer before it goes off
 */
void
uck_timer_unregister(uck_timer_t defuse)
{
	uck_timer_t timer;

	if(defuse == NULL)
		return;

	timer = uck_pq_remove(timer_queue, defuse);

	assert(timer == defuse);

	free(timer);
}
