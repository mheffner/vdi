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

/* on Darwin we don't isupport "lazy" initialization so this detects a
 * non-initialized function on its first use and aborts
 */
#define CHECK_OVERRIDE(sym, type) assert(NULL != sym)

int uck_sys_poll(struct pollfd *ufds, unsigned long nfds, int timeout);

#endif /* UCK_SYSCALL_OS_H */
