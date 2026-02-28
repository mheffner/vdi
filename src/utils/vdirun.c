/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdirun.c 900 2005-01-17 15:53:33Z mheffner $
 */

/*
 * Run a libvdi job across multiple machines.
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <limits.h>
#include <sys/select.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <stdarg.h>
#include <signal.h>

#ifndef MAXHOSTNAMELEN
#define MAXHOSTNAMELEN	64
#endif


static sig_atomic_t quit;
extern char **environ;

struct host {
	char	 name[MAXHOSTNAMELEN];
	char 	 qp[16];
	char	 lid[16];
	char	 buf[1024];
	int	 dead;		/* output hit EOF */
	int	 pid;
	FILE	*out, *in;
	FILE	*f;
	ssize_t	 off;
};

struct host *hosts;

void jobexec(struct host *host, const char *server, int port,
    int np, int rank, char **av);

void
usage(const char *pname)
{

	fprintf(stderr,
	    "Usage:\n"
	    "\t%s <np> <hostfile> <job> arg1 arg2 ...\n", pname
		);
	exit(1);
}

void
sigfunc(int sig)
{

	quit = 1;
}

int
fdprintf(int fd, const char *fmt, ...)
{
	va_list args;
	char *s;

	va_start(args, fmt);
	vasprintf(&s, fmt, args);
	va_end(args);

	write(fd, s, strlen(s));
	free(s);
	return 0;
}

void
host_print(const struct host *h)
{

	printf("%s: %s\n", h->name, h->buf);
	fprintf(h->f, "%s: %s\n", h->name, h->buf);
}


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
		return r >= buflen ? -1 : 0;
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
			return r >= buflen ? -1 : 0;
		}
		cp = strtok_r(NULL, ":", &ptr);
	}

	return -1;
}


int
main(int ac, char **av)
{
	int np;
	FILE *hfile;
	int i;
	int ndead;
	int flags;
	ssize_t r;
	char *p, *c;
	int status;
	struct timeval tv = { 0, 100000 };	/* 100ms */
	fd_set fs;
	int bigfd;
	int port;
	char buf[1024];

	if (ac < 4)
		usage(*av++);
	else
		*av++;

	np = atoi(*av++);
	hosts = malloc(sizeof(struct host) * np);
	if (hosts == NULL) {
		perror("hosts");
		return 1;
	}

	hfile = fopen(*av++, "r");
	if (hfile == NULL) {
		perror("hostfile");
		return 1;
	}


	for (i = 0; i < np; i++) {
		if (fgets(hosts[i].name, sizeof(hosts[i].name), hfile) == NULL) {
			fprintf(stderr, "Not enough hostnames in host file\n");
			return 1;
		}
		if (hosts[i].name[strlen(hosts[i].name) - 1] == '\n')
			hosts[i].name[strlen(hosts[i].name) - 1] = '\0';

		hosts[i].dead = 0;
		hosts[i].off = 0;

		hosts[i].f = fopen(hosts[i].name, "w");
		if (hosts[i].f == NULL) {
			fprintf(stderr, "Can't open output file for %s\n", hosts[i].name);
			return 1;
		}
	}

	if (signal(SIGINT, sigfunc) == SIG_ERR) {
		printf("failed to set sigaction\n");
		return 1;
	}

	/* Execute the first job and grab the port number. */
	jobexec(&hosts[0], NULL, 0, np, 0, av);

	port = 0;
	while (port == 0) {
		if (fgets(buf, sizeof(buf), hosts[0].out) == NULL) {
			printf("failed to read line from rank 0\n");
			return 1;
		}

		if (buf[strlen(buf) - 1] == '\n')
			buf[strlen(buf) - 1] = '\0';

		if (strncmp(buf, "Server port: ", sizeof("Server port: ")-1)
		    == 0) {
			port = atoi(buf + sizeof("Server port: ") - 1);
		} else {
			printf("%s: %s\n", hosts[0].name, buf);
			fprintf(hosts[0].f, "%s: %s\n", hosts[0].name, buf);
		}
	}

	for (i = 1; i < np; i++) {
		jobexec(&hosts[i], hosts[0].name, port, np,
		    i, av);
	}

	/* done with in descriptors */
	for (i = 0; i < np; i++)
		fclose(hosts[i].in);

	/* set non-blocking? */
	for (i = 0; i < np; i++) {
		flags = fcntl(fileno(hosts[i].out), F_GETFL);
		if (flags == -1) {
			perror("fcntl");
			return 1;
		}

		if (fcntl(fileno(hosts[i].out), F_SETFL, flags | O_NONBLOCK)
		    == -1) {
			perror("fcntl");
			return 1;
		}
	}

	ndead = 0;
	FD_ZERO(&fs);
	while (ndead < np) {
		bigfd = 0;
		for (i = 0; i < np; i++) {
			if (hosts[i].dead)
				continue;
			FD_SET(fileno(hosts[i].out), &fs);
			if (fileno(hosts[i].out) > bigfd)
				bigfd = fileno(hosts[i].out);
		}

		if (select(bigfd+1, &fs, NULL, NULL, &tv) < 0) {
			fprintf(stderr, "Failed on select call");
			return 1;
		}

		

		for (i = 0; i < np; i++) {
			if (hosts[i].dead)
				continue;

			/* XXX overflow? */

			if (wait4(hosts[i].pid, &status, WNOHANG, NULL) > 0) {
				hosts[i].dead = 1;
				ndead++;
				FD_CLR(fileno(hosts[i].out), &fs);
				if (WIFSIGNALED(status))
					printf("%s: Host was killed with sig %d\n",
					    hosts[i].name, WTERMSIG(status));
			}

			if (quit && !hosts[i].dead) {
				printf("killing process %d\n", i);
				if (kill(hosts[i].pid, SIGKILL) == -1) {
					printf("failed to kill process\n");
					return 1;
				}
				hosts[i].dead = 1;
				ndead++;
				FD_CLR(fileno(hosts[i].out), &fs);
				wait4(hosts[i].pid, &status, 0, NULL);
				if (WIFSIGNALED(status))
					printf("%s: Host was killed with sig %d\n",
					    hosts[i].name, WTERMSIG(status));
			}

			if (!FD_SET(fileno(hosts[i].out), &fs) && !hosts[i].dead)
				continue;

			r = read(fileno(hosts[i].out), hosts[i].buf + hosts[i].off,
			    sizeof(hosts[i].buf) - hosts[i].off - 1);
			if (r == -1 && errno == EAGAIN)
				continue;
			if (r == -1) {
				printf("error reading from %s\n", hosts[i].name);
				return 1;
			}
			if (r == 0) {
				if (hosts[i].off > 0)
					host_print(&hosts[i]);
				if (hosts[i].dead)
					printf("%s: ** HOST DIED **\n",
					    hosts[i].name);
				continue;
			}
			do {
				*(hosts[i].buf + hosts[i].off + r) = '\0';
				hosts[i].off += r;
				while ((p = strchr(hosts[i].buf, '\n')) != NULL) {
					*p = '\0';
					host_print(&hosts[i]);
					c = hosts[i].buf;
					p++;
					while ((*c++ = *p++) != '\0');
					hosts[i].off = strlen(hosts[i].buf);
				}
				r = read(fileno(hosts[i].out), hosts[i].buf +
				    hosts[i].off,
				    sizeof(hosts[i].buf) - hosts[i].off - 1);
			} while (r > 0);

			if (hosts[i].dead)
				printf("%s: ** HOST DIED **\n", hosts[i].name);
		}
	}

	return 0;
}

