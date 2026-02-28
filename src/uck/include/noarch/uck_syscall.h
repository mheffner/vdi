#ifndef UCK_SYSCALL_H 
#define UCK_SYSCALL_H

#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 500
#endif

#ifdef __APPLE__
#include <mach/vm_map.h>
#include <mach/mach_init.h>
#endif


#include <stdlib.h>
#include <stdint.h>
#include <sys/time.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <stdarg.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>

#include <uck_syscall_os.h>

#ifdef __APPLE__
#define UCK_SYS_NAME(pre, n) pre ## n
#define UCK_SYS_STATIC	static
#else
#define UCK_SYS_NAME(pre, n)	n
#define UCK_SYS_STATIC
#endif

#define SAVE_ERRNO()	uck_sys_errno = errno
extern int uck_sys_errno;

/* enumeration of function pointers
 * This _must_ be in alphabetical order and any 
 * additions here must be complemented with additions in syscall_ptr
 */
typedef enum
{
	SYS_ACCEPT,
	SYS_BIND,
#ifdef __APPLE__
	SYS_CALLOC,
#endif
	SYS_CLOSE,
	SYS_CONNECT,
	SYS_DUP,
	SYS_FCHDIR,
	SYS_FCNTL,
#ifdef __linux__
	SYS_FDATASYNC,
#endif
	SYS_FORK,
	SYS_FSTAT,
	SYS_FSYNC,
	SYS_FTRUNCATE,
#ifdef __linux__
	SYS_FXSTAT,
#endif
	SYS_GETHOSTBYADDR,
	SYS_GETHOSTBYADDR_R,
	SYS_GETHOSTBYNAME,
	SYS_GETHOSTBYNAME_R,
	SYS_GETPEERNAME,
	SYS_GETSOCKNAME,
	SYS_GETSOCKOPT,
	SYS_GETTIMEOFDAY,
	SYS_LISTEN,
	SYS_LSEEK,
#ifdef __APPLE__
	SYS_MALLOC,
#endif
	SYS_MMAP,
	SYS_MUNMAP,
	SYS_OPEN,
	SYS_POLL,
	SYS_PREAD,
	SYS_PWRITE,
	SYS_READ,
	SYS_READV,
#ifdef __APPLE__
	SYS_REALLOC,
#endif
	SYS_RECV,
	SYS_RECVFROM,
	SYS_RECVMSG,
	SYS_SELECT,
	SYS_SEND,
	SYS_SENDMSG,
	SYS_SENDTO,
	SYS_SETITIMER,
	SYS_SETSOCKOPT,
	SYS_SHUTDOWN,
	SYS_SIGACTION,
	SYS_SIGPENDING,
	SYS_SIGPROCMASK,
	SYS_SIGSUSPEND,
	SYS_SIGTIMEDWAIT,
	SYS_SIGWAIT,
	SYS_SIGWAITINFO,
	SYS_SOCKET,
#ifdef __APPLE__
	SYS_VALLOC,
	SYS_VM_ALLOCATE,
	SYS_VM_DEALLOCATE,
	SYS_VM_MAP,
	SYS_VM_REMAP,
#endif
	SYS_WRITE,
	SYS_WRITEV
} uck_sys_enum_t;


/* The interface to force the overriding of a function */
#if defined(__linux__)
void uck_sys_override(uck_sys_enum_t syscall);
#elif defined(__APPLE__)
void uck_sys_override(uck_sys_enum_t syscall, const void *override_func);
#else
#error "Unsupported"
#endif

/* 
 * "guard" wrappers to system calls
 */

int uck_sys_open(const char *pathname, int flags, ...);

int uck_sys_socket(int domain, int type, int protocol);

int uck_sys_dup(int oldfd);

int uck_sys_connect(int sockfd, const struct sockaddr *serv_addr,
		socklen_t addrlen);

int uck_sys_bind(int sockfd, const struct sockaddr *my_addr, socklen_t addrlen);

int uck_sys_listen(int s, int backlog);

int uck_sys_accept(int s, struct sockaddr *addr, socklen_t *addrlen);

ssize_t uck_sys_send(int s, const void *buf, size_t len, int flags);

ssize_t uck_sys_sendto(int s, const void *buf, size_t len, int flags,
		const struct sockaddr *to, socklen_t tolen);

ssize_t uck_sys_sendmsg(int s, const struct msghdr *msg, int flags);

ssize_t uck_sys_write(int fd, const void *buf, size_t count);

ssize_t uck_sys_writev(int fd, const struct iovec *vector, int count);

