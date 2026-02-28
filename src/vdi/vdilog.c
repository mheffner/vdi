/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdilog.c 4357 2005-08-24 15:27:20Z mheffner $");

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

#include "vdipriv.h"
#include "vdilog.h"

/* XXX: screaming to be abstracted! */

#ifdef _DARWIN
/* grab a hardware timer value */
static inline unsigned int timebase(void)
{
	unsigned int ret;

	asm volatile ("mftb %0" : "=r" (ret));

	return ret;
}
#endif

int
vdi_log(const char *file, int line, const char *type, const char *fmt, ...)
{
	va_list args;
	int ret;

	va_start(args, fmt);
	if (type != NULL)
		printf("[%s]\t", type);
	if (file != NULL)
		printf("[%s:%d]\t", file, line);
#if DEBUG
	if (type != NULL)
		printf("[tid:%#x]\t", (unsigned int)pthread_self());

#ifdef _DARWIN
	printf("[t: %#x]\t", timebase());
#endif
#endif
	ret = vprintf(fmt, args);
	printf("\n");
	va_end(args);

	fflush(stdout);

	return ret;
}

int
vdi_vapi_log(const char *file, int line, VAPI_ret_t errcode,
    const char *type, const char *fmt, ...)
{
	va_list args;
	int ret;

	va_start(args, fmt);
	if (type != NULL)
		printf("[%s]\t", type);
	if (file != NULL)
		printf("[%s:%d]\t", file, line);
#ifdef DEBUG
	if (type != NULL)
		printf("[tid:%#x]\t", (unsigned int)pthread_self());
#ifdef _DARWIN
	printf("[t: %#x]\t", timebase());
#endif
#endif
	ret = vprintf(fmt, args);
	printf(" (VAPI: %s)\n", VAPI_strerror(errcode));
	va_end(args);

	fflush(stdout);

	return ret;
}
