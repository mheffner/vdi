
/******************************************************************************
 * File Name: uck_sigutils.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   3/18/2005
 *
 * Description: 
 * This contains utilites that may come in handy when writing source code
 * that deals with signals
 *
 ******************************************************************************
 */
#ifndef UCK_SIGUTILS_H
#define UCK_SIGUTILS_H

#include <signal.h>

void uck_sig_unblock(sigset_t *oldset, int numsig, ...);
void uck_sig_block(sigset_t *oldset, int numsig, ...);

#endif /* UCK_SIGUTILS_H */
