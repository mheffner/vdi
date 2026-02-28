/******************************************************************************
 * File Name: linux/uck_progname.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   4/18/2005
 *
 * Description: Use procfs to deduce the path of the executable
 *
 ******************************************************************************
 */
#ifndef LINUX_PROGNAME_H
#define LINUX_PROGNAME_H

static inline char*
uck_get_progname(void)
{
	char proclink[PATH_MAX];
	int r;

	/* determine the path to the executable */
	snprintf(proclink, sizeof(proclink), "/proc/%d/exe",
	    getpid());

	r = readlink(proclink, uck_progname, sizeof(uck_progname));
	if (r == -1 || r >= (ssize_t)sizeof(uck_progname)) {
		lprintf(LCHKP, "Failed to get process name\n");
		exit(1);
	} else
		uck_progname[r] = '\0';

	return uck_progname;
}

#endif /* LINUX_PROGNAME_H */
