/******************************************************************************
 * File Name: uck_syscall_linux.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   2003
 * Modified:  $Id: uck_syscall.c 4285 2005-08-15 19:32:49Z jruscio $
 * 
 * Description: For a detailed module description refer to uck_syscall_linux.h
 * 
 ******************************************************************************
 */
#include <dlfcn.h>

#include <ctypes.h>
__RCSID("$Id: uck_syscall.c 4285 2005-08-15 19:32:49Z jruscio $");

#include <uck_assert.h>
#include <arch_ctypes.h>
#include <logger.h>

#include <uck_syscall.h>
#include <uck_syscall_ptr.h>

/* user level errno */
int uck_sys_errno;

/* 
 * "guard" wrappers to system calls
 */

int
uck_sys_open(const char *pathname, int flags, ...)
{
	int err;
	mode_t mode;
	va_list ap;

	CHECK_OVERRIDE(oPEn, SYS_OPEN);

	if (flags & O_CREAT) {
		va_start(ap, flags);

#if defined(__APPLE__)
		mode = va_arg(ap, int);
#elif defined(__linux__)
		mode = va_arg(ap, mode_t);
#else
#error "Unsupported OS"
#endif

		va_end(ap);

		err = oPEn(pathname, flags, mode);
	} else{
		err = oPEn(pathname, flags);
	}

	vlprintf(LFILE, "%s: opened OS fd %d\n", pathname, err);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_socket(int domain, int type, int protocol)
{
	int err;

	CHECK_OVERRIDE(sOCKEt, SYS_SOCKET);

	err =  sOCKEt(domain, type, protocol);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_dup(int oldfd)
{
	int err;

	CHECK_OVERRIDE(dUp, SYS_DUP);

	err = dUp(oldfd);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_connect(int sockfd, const struct sockaddr *serv_addr, socklen_t addrlen)
{
	int err;

	CHECK_OVERRIDE(cONNECt, SYS_CONNECT);

	err = cONNECt(sockfd, serv_addr, addrlen);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_bind(int sockfd, const struct sockaddr *my_addr, socklen_t addrlen)
{
	int err;

	CHECK_OVERRIDE(bINd, SYS_BIND);

	err = bINd(sockfd, my_addr, addrlen);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_listen(int s, int backlog)
{
	int err;

	CHECK_OVERRIDE(lISTEn, SYS_LISTEN);

	err = lISTEn(s, backlog);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_accept(int s, struct sockaddr *addr, socklen_t *addrlen)
{
	int err;

	CHECK_OVERRIDE(aCCEPt, SYS_ACCEPT);

	err = aCCEPt(s, addr, addrlen);

	SAVE_ERRNO();
	return err;
}

ssize_t
uck_sys_send(int s, const void *buf, size_t len, int flags)
{
	ssize_t err;

	CHECK_OVERRIDE(sENd, SYS_SEND);

	err = sENd(s, buf, len, flags);

	SAVE_ERRNO();
	return err;
}

ssize_t
uck_sys_sendto(int s, const void *buf, size_t len, int flags,
		const struct sockaddr *to, socklen_t tolen)
{
	ssize_t err;

	CHECK_OVERRIDE(sENDTo, SYS_SENDTO);

	err = sENDTo(s, buf, len, flags, to, tolen);

	SAVE_ERRNO();
	return err;
}

ssize_t
uck_sys_sendmsg(int s, const struct msghdr *msg, int flags)
{
	ssize_t err;

	CHECK_OVERRIDE(sENDMSg, SYS_SENDMSG);

	err = sENDMSg(s, msg, flags);

	SAVE_ERRNO();
	return err;
}

ssize_t
uck_sys_write(int fd, const void *buf, size_t count)
{
	ssize_t err;

	/*
	 * WARNING:	This function can not contain calls to lprintf()
	 * 		because it is used to print messages from lprintf.
	 */

	CHECK_OVERRIDE(wRITe, SYS_WRITE);

	err = wRITe(fd, buf, count);

	SAVE_ERRNO();
	return err;
}

ssize_t
uck_sys_writev(int fd, const struct iovec *vector, int count)
{
	ssize_t err;

	CHECK_OVERRIDE(wRITEv, SYS_WRITEV);

	err = wRITEv(fd, vector, count);

	SAVE_ERRNO();
	return err;
}

ssize_t
uck_sys_recv(int s, void *buf, size_t len, int flags)
{
	ssize_t err;

	CHECK_OVERRIDE(rECv, SYS_RECV);

	err = rECv(s, buf, len, flags);

	SAVE_ERRNO();
	return err;
}

ssize_t
uck_sys_recvfrom(int s, void *buf, size_t len, int flags, struct sockaddr *from,
		socklen_t *fromlen)
{
	ssize_t err;

	CHECK_OVERRIDE(rECVFROm, SYS_RECVFROM);

	err = rECVFROm(s, buf, len, flags, from, fromlen);

	SAVE_ERRNO();
	return err;
}

ssize_t
uck_sys_recvmsg(int s, struct msghdr *msg, int flags)
{
	ssize_t err;

	CHECK_OVERRIDE(rECVMSg, SYS_RECVMSG);

	err = rECVMSg(s, msg, flags);

	SAVE_ERRNO();
	return err;
}

ssize_t
uck_sys_read(int fd, void *buf, size_t count)
{
	ssize_t err;

	CHECK_OVERRIDE(rEAd, SYS_READ);

	err = rEAd(fd, buf, count);

	SAVE_ERRNO();
	return err;
}

ssize_t
uck_sys_readv(int fd, const struct iovec *vector, int count)
{
	ssize_t err;

	CHECK_OVERRIDE(rEADv, SYS_READV);

	err = rEADv(fd, vector, count);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_close(int fd)
{
	int err;

	CHECK_OVERRIDE(cLOSe, SYS_CLOSE);

	err = cLOSe(fd);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_select(int n, fd_set *readfds, fd_set *writefds, fd_set *exceptfds,
		struct timeval *timeout)
{
	int err;

	CHECK_OVERRIDE(sELECt, SYS_SELECT);

	err = sELECt(n, readfds, writefds, exceptfds, timeout);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_getsockname(int s, struct sockaddr *name, socklen_t *namelen)
{
	int err;

	CHECK_OVERRIDE(gETSOCKNAMe, SYS_GETSOCKNAME);

	err = gETSOCKNAMe(s, name, namelen);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_getsockopt(int s, int level, int optname, const void *optval,
		socklen_t *optlen)
{
	int err;

	CHECK_OVERRIDE(gETSOCKOPt, SYS_GETSOCKOPT);

	err = gETSOCKOPt(s, level, optname, optval, optlen);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_sigaction(int signum, const struct sigaction *act,
		struct sigaction *oldact)
{
	int err;

	CHECK_OVERRIDE(sIGACTIOn, SYS_SIGACTION);
	lprintf(LGENR, "About to call sIGACTIOn %p\n", sIGACTIOn);
	err = sIGACTIOn(signum, act, oldact);
	lprintf(LGENR, "Returned from sIGACTIOn\n");

	SAVE_ERRNO();
	return err;
}

int
uck_sys_setitimer(int which, const struct itimerval *value,
		struct itimerval *ovalue)
{
	int err;

	CHECK_OVERRIDE(sETITIMEr, SYS_SETITIMER);

	err = sETITIMEr(which, value, ovalue);

	SAVE_ERRNO();
	return err;
}

struct hostent *
uck_sys_gethostbyname(const char *name)
{
	struct hostent *err;

	CHECK_OVERRIDE(gETHOSTBYNAMe, SYS_GETHOSTBYNAME);

	err = gETHOSTBYNAMe(name);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_gettimeofday(struct timeval *tv, struct timezone *tz)
{
	int err;

	CHECK_OVERRIDE(gETTIMEOFDAy, SYS_GETTIMEOFDAY);

	err = gETTIMEOFDAy(tv, tz);

	SAVE_ERRNO();
	return err;
}

pid_t
uck_sys_fork(void)
{
	pid_t err;

	CHECK_OVERRIDE(fORk, SYS_FORK);

	err = fORk();

	SAVE_ERRNO();
	return err;
}

#ifdef DEBUG
static void
uck_sys_dump_status_flags(int fd, long flags)
{
	/* check for no flags */
	if (flags == 0){
		lprintf(LFDIO, "Clearing FCNTL flags\n");
		return;
	}

#define X(x)							\
	if (flags & x)						\
		lprintf(LFDIO, "FCNTL: Set %s on fd %d\n", #x, fd)

	X(O_APPEND);
	X(O_NOCTTY);
	X(O_NONBLOCK);

	#ifdef __linux__
	X(O_DSYNC);
	X(O_RSYNC);
	X(O_SYNC);
	#endif

#undef X
}
#endif

int
uck_sys_fcntl_va(int fd, int cmd, va_list ap)
{
	int err;

	CHECK_OVERRIDE(fCNTl, SYS_FCNTL);

	switch (cmd) {
	case F_DUPFD:
	case F_SETFD:
	case F_SETFL:
	case F_SETOWN:
#ifdef __linux__
	case F_SETSIG:
	case F_SETLEASE:
	case F_NOTIFY:
#endif
	{
		long arg;

		arg = va_arg(ap, long);

#if defined(DEBUG) && !defined(CHECK)
		if (cmd == F_SETFL) {
			uck_sys_dump_status_flags(fd, arg);
		}
#endif

		err = fCNTl(fd, cmd, arg);
		break;
	}

	case F_GETLK:
	case F_SETLK:
	case F_SETLKW:
	{
		struct flock *lock;

		lock = va_arg(ap, struct flock *);
		err = fCNTl(fd, cmd, lock);
		break;
	}

	default:
		err = fCNTl(fd, cmd);
		break;
	};

	SAVE_ERRNO();
	return err;
}

int
uck_sys_fcntl(int fd, int cmd, ...)
{
	va_list ap;
	int err;

	va_start(ap, cmd);
	err = uck_sys_fcntl_va(fd, cmd, ap);
	va_end(ap);

	SAVE_ERRNO();
	return err;
}

void*
uck_sys_mmap(void *start, size_t length, int prot, int flags, int fd,
		                off_t offset)
{
	void *err;

	CHECK_OVERRIDE(mMAp, SYS_MMAP);

	err = mMAp(start, length, prot, flags, fd, offset);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_munmap(void *start, size_t length)
{
	int err;

	CHECK_OVERRIDE(mUNMAp, SYS_MUNMAP);

	err = mUNMAp(start, length);

	SAVE_ERRNO();
	return err;
}

#if 0
int
uck_sys_brk(void *end_data_segment)
{
	int err;

	CHECK_OVERRIDE(bRk, SYS_BRK);

	err = bRk(end_data_segment);

	SAVE_ERRNO();
	return err;
}

void*
uck_sys_sbrk(intptr_t increment)
{
	void *err;
	extern void* __sbrk(intptr_t);

	/* XXX: this is used by malloc. */

	/* CHECK_OVERRIDE(sBRk, SYS_SBRK); */

	if (sBRk == NULL)
		err = __sbrk(increment);
	else
		err = sBRk(increment);

	/* XXX: errno() is not initialized yet in thread case. */
	/*SAVE_ERRNO();*/
	uck_sys_errno = 0;
	return err;
}
#endif

ssize_t
uck_sys_pread(int fd, void *buf, size_t count, off_t offset)
{
	ssize_t err;

	CHECK_OVERRIDE(pREAd, SYS_PREAD);

	err = pREAd(fd, buf, count, offset);
	SAVE_ERRNO();

	return err;
}


ssize_t
uck_sys_pwrite(int fd, const void *buf, size_t count, off_t offset)
{
	ssize_t err;

	CHECK_OVERRIDE(pWRITe, SYS_PWRITE);

	err = pWRITe(fd, buf, count, offset);
	SAVE_ERRNO();

	return err;
}


off_t
uck_sys_lseek(int fd, off_t offset, int whence)
{
	off_t err;

	CHECK_OVERRIDE(lSEEk, SYS_LSEEK);

	err = lSEEk(fd, offset, whence);
	SAVE_ERRNO();

	return err;
}


int
#ifdef __APPLE__
uck_sys_poll(struct pollfd *ufds, unsigned long nfds, int timeout)
#else
uck_sys_poll(struct pollfd *ufds, nfds_t nfds, int timeout)
#endif
{
	int err;

	CHECK_OVERRIDE(pOLl, SYS_POLL);

	err = pOLl(ufds, nfds, timeout);
	SAVE_ERRNO();

	return err;
}

int
uck_sys_ftruncate(int fd, off_t length)
{
	int err;

	CHECK_OVERRIDE(fTRUNCATe, SYS_FTRUNCATE);

	err = fTRUNCATe(fd, length);
	SAVE_ERRNO();

	return err;
}

int
uck_sys_fsync(int fd)
{
	int err;

	CHECK_OVERRIDE(fSYNc, SYS_FSYNC);

	err = fSYNc(fd);
	SAVE_ERRNO();

	return err;
}

int
uck_sys_fdatasync(int fd)
{
	int err;

	CHECK_OVERRIDE(fDATASYNc, SYS_FDATASYNC);

	err = fDATASYNc(fd);
	SAVE_ERRNO();

	return err;
}

int
uck_sys_setsockopt(int s, int level, int optname, const void *optval,
		socklen_t optlen)
{
	int err;

	CHECK_OVERRIDE(sETSOCKOPt, SYS_SETSOCKOPT);

	err = sETSOCKOPt(s, level, optname, optval, optlen);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_sigprocmask(int how, const sigset_t *set, sigset_t *oldset)
{
	int err;

	CHECK_OVERRIDE(sIGPROCMASk, SYS_SIGPROCMASK);

	err = sIGPROCMASk(how, set, oldset);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_sigpending(sigset_t *set)
{
	int err;

	CHECK_OVERRIDE(sIGPENDINg, SYS_SIGPENDING);

	err = sIGPENDINg(set);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_sigsuspend(const sigset_t *mask)
{
	int err;

	CHECK_OVERRIDE(sIGSUSPENd, SYS_SIGSUSPEND);

	err = sIGSUSPENd(mask);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_sigwait(const sigset_t *set, int *sig)
{
	int err;

	CHECK_OVERRIDE(sIGWAIt, SYS_SIGWAIT);

	err = sIGWAIt(set, sig);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_sigwaitinfo(const sigset_t *set, siginfo_t *info)
{
	int err;

	CHECK_OVERRIDE(sIGWAITINFo, SYS_SIGWAITINFO);

	err = sIGWAITINFo(set, info);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_sigtimedwait(const  sigset_t  *set,  siginfo_t *info,
		const struct timespec *timeout)
{
	int err;

	CHECK_OVERRIDE(sIGTIMEDWAIt, SYS_SIGTIMEDWAIT);

	err = sIGTIMEDWAIt(set, info, timeout);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_shutdown(int s, int how)
{
	int err;

	CHECK_OVERRIDE(sHUTDOWn, SYS_SHUTDOWN);

	err = sHUTDOWn(s, how);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_gethostbyname_r(const char *name, struct hostent *ret, char *buf,
		size_t buflen, struct hostent **result, int *h_errnop)
{
	int err;

	CHECK_OVERRIDE(gETHOSTBYNAME_r, SYS_GETHOSTBYNAME_R);

	err = gETHOSTBYNAME_r(name, ret, buf, buflen, result, h_errnop);

	SAVE_ERRNO();
	return err;
}

struct hostent *
uck_sys_gethostbyaddr(const void *addr, socklen_t len, int type)
{
	struct hostent *err;

	CHECK_OVERRIDE(gETHOSTBYADDr, SYS_GETHOSTBYADDR);

	err = gETHOSTBYADDr(addr, len, type);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_gethostbyaddr_r(const void *addr, socklen_t len, int type,
		struct hostent *ret, char *buf, size_t buflen,
		struct hostent **result, int *h_errnop)
{
	int err;

	CHECK_OVERRIDE(gETHOSTBYADDR_r, SYS_GETHOSTBYADDR_R);

	err = gETHOSTBYADDR_r(addr, len, type, ret, buf, buflen, result,
			h_errnop);

	SAVE_ERRNO();
	return err;
}

int
uck_sys_getpeername(int s, struct sockaddr *name, socklen_t *namelen)
{
	int err;

	CHECK_OVERRIDE(gETPEERNAMe, SYS_GETPEERNAME);

	err = gETPEERNAMe(s, name, namelen);
	SAVE_ERRNO();

	return err;
}

int
uck_sys_fchdir(int fd)
{
	int err;

	CHECK_OVERRIDE(fCHDIr, SYS_FCHDIR);

	err = fCHDIr(fd);
	SAVE_ERRNO();

	return err;
}
