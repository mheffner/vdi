/******************************************************************************
 * File Name: uck_syscall_os.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   7/27/2005
 *
 * Description: 
 *
 ******************************************************************************
 */
#ifndef UCK_SYSCALL_OS_H
#define UCK_SYSCALL_OS_H

#include <sys/types.h>
#include <poll.h>

int uck_sys_poll(struct pollfd *ufds, nfds_t nfds, int timeout);
int uck_sys_fxstat(int ver, int fd, struct stat *buf);

/* on linux we support "lazy" initialization so this detects a
 * non-initialized function on its first use and init's it
 */
#define CHECK_OVERRIDE(sym, type)				\
do {								\
	if ((sym) == NULL)					\
		uck_sys_override(type);				\
								\
	assert((sym) != NULL);					\
} while (0)

#endif /* UCK_SYSCALL_OS_H */
