/******************************************************************************
 * File Name: uck_envutils.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   3/18/2005
 * Modified:  $Id: uck_envutils.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: For a detailed module description refer to uck_envutils.h
 * 
 ******************************************************************************
 */
#include <limits.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <uck_envutils.h>

#include <ctypes.h>
__RCSID("$Id: uck_envutils.c 4087 2005-08-02 20:34:51Z njones $");


/******************************************************************************
 * Name: uck_get_fullpath()
 * Author:  Mike Heffner <mheffner@californiadigital.com>
 * Created: 3/18/2005
 *
 * Description: Get the applications full path
 ******************************************************************************
 */
int
uck_get_fullpath(const char *arg, char *buf, size_t buflen)
{
	char tmp[PATH_MAX], tmp2[PATH_MAX];
	struct stat s;
	char *cp, *ptr;
	int r;

	/* If relative or absolute, use realpath(3) to clean it up. */
	if (arg[0] == '/' || arg[0] == '.') {
		cp = realpath(arg, tmp);
		if (cp == NULL)
			return -1;

		r = snprintf(buf, buflen, "%s", tmp);
		return r >= (int)buflen ? -1 : 0;
	}

	/* If not, then we must search the PATH. */
	cp = getenv("PATH");
	if (cp == NULL)
		return -1;

	snprintf(tmp, sizeof(tmp), "%s", cp);

	cp = strtok_r(tmp, ":", &ptr);
	while (cp != NULL) {
		snprintf(tmp2, sizeof(tmp2), "%s/%s", cp, arg);
		if (stat(tmp2, &s) == 0) {
			/* We know this is valid, so use realpath to
			 * get the correct path using the strtok_r buffer.
			 */
			cp = realpath(tmp2, tmp);
			if (cp == NULL)
				return -1;

			r = snprintf(buf, buflen, "%s", tmp);
			return r >= (int)buflen ? -1 : 0;
		}
		cp = strtok_r(NULL, ":", &ptr);
	}

	return -1;
}
