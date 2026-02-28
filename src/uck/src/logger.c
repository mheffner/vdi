
#include <ctypes.h>
__RCSID("$Id: logger.c 3219 2005-06-01 13:54:02Z jruscio $");

#include <stdlib.h> /* abort() */
#include <unistd.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#ifdef WITH_THREADS
#include <pthread.h>
#endif

#include <uck_assert.h>
#include <uck_ioutils.h>
#include <uck_syscall.h>
#include <logger.h>


/* the file descriptor to output log messages to, defaults to stdout */
int uck_log_fd = STDOUT_FILENO;

/* adds a specific string to header */
static const char* uck_log_headers[]={"[General]","[Alloc]","[Comm]",
	"[Chkpt]", "[Time]", "[Signal]", "[Assert]", "[Commit Log]",
	"[Threads]", "[FDIO]", "[Object File]", "[File I/O]"};

/* holds the IP address */
char uck_log_ipaddr[INET_ADDRSTRLEN];

/*
 * uck_log_write()
 *
 * This is defined separately from uck_write so as
 * to allow lprintf's inside of the uck_write call
 *
 */
static size_t
uck_log_write(int fd, void *dp, size_t sz)
{
	ssize_t wr_count = 0;
	size_t total_count = 0;

#if defined(TOU) || defined(DEJAVU)
	#if 0
	/* Enable if this is needed. */
	if (wRITe == NULL)
		return -1;
	#endif
#endif

	while(total_count < sz) {

		wr_count =
#if defined(TOU) || defined(DEJAVU)
		uck_sys_write
#else
		write
#endif
		(fd, (char *)dp, sz);

		if(wr_count < 0 && errno != EINTR)
			abort();
		else
			total_count += wr_count;
	}

#ifndef WITH_THREADS
	if(fd == STDOUT_FILENO){
		fflush(stdout);
	}
#endif

	return wr_count;
}

/*******************************************************************
* Name: uck_log_set_ipaddr	
*
* Allows you to specify an IP address 
*******************************************************************/
void
uck_log_set_ipaddr(struct sockaddr_in *addr)
{

	strncpy(uck_log_ipaddr, inet_ntoa(addr->sin_addr), INET_ADDRSTRLEN);
}

/*******************************************************************
* Name: uck_set_log_fd	
*
* Allows you to have the log output to whatever file
*	descriptor you wish
*******************************************************************/
void
uck_log_set_fd(int fd)
{
#ifdef DEBUG
	/* ensure valid file descriptor */
	if(fd >= 0){
		abort();
	}
#endif
	uck_log_fd = fd;
}

int
uck_log_get_fd(void)
{
	return uck_log_fd;
}

/*******************************************************************
* Name: uck_set_log_ouput_file
*	Opens up a file for the Logger to output too.
*******************************************************************/
int
uck_log_set_logfile(const char * fname)
{

	if( (uck_log_fd = OPEN(fname, O_CREAT|O_WRONLY|O_TRUNC)) == -1 )
	{
		fprintf(stderr, "Unable to open %s", fname);
		perror("");
	}

	return uck_log_fd;
}

/*******************************************************************
* Name: uck_log_time_stamp
*
* generates timestamps for the log file 
*******************************************************************/
#define MAX_TIME_STRING_LEN 128
#if 0
static int
uck_log_time_stamp(void)
{
	struct timeval tp;
	char time_string[MAX_TIME_STRING_LEN];
	int string_length;

	/* get the current time */
	if( gettimeofday(&tp, NULL) < 0){
		abort();
	}

	/* convert it to a string */
	if((string_length = snprintf(time_string, MAX_TIME_STRING_LEN,
				"%lu _& %lu _& ", tp.tv_sec, tp.tv_usec))
				< 0){
		abort();
	}

	/* write it to the log file */
	uck_log_write(uck_log_fd, time_string, string_length);

	return string_length;
}
#endif

/*******************************************************************
* Name: uck_lprintf
*
* Given a log message, uck_lprintf prepends it with scads of
* useful information in thread-safe manner that causes no mallocs
* 
* Prepended:
* (1) Timestamp
* (2) IP Address
* (3) PID
* (4) Category string
* (5) File name
* (6) Line number
*******************************************************************/
int
uck_log_printf(int flag, int line, const char * file, const char * fmt, ...)
{
	char log_buffer[MAX_LOG_STRING_LEN];
	int total_char = 0,
	      num_char = 0;
	va_list ap;

	va_start(ap, fmt);

	/* write the time stamp */
	/*total_char = uck_log_time_stamp();*/

	/* write our log message header */
#if defined(WITH_THREADS)
	SYS_ASSERT((num_char = snprintf(log_buffer, MAX_LOG_STRING_LEN,
				"%s %d %#lX %s %s %d : ", uck_log_ipaddr,
				getpid(), pthread_self(),
				uck_log_headers[flag], file, line)));
#else
	SYS_ASSERT((num_char = snprintf(log_buffer, MAX_LOG_STRING_LEN,
				"%s %d %s %s %d : ", uck_log_ipaddr,
				getpid(), uck_log_headers[flag], file, line)));
#endif

	assert(MAX_LOG_STRING_LEN > num_char);

	/* write the log message */
	if(( num_char +=
		vsnprintf(log_buffer+num_char, MAX_LOG_STRING_LEN-num_char, fmt,
			ap))
			< 0){
		abort();
	}

	total_char = uck_log_write(uck_log_fd, log_buffer, num_char);

#if defined(DEBUG)
	if (uck_log_fd != STDOUT_FILENO)
		SYS_ASSERT(
#ifdef __linux__
			fdatasync
#else
			fsync
#endif
			    (uck_log_fd));
#endif

	va_end(ap);

	return total_char;
}
