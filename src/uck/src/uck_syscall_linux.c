/******************************************************************************
 * File Name: uck_syscall_linux.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   7/27/2005
 * Modified:  $Id: uck_syscall_linux.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: For a detailed module description refer to uck_syscall_linux.h
 * 
 ******************************************************************************
 */
#include <dlfcn.h>

#include <ctypes.h>
__RCSID("$Id: uck_syscall_linux.c 4087 2005-08-02 20:34:51Z njones $");

#include <uck_syscall.h>

#include <uck_syscall_ptr.h>
#include <logger.h>
#include <uck_config.h>
#include <uck_assert.h>

int
uck_sys_fxstat(int ver, int fd, struct stat *buf)
{
	int err;

	CHECK_OVERRIDE(fXSTAt, SYS_FXSTAT);

	err = fXSTAt(ver, fd, buf);
	SAVE_ERRNO();

	return err;
}

int
uck_sys_fstat(int fd, struct stat *buf)
{
	return uck_sys_fxstat(_STAT_VER, fd, buf);
}

void
uck_sys_override(uck_sys_enum_t syscall)
{
	const char *err;

	*(uck_sys_func_ptrs[syscall]) =  dlsym(RTLD_NEXT,
			uck_sys_func_names[syscall]);

	/* check for error */
	if ( NULL != (err = dlerror()))  {
		fprintf (stderr, "%s\n", err);
		abort();
	}

	assert(NULL != *(uck_sys_func_ptrs[syscall]));
}
