/******************************************************************************
 * File Name: uck_sigutils.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   3/18/2005
 * Modified:  $Id: uck_sigutils.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: For a detailed module description refer to uck_sigutils.h
 * 
 ******************************************************************************
 */
#include <stdio.h>
#include <stdarg.h>
#include <ctypes.h>
__RCSID("$Id: uck_sigutils.c 4087 2005-08-02 20:34:51Z njones $");

#include <uck_sigutils.h>
#include <uck_syscall.h>
#include <uck_assert.h>

/******************************************************************************
 * Name: 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 3/18/2005
 * Description: Code to rapidly block and unblock signals to allow for 
 * critical sections of code that cannot be interrupted. The functions allow
 * for saving and restoring of the mask as well.
 ******************************************************************************
 */
void
uck_sig_block(sigset_t *oldset, int numsig, ...)
{
	sigset_t set;
	va_list ap;
	int i, sig;

	sigemptyset(&set);

	va_start(ap, numsig);
	for(i=0;i<numsig;i++){
		sig = va_arg(ap, int);
		sigaddset(&set, sig);
	}
	va_end(ap);

	SYS_ASSERT(
#ifdef DEJAVU
			uck_sys_sigprocmask
#else
			sigprocmask
#endif
			(SIG_BLOCK, &set, oldset));
}

void
uck_sig_unblock(sigset_t *oldset, int numsig, ...)
{
	sigset_t set;
	va_list ap;
	int i, sig;


	if(NULL != oldset)
		SYS_ASSERT(
#ifdef DEJAVU
			uck_sys_sigprocmask
#else
			sigprocmask
#endif
			(SIG_SETMASK, oldset, NULL));
	else{
		sigemptyset(&set);

		va_start(ap, numsig);
		for(i=0;i<numsig;i++){
			sig = va_arg(ap, int);
			sigaddset(&set, sig);
		}
		va_end(ap);
		SYS_ASSERT(
#ifdef DEJAVU
			uck_sys_sigprocmask
#else
			sigprocmask
#endif
			(SIG_UNBLOCK, &set, NULL));
	}
}
