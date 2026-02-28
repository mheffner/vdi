/******************************************************************************
 * File Name: osx/uck_progname.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   4/18/2005
 *
 * Description: Retrieve the environment variable that contains the path
 *
 ******************************************************************************
 */
#ifndef OSX_PROGNAME_H
#define OSX_PROGNAME_H
#include <uck_envutils.h>

static inline char*
uck_get_progname(void)
{
#ifdef DEJAVU
	SYS_ASSERT(uck_env_parse_str("DEJAVU_BINPATH", uck_progname,
				sizeof(uck_progname), '\0'));
#else
	assert(0);
#endif

	return uck_progname;
}

#endif /* OSX_PROGNAME_H */