void
jobexec(struct host *host, const char *server, int port,
    int np, int rank, char **av)
{
	char cmdline[1024 * 5];
	char buf[1024];
	char dirname[PATH_MAX];
	char envdir[PATH_MAX];
	char fullpath[PATH_MAX];
	char realexecpath[PATH_MAX];
	int out[2], in[2];
	int i, j;
	char **args, **env;
	int count;

	if (pipe(out) == -1) {
		perror("pipe");
		return;
	}
	if (pipe(in) == -1) {
		perror("pipe");
		return;
	}

	host->pid = fork();
	if (hosts->pid == -1) {
		fprintf(stderr, "Failed to fork process %d", i);
		return;
	}
	if (host->pid == 0) {
		signal (SIGINT, SIG_DFL);
		signal (SIGQUIT, SIG_DFL);
		signal (SIGTSTP, SIG_DFL);
		signal (SIGTTIN, SIG_DFL);
		signal (SIGTTOU, SIG_DFL);
		signal (SIGCHLD, SIG_DFL);

		close(out[0]);
		close(in[1]);

		if (dup2(out[1], STDOUT_FILENO) == -1) {
			perror("dup2");
			_exit(1);
		}
		if (dup2(out[1], STDERR_FILENO) == -1) {
			perror("dup2");
			_exit(1);
		}

		if (rank == 0) {
			if (dup2(in[0], STDIN_FILENO) == -1) {
				perror("dup2");
				_exit(1);
			}
		} else
			close(in[0]);
		close(out[1]);
	
		/* XXX: this is ugly beyond believe... */

		/* environment processing */

		/* create DV directory */
		sprintf(dirname, "/home/mheffner/tmp/dv_%s", host->name);
		mkdir(dirname, 0700);

		sprintf(envdir, "DEJAVU_BASE=%s", dirname);

		for (count = 0; environ[count] != NULL; count++);

		/* Increase for DEJAVU_BASE and NULL */
		count += 2;

		env = (char **)malloc(sizeof(char *) * count);
		env[0] = envdir;
		for (i = 1; i < count - 1; i++)
			env[i] = environ[i - 1];
		env[i] = NULL;

		/* argument processing... */
		if (/*realpath(*av, realexecpath) == NULL*/1)
			sprintf(realexecpath, "%s", *av);

		av++;
		sprintf(cmdline, "ssh %s %s",
		    host->name, realexecpath);

		for (i = 0; av[i] != NULL; i++) {
			strcat(cmdline, " ");
			strcat(cmdline, av[i]);
		}

		if (server != NULL) {
			sprintf(buf, " -server %s", server);
			strcat(cmdline, buf);
		}
		if (port != 0) {
			sprintf(buf, " -port %d", port);
			strcat(cmdline, buf);
		}

		sprintf(buf, " -np %d -rank %d", np, rank);
		strcat(cmdline, buf);

		/* count args */
		for (j = 0, count = 0; j < strlen(cmdline); j++)
			if (cmdline[j] == ' ')
				count++;
		count++;

		args = (char **)malloc(sizeof(char *) * (count + 1));

		for (j = 0; j < count; j++) {
			if (j == 0)
				args[j] = strtok(cmdline, " ");
			else
				args[j] = strtok(NULL, " ");
		}
		args[j] = NULL;

		/* Figure out the full path */
		uck_get_fullpath("ssh", fullpath, sizeof(fullpath));

		if (execve(fullpath, args, env) == -1)
			perror("can't run execlp");
		_exit(1);
	}
	if (host->pid > 0) {
		close(out[1]);
		close(in[0]);

		host->out = fdopen(out[0], "r");
		host->in = fdopen(in[1], "w");

		if (host->out == NULL || host->in == NULL) {
			fprintf(stderr, "Error: can't fdopen streams\n");
			return;
		}
	}
}
