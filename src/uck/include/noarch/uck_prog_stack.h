/******************************************************************************
 * File Name: uck_prog_stack.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   6/21/2005
 *
 * Description: Macros for capturing the current state of the process's stack
 *
 ******************************************************************************
 */
#ifndef UCK_PROG_STACK_H
#define UCK_PROG_STACK_H

#include <ctypes.h>
#include <uck_ioutils.h>
#include <uck_arch_prog_stack.h>

static inline void
uck_prog_stack_save(int fd)
{
	size_t stack_size;

	stack_size = (intptr_t) uck_prog_stack_bot()
		- (intptr_t) uck_prog_stack_top();

	uck_writen(fd, (uint8_t *)uck_prog_stack_top(), stack_size);
}

#endif /* UCK_PROG_STACK_H */
