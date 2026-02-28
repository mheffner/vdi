#define _XOPEN_SOURCE 500

#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <stdarg.h>

#include <ctypes.h>
__RCSID("$Id: uck_ioutils.c 3873 2005-07-18 20:39:50Z jruscio $");

/* Can't go through normal symbols when we have overridden them */
#if defined(DEJAVU) || defined(METAMORI)
#include <logger.h>
#include <uck_syscall.h>

#define READ   uck_sys_read
#define WRITE  uck_sys_write
#define PREAD  uck_sys_pread
#define PWRITE uck_sys_pwrite
#define SEND   uck_sys_send
#define RECV   uck_sys_recv

#else

#define READ   read
#define WRITE  write
#define PREAD  pread
#define PWRITE pwrite
#define SEND   send
#define RECV   recv

#endif

#include "uck_ioutils.h"

/*
 * Loops on write(2) until count bytes are written. On non-blocking
 * descriptors will return a partial write. Respects interupted reads.
 */
ssize_t
uck_writen(int fd, const void *buf, size_t count)
{
	ssize_t r, tot;

	for (tot = 0; count > 0; tot += r, count -= r) {
		r = WRITE (fd, (void *)((intptr_t)buf + tot), count);
		if (r == -1 && errno != EINTR && errno != EAGAIN)
			return -1;
		else if (r == 0)
			return -2;
		else if(-1 == r)
			r = 0;

#ifdef DEJAVU
		vlprintf(LGENR, "Wrote %d of attempted %d bytes\n", r, count);
#endif
	}

	return tot;
}

/*
 * Loops on pwrite(2) until count bytes are written. On non-blocking
 * descriptors will return a partial write. Respects interupted reads.
 */
ssize_t
uck_pwriten(int fd, const void *buf, size_t count, off_t offset)
{
	ssize_t r, tot;

	for (tot = 0; count > 0; tot += r, count -= r) {
		r = PWRITE (fd, (void *)((intptr_t)buf + tot), count,
				offset + tot);
		if (r == -1 && errno != EINTR && errno != EAGAIN)
			return -1;
		else if (r == 0)
			return -2;
		else if(-1 == r)
			r = 0;

#ifdef DEJAVU
		vlprintf(LGENR, "Wrote %d of attempted %d bytes\n", r, count);
#endif
	}

	return tot;
}

/*
 * Loops on send(2) until count bytes are written. On non-blocking
 * descriptors will return a partial write. Respects interupted reads.
 */
ssize_t
uck_sendn(int fd, const void *buf, size_t count, int flags)
{
	ssize_t r, tot;


	for (tot = 0; count > 0; tot += r, count -= r) {
		r = SEND (fd, (void *)((intptr_t)buf + tot), count, flags);
		if (r == -1 && errno != EINTR  && errno != EAGAIN)
			return -1;
		else if (r == 0)
			return -2;
		else if(-1 == r)
			r = 0;

#ifdef DEJAVU
		vlprintf(LGENR, "Wrote %d of attempted %d bytes\n", r, count);
#endif
	}

	return tot;
}

/*
 * Same as above, but for read(2).
 */
ssize_t
uck_preadn(int fd, void *buf, size_t count, off_t offset)
{
	ssize_t r, tot;

	for (tot = 0; count > 0; tot += r, count -= r) {
		r = PREAD (fd, (void *)((intptr_t)buf + tot), count,
				offset + tot);

		if (r == -1 && EINTR != errno && EAGAIN != errno){
			return -1;
		} else if (r == 0){
			return -2;
		} else if(-1 == r){
			r = 0;
		}
	}

	return tot;
}

/*
 * Same as above, but for read(2).
 */
ssize_t
uck_readn(int fd, void *buf, size_t count)
{
	ssize_t r, tot;

	for (tot = 0; count > 0; tot += r, count -= r) {
		r = READ (fd, (void *)((intptr_t)buf + tot), count);

		if (r == -1 && EINTR != errno && EAGAIN != errno){
			return -1;
		} else if (r == 0){
			return -2;
		} else if(-1 == r){
			r = 0;
		}
	}

	return tot;
}

/*
 * Same as above, but for recv(2).
 */
ssize_t
uck_recvn(int fd, void *buf, size_t count, int flags)
{
	ssize_t r, tot;

	for (tot = 0; count > 0; tot += r, count -= r) {
		r = RECV (fd, (void *)((intptr_t)buf + tot), count, flags);
		if (r == -1 && EINTR != errno  && EAGAIN != errno)
			return -1;
		else if (r == 0)
			return -2;
		else if(-1 == r)
			r = 0;
	}

	return tot;
}

#ifdef __APPLE__
int
fdprintf(int fd, const char *fmt, ...)
{
	va_list args;
	int slen;
	char buf[LINE_MAX];

	va_start(args, fmt);
	slen = vsnprintf(buf, sizeof(buf), fmt, args);
	va_end(args);

	slen = (slen >= ((int) sizeof(buf))) ? (int)(sizeof(buf)-1) : slen;

	return uck_writen(fd, buf, slen);
}
#endif
