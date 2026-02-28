/*
 * $Id: uck_ioutils.h 3832 2005-07-14 16:36:31Z mheffner $
 */
/******************************************************************************
* File Name: dvutils.h
* Author:    Joseph Ruscio
* Created:   05/27/2004
*
* Description: 
*
*******************************************************************************
* Copyright (C) 2004  Joseph Ruscio  http://www.californiadigital.com
******************************************************************************/
#ifndef CDCUTILS_H
#define CDCUTILS_H

#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <uck_assert.h>

#if defined(DEJAVU) || defined(TOU)
#include <uck_syscall.h>
#endif

#define UCK_SI755 (S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH)

/*
 * Since Mike likes to use non-portable functions we'll go ahead and fudge
 * this so his code will work
 */
#if defined(__linux__)
	#define __GNU_SOURCE
	#define	fdprintf	dprintf
#elif defined(__APPLE__)
	int fdprintf(int fd, const char *format, ...);
#endif

#define UCK_OPEN_FLAGS S_IRWXU|S_IRWXG

static inline int OPEN(const char* file_name, int flags){
  int fd;

#if defined(DEJAVU) || defined(TOU)
  if (flags & O_CREAT)
	  fd = uck_sys_open(file_name, flags, UCK_OPEN_FLAGS);
  else
	  fd = uck_sys_open(file_name, flags);
#else
  if (flags & O_CREAT)
	  fd = open(file_name, flags, UCK_OPEN_FLAGS);
  else
	  fd = open(file_name, flags);
#endif

  return fd;
}

//opens a file for appending
static inline int APPEND_FILE(const char *s)
{
  int fd;

  SYS_ASSERT((fd = OPEN(s, O_WRONLY|O_APPEND)));

  return fd;
}

static inline off_t
uck_end_offset(off_t offset, size_t len)
{
	return offset + (off_t) len;
}

static inline int
uck_file_exists(const char *pathname)
{
	struct stat sts;

	if ( 0 > stat(pathname, &sts) ){
		if (ENOENT == errno) 
			return FALSE;
		else
			return -1;
	}

	/* file exists */
	return TRUE;
}

/*
 * Prototypes
 */
ssize_t	uck_writen(int fd, const void *buf, size_t count);
ssize_t	uck_pwriten(int fd, const void *buf, size_t count, off_t offset);
ssize_t	uck_sendn(int fd, const void *buf, size_t count, int flags);
ssize_t	uck_readn(int fd, void *buf, size_t count);
ssize_t uck_preadn(int fd, void *buf, size_t count, off_t offset);
ssize_t	uck_recvn(int fd, void *buf, size_t count, int flags);

#endif /* CDCUTILS_H */
