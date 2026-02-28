/*
 * $Id: logger.h 3219 2005-06-01 13:54:02Z jruscio $
 */
/******************************************************************************
* File Name: logger.h
* Author:    Allen Kerr
* Created:   05/26/2004
*
* Description: Logging functionality.  
*	-Shouldn't malloc any memory
*	-prepends each output line with useful information 
*	-individual log files can be merged chronologically 
*	 with the log_merge script in the scripts/devel
*	
*	To enable logging you must #define DEBUG
*******************************************************************************/


#ifndef LOGGER_H
#define LOGGER_H


/* log is not currently supported in kernel level code */
#ifndef CDC_KEXT

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdarg.h>
#include <fcntl.h>
#include <unistd.h>
#include <netinet/in.h>

#include <ctypes.h>
#include <uck_config.h>


/* maximum outputable string of lprintf */
#define MAX_LOG_STRING_LEN 2048

/* Index into an array of strings to add a specific string to header */
enum {LGENR, LALLC, LCOMM, LCHKP, LTIME, LSIGN, LASRT, LCLOG, LTHR,
      LFDIO, LOBJ, LFILE};

/* initialization functions */
void uck_log_set_fd(int);
int  uck_log_get_fd(void);
int  uck_log_set_logfile(const char *);
void uck_log_set_ipaddr(struct sockaddr_in *);


/* logging function macro expands to call */
int uck_log_printf(int, int, const char *, const char *, ...);

/* macro will insert filename and line number at which it is called */
#ifdef DEBUG 
#define lprintf(flag, fmt, args...) \
	uck_log_printf(flag, __LINE__, __FILE__, fmt, ##args) 

#if(VERBOSE)
#define vlprintf(flag, fmt, args...) \
	uck_log_printf(flag, __LINE__, __FILE__, fmt, ##args) 
#else
#define vlprintf(...)		EMPTY_MACRO
#endif /* if VERBOSE */
	
#else
	#define vlprintf(...)	EMPTY_MACRO
	#define lprintf(...)	EMPTY_MACRO

#endif /* if DEBUG */

#else /* -D CDC_KEXT */

	#define vlprintf(...)	EMPTY_MACRO
	#define lprintf(...)	EMPTY_MACRO

#endif /* CDC_KEXT */

#endif /* LOGGER_H */