ssize_t uck_sys_recv(int s, void *buf, size_t len, int flags);

ssize_t uck_sys_recvfrom(int s, void *buf, size_t len, int flags,
		struct sockaddr *from, socklen_t *fromlen);

ssize_t uck_sys_recvmsg(int s, struct msghdr *msg, int flags);

ssize_t uck_sys_read(int fd, void *buf, size_t count);

ssize_t uck_sys_readv(int fd, const struct iovec *vector, int count);

int uck_sys_close(int fd);

int uck_sys_select(int n, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, 
		struct timeval *timeout);

int uck_sys_getsockname(int s, struct sockaddr *name, socklen_t *namelen);

int uck_sys_getsockopt(int s, int level, int optname, const void *optval,
    socklen_t *optlen);

int uck_sys_sigaction(int signum, const struct sigaction *act,
		struct sigaction *oldact);

int uck_sys_setitimer(int which, const struct itimerval *value,
		struct itimerval *ovalue);

struct hostent * uck_sys_gethostbyname(const char *name);

int uck_sys_gettimeofday(struct timeval *tv, struct timezone *tz);

pid_t uck_sys_fork(void);

int uck_sys_fcntl_va(int fd, int cmd, va_list ap);

int uck_sys_fcntl(int fd, int cmd, ...);

void* uck_sys_mmap(void *start, size_t length, int prot, int flags, int fd,
		                off_t offset);

int uck_sys_munmap(void *start, size_t length);

ssize_t uck_sys_pread(int fd, void *buf, size_t count, off_t offset);

ssize_t uck_sys_pwrite(int fd, const void *buf, size_t count, off_t offset);

off_t uck_sys_lseek(int fd, off_t offset, int whence);

int uck_sys_ftruncate(int fd, off_t length);

int uck_sys_fstat(int fd, struct stat *buf);

int uck_sys_fsync(int fd);

int uck_sys_fdatasync(int fd);

int uck_sys_setsockopt(int s, int level, int optname, const void *optval,
		socklen_t optlen);

int uck_sys_sigprocmask(int how, const sigset_t *set, sigset_t *oldset);

int uck_sys_sigpending(sigset_t *set);

int uck_sys_sigsuspend(const sigset_t *mask);

int uck_sys_sigwait(const sigset_t *set, int *sig);

int uck_sys_sigwaitinfo(const sigset_t *set, siginfo_t *info);

int uck_sys_sigtimedwait(const  sigset_t  *set,  siginfo_t *info, const struct
    timespec *timeout);

int uck_sys_shutdown(int s, int how);

int
uck_sys_gethostbyname_r(const char *name, struct hostent *ret, char *buf,
		size_t buflen, struct hostent **result, int *h_errnop);

struct hostent *
uck_sys_gethostbyaddr(const void *addr, socklen_t len, int type);

int
uck_sys_gethostbyaddr_r(const void *addr, socklen_t len, int type,
		struct hostent *ret, char *buf, size_t buflen,
		struct hostent **result, int *h_errnop);

ssize_t uck_sys_recvmsg(int s, struct msghdr *msg, int flags);

int uck_sys_getpeername(int s, struct sockaddr *name, socklen_t *namelen);

int uck_sys_fchdir(int fd);

#ifdef __APPLE__
void * uck_sys_malloc(size_t size);
void * uck_sys_calloc(size_t count, size_t size);
void * uck_sys_valloc(size_t size);
void * uck_sys_realloc(void *ptr, size_t size);

kern_return_t uck_sys_vm_allocate(mach_port_t target_task,
		vm_address_t *address, vm_size_t size, boolean_t anywhere);

kern_return_t uck_sys_vm_deallocate(mach_port_t target_task,
		vm_address_t address, vm_size_t size);

kern_return_t uck_sys_vm_map (vm_map_t target_task, vm_address_t *address,
		vm_size_t size, vm_address_t mask, boolean_t anywhere,
		memory_object_t memory_object, vm_offset_t offset,
		boolean_t copy, vm_prot_t cur_protection,
		vm_prot_t max_protection, vm_inherit_t inheritance);

kern_return_t uck_sys_vm_remap (vm_map_t target_task, vm_address_t *address,
		vm_size_t size, vm_address_t mask, boolean_t anywhere,
		mach_port_t source_task, vm_address_t source_address,
		boolean_t copy, vm_prot_t *cur_protection,
		vm_prot_t *max_protection, vm_inherit_t inheritance);
#endif

#endif
