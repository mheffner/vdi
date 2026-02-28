#ifndef WITHOUT_ETIQUETTE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <stdarg.h>
#include <uck_etiquette.h>

static void uck_etiquette_handler(int signum);

int
uck_etiquette_use(void)
{
	sigset_t         set;
	struct sigaction act;

	sigfillset(&set);
	sigprocmask(SIG_SETMASK, &set, NULL);
	memset(&act, 0, sizeof(act));
	sigfillset(&act.sa_mask);
	act.sa_handler = SIG_IGN;
	sigaction(SIGHUP,  &act, NULL);
	sigaction(SIGINT,  &act, NULL);
	sigaction(SIGQUIT, &act, NULL);
	sigaction(SIGPIPE, &act, NULL);
	act.sa_handler = uck_etiquette_handler;
	sigaction(SIGTERM, &act, NULL);
	sigaction(SIGBUS,  &act, NULL);
	sigaction(SIGFPE, &act, NULL);
	sigaction(SIGILL, &act, NULL);
	sigaction(SIGSEGV, &act, NULL);
	sigaction(SIGSYS, &act, NULL);
	sigaction(SIGXCPU, &act, NULL);
	sigaction(SIGXFSZ, &act, NULL);
	sigemptyset(&set);
	sigprocmask(SIG_SETMASK, &set, NULL);
	return 0;
}

void
uck_etiquette_exit(const char *fmt, ...)
{
	va_list args;
	char    buf[BUFSIZ];

	va_start(args, fmt);
	vsnprintf(buf, sizeof(buf), fmt, args);
	va_end(args);

	fprintf(stderr,
		"\n"
		"An internal error has occurred: %s.\n"
		"Please send bug reports to <dejaqu@californiadigital.com>.\n"
		"\n", buf);
	exit(EXIT_FAILURE);
}

static void
uck_etiquette_handler(int signum)
{
	int i;

	struct {
		int signum;
		char *msg;
	} sigmsg[] = {
		{ SIGTERM, "Termination signal" },
		{ SIGBUS,  "Access to undefined portion of a memory object" },
		{ SIGFPE,  "Erroneous arithmetic operation" },
		{ SIGILL,  "Illegal instruction" },
		{ SIGSEGV, "Invalid memory reference" },
		{ SIGSYS,  "Bad system call" },
		{ SIGXCPU, "CPU-time limit exceeded" },
		{ SIGXFSZ, "File-size limit exceeded" },
		{ 0,       NULL}
	};

	for (i = 0; sigmsg[i].signum > 0; i++) {
		if (sigmsg[i].signum == signum) {
			(void) write(STDERR_FILENO,
				     "An error has occurred: \"", 24);
			(void) write(STDERR_FILENO, sigmsg[i].msg,
				     strlen(sigmsg[i].msg));
			(void) write(STDERR_FILENO, "\"\n", 2);
			(void) write(STDERR_FILENO,
				     "Please send bug reports to "
				     "<dejaqu@californiadigital.com>.\n", 60);
			break;
		}
	}

	_exit(EXIT_FAILURE);
}

#endif /* !WITHOUT_ETIQUETTE */
