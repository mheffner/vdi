/******************************************************************************
 * File Name: uck_syscall_ptr.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   7/27/2005
 *
 * Description: 
 *
 ******************************************************************************
 */
#ifndef UCK_SYSCALL_PTR_H
#define UCK_SYSCALL_PTR_H

#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 500
#endif

#include <stdlib.h>
#include <stdint.h>
#include <sys/time.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/socket.h>
#include <stdarg.h>

#ifdef __APPLE__
#include <mach/vm_map.h>
#include <mach/mach_init.h>
#endif


#include <poll.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>

extern int (*dUp)(int);
extern int (*sOCKEt)(int, int, int);
extern int (*cONNECt)(int, const struct sockaddr*, int);
extern int (*bINd)(int, const struct sockaddr*, int);
extern int (*lISTEn)(int, int);
extern int (*aCCEPt)(int, struct sockaddr*, int*);
extern ssize_t (*sENd)(int, const void*, int, int);
extern ssize_t (*sENDTo)(int, const void*, int, int, 
		const struct sockaddr*, int);
extern ssize_t (*sENDMSg)(int , const struct msghdr* , int );
extern ssize_t (*wRITe)(int, const void*, int);
extern ssize_t (*wRITEv)(int, const struct iovec*, int);
extern ssize_t (*rECv)(int, char*, int, int);
extern ssize_t (*rECVFROm)(int, void*, int, int, struct sockaddr*, int*);
extern ssize_t (*rECVMSg)(int, struct msghdr*, int);
extern ssize_t (*rEAd)(int, char*, int);
extern ssize_t (*rEADv)(int, const struct iovec*, int);
extern int (*oPEn)(const char *pathname, int flags, ...);
extern int (*cLOSe)(int);
extern int (*sELECt)(int, fd_set*, fd_set*, fd_set*, struct timeval*);
extern int (*gETSOCKNAMe)(int, struct sockaddr*, socklen_t*);
extern int (*sIGACTIOn)(int,  const struct sigaction*, struct sigaction*);
extern int (*sETITIMEr)(int, const struct itimerval*, struct itimerval*);
extern struct hostent *(*gETHOSTBYNAMe)(const char*);
extern int (*gETTIMEOFDAy)(struct timeval *,struct timezone *);
extern pid_t (*fORk)(void);
extern int (*fCNTl) (int, int, ...) ;
extern void* (*mMAp) (void *, size_t, int, int, int, off_t);
extern int (*mUNMAp) (void *, size_t );
extern int (*fCHDIr) (int);
#if 0
extern int (*bRk)(void *);
extern void* (*sBRk)(intptr_t);
#endif
extern ssize_t (*pREAd)(int fd, void *buf, size_t count, off_t offset);
extern ssize_t (*pWRITe)(int fd, const void *buf, size_t count, off_t offset);
extern off_t (*lSEEk)(int fd, off_t offset, int whence);

extern int (*fTRUNCATe)(int fd, off_t length);
extern int (*fSTAt)(int fd, struct stat *buf);
#ifdef __linux__
extern int (*fXSTAt)(int ver, int fd, struct stat *buf);
extern int (*pOLl)(struct pollfd *ufds, nfds_t nfds, int timeout);
#endif
extern int (*fSYNc)(int);
extern int (*fDATASYNc)(int);
extern int (*sETSOCKOPt)(int, int, int, const void *, socklen_t);
extern int (*gETSOCKOPt)(int, int, int, const void *, socklen_t*);
extern int (*sIGPROCMASk)(int, const sigset_t*, sigset_t*);
extern int (*sIGPENDINg)(sigset_t *set);
extern int (*sIGSUSPENd)(const sigset_t *mask);
extern int (*sIGWAIt)(const sigset_t *set, int *sig);
extern int (*sIGWAITINFo)(const sigset_t *set, siginfo_t *info);
extern int (*sIGTIMEDWAIt)(const  sigset_t  *set,  siginfo_t *info,
    const struct timespec *timeout);

extern int (*sHUTDOWn)(int, int);
extern int (*gETHOSTBYNAME_r) (const char *, struct hostent *, char *, size_t,
		struct hostent **, int *);
extern struct hostent *(*gETHOSTBYADDr)(const void*, socklen_t, int);
extern int (*gETHOSTBYADDR_r)(const void*, socklen_t, int, struct hostent *,
		char*, size_t, struct hostent **, int*);
extern ssize_t (*rECVMSg)(int s, struct msghdr *msg, int flags);
extern int (*gETPEERNAMe)(int s, struct sockaddr *name, socklen_t *namelen);

#ifdef __APPLE__
extern void* (*mALLOc)(size_t size);
extern void* (*cALLOc)(size_t count, size_t size);
extern void* (*vALLOc)(size_t size);
extern void* (*rEALLOc)(void *ptr, size_t size);
extern int (*pOLl)(struct pollfd *ufds, unsigned long nfds, int timeout);

extern kern_return_t (*vM_ALLOCATe) (mach_port_t target_task,
		vm_address_t *address, vm_size_t size, boolean_t anywhere);

extern kern_return_t (*vM_DEALLOCATe) (mach_port_t target_task,
		vm_address_t address, vm_size_t size);

extern kern_return_t (*vM_MAp) (vm_map_t target_task, vm_address_t *address,
	vm_size_t size, vm_address_t mask, boolean_t anywhere,
	memory_object_t memory_object, vm_offset_t offset, boolean_t copy,
	vm_prot_t cur_protection, vm_prot_t max_protection,
	vm_inherit_t inheritance);

extern kern_return_t (*vM_REMAp) (vm_map_t target_task, vm_address_t *address,
	vm_size_t size, vm_address_t mask, boolean_t anywhere,
	mach_port_t source_task, vm_address_t source_address, boolean_t copy,
	vm_prot_t *cur_protection, vm_prot_t *max_protection,
	vm_inherit_t inheritance);


#endif

extern const char* uck_sys_func_names[];
extern void ** uck_sys_func_ptrs[];

#endif /* UCK_SYSCALL_PTR_H */
