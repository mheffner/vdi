/******************************************************************************
 * File Name: uck_syscall_ptr.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   7/27/2005
 * Modified:  $Id: uck_syscall_ptr.c 4375 2005-08-25 17:26:29Z jruscio $
 * 
 * Description: For a detailed module description refer to uck_syscall_ptr.h
 * 
 ******************************************************************************
 */
#include <ctypes.h>
__RCSID("$Id: uck_syscall_ptr.c 4375 2005-08-25 17:26:29Z jruscio $");

#include <uck_syscall_ptr.h>

/*
 * XXX: Several of these have ints where there should be 
 * socklen_t or size_t's etc
 */
int (*dUp)(int);
int (*sOCKEt)(int, int, int);
int (*cONNECt)(int, const struct sockaddr*, int);
int (*bINd)(int, const struct sockaddr*, int);
int (*lISTEn)(int, int);
int (*aCCEPt)(int, struct sockaddr*, int*);
ssize_t (*sENd)(int, const void*, int, int);
ssize_t (*sENDTo)(int, const void*, int, int, const struct sockaddr*, int);
ssize_t (*sENDMSg)(int , const struct msghdr* , int );
ssize_t (*wRITe)(int, const void*, int);
ssize_t (*wRITEv)(int, const struct iovec*, int);
ssize_t (*rECv)(int, char*, int, int);
ssize_t (*rECVFROm)(int, void*, int, int, struct sockaddr*, int*);
ssize_t (*rECVMSg)(int, struct msghdr*, int);
ssize_t (*rEAd)(int, char*, int);
ssize_t (*rEADv)(int, const struct iovec*, int);
int (*oPEn)(const char *pathname, int flags, ...);
int (*cLOSe)(int);
int (*sELECt)(int, fd_set*, fd_set*, fd_set*, struct timeval*);
int (*gETSOCKNAMe)(int, struct sockaddr*, socklen_t*);
int (*sIGACTIOn)(int,  const struct sigaction*, struct sigaction*);
int (*sETITIMEr)(int, const struct itimerval*, struct itimerval*);
struct hostent *(*gETHOSTBYNAMe)(const char*);
int (*gETTIMEOFDAy)(struct timeval *,struct timezone *);
pid_t (*fORk)(void);
int (*fCNTl) (int, int, ...) ;
void* (*mMAp) (void *start, size_t length, int prot , int flags, int fd,
		off_t offset);
int (*mUNMAp) (void *start, size_t length);
#if 0
int (*bRk)(void *);
void* (*sBRk)(intptr_t);
#endif
ssize_t (*pREAd)(int fd, void *buf, size_t count, off_t offset);
ssize_t (*pWRITe)(int fd, const void *buf, size_t count, off_t offset);
off_t (*lSEEk)(int fd, off_t offset, int whence);

#ifdef __linux__
int (*pOLl)(struct pollfd *ufds, nfds_t nfds, int timeout);
int (*fXSTAt)(int ver, int fd, struct stat *buf);
#endif

#ifdef __APPLE__
int (*pOLl)(struct pollfd *ufds, unsigned long nfds, int timeout);

kern_return_t (*vM_ALLOCATe) (mach_port_t target_task,
		vm_address_t *address, vm_size_t size, boolean_t anywhere);

kern_return_t (*vM_DEALLOCATe) (mach_port_t target_task, vm_address_t address,
		vm_size_t size);

kern_return_t (*vM_MAp) (vm_map_t target_task, vm_address_t *address,
	vm_size_t size, vm_address_t mask, boolean_t anywhere,
	memory_object_t memory_object, vm_offset_t offset, boolean_t copy,
	vm_prot_t cur_protection, vm_prot_t max_protection,
	vm_inherit_t inheritance);

kern_return_t (*vM_REMAp) (vm_map_t target_task, vm_address_t *address,
	vm_size_t size, vm_address_t mask, boolean_t anywhere,
	mach_port_t source_task, vm_address_t source_address, boolean_t copy,
	vm_prot_t *cur_protection, vm_prot_t *max_protection,
	vm_inherit_t inheritance);

#endif

int (*fTRUNCATe)(int fd, off_t length);
int (*fSTAt)(int fd, struct stat *buf);
int (*fSYNc)(int);
int (*fDATASYNc)(int);
int (*sETSOCKOPt)(int, int, int, const void *, socklen_t);
int (*gETSOCKOPt)(int, int, int, const void *, socklen_t*);
int (*sIGPROCMASk)(int, const sigset_t*, sigset_t*);
int (*sIGPENDINg)(sigset_t *set);
int (*sIGSUSPENd)(const sigset_t *mask);
int (*sIGWAIt)(const sigset_t *set, int *sig);
int (*sIGWAITINFo)(const sigset_t *set, siginfo_t *info);
int (*sIGTIMEDWAIt)(const  sigset_t  *set,  siginfo_t *info,
		const struct timespec *timeout);
