
/******************************************************************************
 * File Name: uck_envutils.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   3/18/2005
 *
 * Description:Utils to help query the applications environment 
 *
 ******************************************************************************
 */
#ifndef UCK_ENVUTILS_H
#define UCK_ENVUTILS_H
#include <uck_assert.h>

int uck_get_fullpath(const char *arg, char *buf, size_t buflen);

/* Allow the user to specify a default value */
static inline int
uck_env_parse_int(const char *name, int def)
{
	char *env;
	if(NULL != (env = getenv(name))){
		return atoi(env);
	} else {
		return def;
	}
}

static inline int
uck_env_parse_str(const char *name, char *dest, size_t len, char def)
{
	char *env;

	if(NULL != (env = getenv(name))){
		SYS_ASSERT(snprintf(dest, len, "%s", env));
		return 0;
	} else {
		dest[0] = def;
		return -1;
	}
}

#endif /* UCK_ENVUTILS_H */
