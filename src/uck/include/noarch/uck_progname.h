/******************************************************************************
 * File Name: uck_progname.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   4/18/2005
 *
 * Description:Decide what OS we're running on and include the right
 * implementation 
 *
 ******************************************************************************
 */
#ifndef UCK_PROGNAME_H
#define UCK_PROGNAME_H

#include <limits.h>

char uck_progname[PATH_MAX];

#include <uck_progname_os.h>

#endif /* UCK_PROGNAME_H */
