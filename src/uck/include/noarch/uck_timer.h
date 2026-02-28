#ifndef DV_TIMER_H
#define DV_TIMER_H
/******************************************************************************
* File Name: timer_framework.h
* Author:    Joseph Ruscio
* Created:   09/24/2003
*
* Description: Implements a virtual timer framework, allowing the setting
* of any number of timers
*
*******************************************************************************
* Copyright (C) 2003  Joseph Ruscio  http://csrl.cs.vt.edu
******************************************************************************/
#include <sys/time.h>
#include <unistd.h>
#include <logger.h>
#include <uck_config.h>
#include <ctypes.h>
#include <uck_assert.h>

typedef struct uck_timer* uck_timer_t;

struct uck_timer{
  struct timeval time;
  void (*action)(uck_timer_t timer);
  void* data;
};

#ifdef DEBUG
static inline void 
uck_timer_print_time(void)
{
	struct timeval curr;
	gettimeofday(&(curr), NULL);
  	vlprintf(LTIME, "Current Time: s=%ld us=%ld\n", curr.tv_sec, 
			curr.tv_usec);
}
#else
#define uck_timer_print_time()
#endif

void uck_timer_init(void (*func)(void));
void uck_timer_shutdown(void);

uck_timer_t uck_timer_register(int ms,
		void (*timer_expired_action)(uck_timer_t timer), void* data);

void uck_timer_unregister(uck_timer_t defuse);

#endif