int (*sHUTDOWn)(int, int);
int (*gETHOSTBYNAME_r) (const char *, struct hostent *, char *, size_t,
		struct hostent **, int *);
struct hostent *(*gETHOSTBYADDr)(const void *, socklen_t, int);
int (*gETHOSTBYADDR_r)(const void*, socklen_t, int, struct hostent *,
		char*, size_t, struct hostent **, int*);
ssize_t (*rECVMSg)(int s, struct msghdr *msg, int flags);
int (*gETPEERNAMe)(int s, struct sockaddr *name, socklen_t *namelen);
int (*fCHDIr)(int fd);

#ifdef __APPLE__
void * (*mALLOc)(size_t size);
void * (*cALLOc)(size_t count, size_t size);
void * (*vALLOc)(size_t size);
void * (*rEALLOc)(void *ptr, size_t size);
#endif



const char* uck_sys_func_names[] = {
	"_accept",
	"_bind",
#ifdef __APPLE__
	"_calloc",
#endif
	"_close",
	"_connect",
	"_dup",
	"_fchdir",
	"_fcntl",
#ifdef __linux__
	"_fdatasync",
#endif
	"_fork",
	"_fstat",
	"_fsync",
	"_ftruncate",
#ifdef __linux__
	"__fxstat",
#endif
	"_gethostbyaddr",
	"_gethostbyaddr_r",
	"_gethostbyname",
	"_gethostbyname_r",
	"_getpeername",
	"_getsockname",
	"_getsockopt",
	"_gettimeofday",
	"_listen",
	"_lseek",
#ifdef __APPLE__
	"_malloc",
#endif
	"_mmap",
	"_munmap",
	"_open",
	"_poll",
	"_pread",
	"_pwrite",
	"_read",
	"_readv",
#ifdef __APPLE__
	"_realloc",
#endif
	"_recv",
	"_recvfrom",
	"_recvmsg",
	"_select",
	"_send",
	"_sendmsg",
	"_sendto",
	"_setitimer",
	"_setsockopt",
	"_shutdown",
	"_sigaction",
	"_sigpending",
	"_sigprocmask",
	"_sigsuspend",
	"_sigtimedwait",
	"_sigwait",
	"_sigwaitinfo",
	"_socket",
#ifdef __APPLE__
	"_valloc",
	"_vm_allocate",
	"_vm_deallocate",
	"_vm_map",
	"_vm_remap",
#endif
	"_write",
	"_writev"
};

void ** uck_sys_func_ptrs[] = {
	(void **) &aCCEPt,
	(void **) &bINd,
#ifdef __APPLE__
	(void **) &cALLOc,
#endif
	(void **) &cLOSe,
	(void **) &cONNECt,
	(void **) &dUp,
	(void **) &fCHDIr,
	(void **) &fCNTl,
#ifdef __linux__
	(void **) &fDATASYNc,
#endif
	(void **) &fORk,
	(void **) &fSTAt,
	(void **) &fSYNc,
	(void **) &fTRUNCATe,
#ifdef __linux__
	(void **) &fXSTAt,
#endif
	(void **) &gETHOSTBYADDr,
	(void **) &gETHOSTBYADDR_r,
	(void **) &gETHOSTBYNAMe,
	(void **) &gETHOSTBYNAME_r,
	(void **) &gETPEERNAMe,
	(void **) &gETSOCKNAMe,
	(void **) &gETSOCKOPt,
	(void **) &gETTIMEOFDAy,
	(void **) &lISTEn,
	(void **) &lSEEk,
#ifdef __APPLE__
	(void **) &mALLOc,
#endif
	(void **) &mMAp,
	(void **) &mUNMAp,
	(void **) &oPEn,
	(void **) &pOLl,
	(void **) &pREAd,
	(void **) &pWRITe,
	(void **) &rEAd,
	(void **) &rEADv,
#ifdef __APPLE__
	(void **) &rEALLOc,
#endif
	(void **) &rECv,
	(void **) &rECVFROm,
	(void **) &rECVMSg,
	(void **) &sELECt,
	(void **) &sENd,
	(void **) &sENDMSg,
	(void **) &sENDTo,
	(void **) &sETITIMEr,
	(void **) &sETSOCKOPt,
	(void **) &sHUTDOWn,
	(void **) &sIGACTIOn,
	(void **) &sIGPENDINg,
	(void **) &sIGPROCMASk,
	(void **) &sIGSUSPENd,
	(void **) &sIGTIMEDWAIt,
	(void **) &sIGWAIt,
	(void **) &sIGWAITINFo,
	(void **) &sOCKEt,
#ifdef __APPLE__
	(void **) &vALLOc,
	(void **) &vM_ALLOCATe,
	(void **) &vM_DEALLOCATe,
	(void **) &vM_MAp,
	(void **) &vM_REMAp,
#endif
	(void **) &wRITe,
	(void **) &wRITEv
};
