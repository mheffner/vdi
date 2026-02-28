/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: testvdi.c 900 2005-01-17 15:53:33Z mheffner $
 */

/*
 * very simple test program
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <netdb.h>
#include <errno.h>

#include <vdi.h>

#define CHUNKSIZE	256 * 1024
#define WINLEN		6

//#define VALID_TEST	1

#define MODDECR(i, n)	((i) == 0 ? (n - 1) : (i - 1))

static	vdidev_t cdidev;


int	mpd_init(int *ac, char ***av, int *np, int *rank);
int	mpd_uninit(void);
int	mpd_barrier(void);

void
barrier(void)
{

	mpd_barrier();
}

int main(int ac, char **av)
{
	int i;
	char buf[512];
	char *bigbuf;
	int loops;
	int64_t size;
	struct timeval tv_start, tv_end;
	long long usecs_start, usecs_end;
	int np, myrank;
#ifdef VALID_TEST
	int k;
#endif
	void **hnds;
	vdi_return_t ret;

	mpd_init(&ac, &av, &np, &myrank);

	if (ac != 4) {
		printf("Usage: testvdi bw|lt|shuf|tag|comm loops msgsize\n");
		return 1;
	}

	loops = atoi(av[2]);
	size = atoi(av[3]);

	if (strcmp(av[1], "lt") == 0 && size > sizeof(buf)) {
		printf("error: message too big\n");
		return 1;
	}
	/***** done startup ******/

	barrier();

	if (strcmp(av[1], "lt") == 0) {
		/* latency test!! */
		if (myrank == 0) {
			vdi_send(cdidev, 1, buf, size, 1);
			barrier();
			gettimeofday(&tv_start, NULL);
			for (i = 0; i < loops; i++) {
#ifdef VALID_TEST
				for (k = 0; k < size; k++)
					buf[k] = k;
#endif
				if (VDI_FAILED(vdi_send(cdidev, 1, buf, size, 1))) {
					printf("send[%d]: failed (%d)\n",
					    i, ret);
					return 1;
				}
				if (VDI_FAILED(vdi_recv(cdidev, 1, buf, size, 1, NULL))) {
					printf("recv[%d]: failed\n",
					    i);
					return 1;
				}
#ifdef VALID_TEST
				for (k = 0; k < size; k++)
					if (buf[k] != k) {
						printf("ERROR: **** invalid buffer: got: %d should; %d, at: %d\n", buf[k], k, k);
						return 1;
					}
#endif
					
			}
			gettimeofday(&tv_end, NULL);

			usecs_start = tv_start.tv_sec * 1e6 + tv_start.tv_usec;
			usecs_end = tv_end.tv_sec * 1e6 + tv_end.tv_usec;

			usecs_end = usecs_end - usecs_start;
			printf("Latency: %5.3g usecs\n", (double)usecs_end/(2.0 * (double)loops));
			sleep(2);
		} else {
			vdi_recv(cdidev, 0, buf, size, 1, NULL);
			barrier();
			for (i = 0; i < loops; i++) {
				if (VDI_FAILED(vdi_recv(cdidev, 0, buf, size, 1, NULL))) {
					printf("recv{%d]: failed\n",
					    i);
					return 1;
				}

				if (VDI_FAILED(vdi_send(cdidev, 0, buf, size, 1))) {
					printf("send[%d]: failed\n",
					    i);
					return 1;
				}
			}
			sleep(2);
		}
	} else if (strcmp(av[1], "bw") == 0) {
		/* bandwidth test!! */
		bigbuf = malloc(size);
		hnds = (void **)malloc(size * sizeof(void *));

		if (myrank == 0) {
			vdi_send(cdidev, 1, bigbuf, (int64_t)size, 1);
			gettimeofday(&tv_start, NULL);
			for (i = 0; i < loops; i++) {
				if (VDI_FAILED(vdi_async_send(cdidev, 1, bigbuf,
					(int64_t)size, 1, &hnds[i]))) {
					printf("can't send\n");
					return 1;
				}
			}
			for (i = 0; i < loops; i++)
				if (VDI_FAILED(vdi_async_wait(cdidev, hnds[i]))) {
					printf("can't wait for %d\n", i);
					return 1;
				}
			gettimeofday(&tv_end, NULL);

			usecs_start = tv_start.tv_sec * 1e6 + tv_start.tv_usec;
			usecs_end = tv_end.tv_sec * 1e6 + tv_end.tv_usec;

			usecs_end = usecs_end - usecs_start;
			printf("Send bandwidth: %10.3g MB/s\n",
			    (double)(loops * size)/ (double)usecs_end);

			gettimeofday(&tv_start, NULL);
			for (i = 0; i < loops; i++) {
				if (VDI_FAILED(vdi_async_recv(cdidev, 1, bigbuf, size, 1,
					NULL, &hnds[i]))) {
					printf("recv failed\n");
					return 1;
				}
			}
			for (i = 0; i < loops; i++)
				if (VDI_FAILED(vdi_async_wait(cdidev, hnds[i]))) {
					printf("can't wait for recv %d\n", i);
					return 1;
				}
			gettimeofday(&tv_end, NULL);

			usecs_start = tv_start.tv_sec * 1e6 + tv_start.tv_usec;
			usecs_end = tv_end.tv_sec * 1e6 + tv_end.tv_usec;

			usecs_end = usecs_end - usecs_start;
			printf("Recv bandwidth: %10.3g MB/s\n",
			    ((double)(loops * size)/ (double)usecs_end));
			sleep(1);
		} else {
			vdi_recv(cdidev, 0, bigbuf, size, 1, NULL);
			for (i = 0; i < loops; i++) {
				if (VDI_FAILED(vdi_async_recv(cdidev, 0, bigbuf, size, 1,
					NULL, &hnds[i]))) {
					printf("recv failed\n");
					return 1;
				}
			}
			for (i = 0; i < loops; i++)
				if (VDI_FAILED(vdi_async_wait(cdidev, hnds[i]))) {
					printf("failed to async wait\n");
					return 1;
				}
			for (i = 0; i < loops; i++) {
				if (VDI_FAILED(vdi_async_send(cdidev, 0, bigbuf, size, 1, &hnds[i]))) {
					printf("can't send\n");
					return 1;
				}
			}
			for (i = 0; i < loops; i++)
				if (VDI_FAILED(vdi_async_wait(cdidev, hnds[i]))) {
					printf("failed to async wait\n");
					return 1;
				}
			sleep(1);
		}
		free(bigbuf);
	} else if (strcmp(av[1], "shuf") == 0) {
		void *hnd;

		/* shuffle test */
		bigbuf = malloc(size);
		if (bigbuf == NULL) {
			printf("error: alloc\n");
			return 1;
		}
		for (i = 0; i < loops; i++) {
			if (VDI_FAILED(vdi_async_send(cdidev, (myrank + 1) % np,
				bigbuf, size, 1, &hnd))) {
				printf("can't send\n");
				return 1;
			}
			if (VDI_FAILED(vdi_recv(cdidev, MODDECR(myrank, np), bigbuf,
				size, 1, NULL))) {
				printf("can't recv\n");
				return 1;
			}
			if (VDI_FAILED(vdi_async_wait(cdidev, hnd))) {
				printf("failed to async wait\n");
				return 1;
			}
		}
		free(bigbuf);
	} else if (strcmp(av[1], "tag") == 0) {
		void *hnd;

		bigbuf = malloc(size);
		if (bigbuf == NULL) {
			printf("error: alloc\n");
			return 1;
		}
		for (i = 0; i < loops; i++) {
			if (myrank == 0) {
				if (VDI_FAILED(vdi_async_send(cdidev, 1, bigbuf, size, 1,
					&hnd))) {
					printf("can't send\n");
					return 1;
				}
				if (VDI_FAILED(vdi_send(cdidev, 1, bigbuf, size, 2)
				    )) {
					printf("can't send\n");
					return 1;
				}
				if (VDI_FAILED(vdi_async_wait(cdidev, hnd))) {
					printf("failed to async wait\n");
					return 1;
				}
			} else {
				if (VDI_FAILED(vdi_recv(cdidev, 0, bigbuf, size, 2, NULL)
				    )) {
					printf("can't recv\n");
					return 1;
				}
				if (VDI_FAILED(vdi_recv(cdidev, 0, bigbuf, size, 1, NULL)
				    )) {
					printf("can't recv\n");
					return 1;
				}
			}
		}
		sleep(1);
		free(bigbuf);
	} else if (strcmp(av[1], "comm") == 0) {

		bigbuf = malloc(size);
		if (bigbuf == NULL) {
			printf("alloc failed\n");
			return 1;
		}

		for (i = 0; i < loops; i++) {
			if (myrank == 0) {
				if (VDI_FAILED(vdi_send(cdidev, 1, bigbuf, size, 1))) {
					printf("can't send\n");
					return 1;
				}
			} else {
				if (VDI_FAILED(vdi_recv(cdidev, -1, bigbuf, size, 1, NULL)
				    )) {
					printf("can't recv\n");
					return 1;
				}
			}
		}

		sleep(1);
		free(bigbuf);
	} else {
		fprintf(stderr, "Error command '%s' not supported\n",
		    av[1]);
		return 1;
	}

	mpd_uninit();
	
	/****** start shutdown ****/
	if (VDI_FAILED(vdi_uninit(cdidev)))
		return 1;

	vdi_destroy(cdidev);

	return 0;
}

/*
 * QP/LID exchange code.
 */

#ifndef MAXHOSTNAMELEN
#define MAXHOSTNAMELEN 64
#endif

struct mpd_serv {
	char hname[MAXHOSTNAMELEN];
	struct sockaddr_in sin;
	int sock;
};

struct mpd_conn {
	struct sockaddr_in sin;
	int sock;
};

struct mpd_args {
	char server[MAXHOSTNAMELEN];
	int port;

	int np, myrank;
};

/* XXX: abstract me please... */
struct mpd_client_comminfo {
	int32_t		qp;
};

struct mpd_client_info {
	int32_t		port;
	int32_t		comm;
	int16_t		lid;
	struct mpd_client_comminfo	comminfo[];
};

struct mpd_server_comminfo {
	int32_t		qp;
	int16_t		lid;
};

struct mpd_serv mpdserv;
struct mpd_conn mpdconn;

struct sockaddr_in *addrs;

struct mpd_args mpdargs;

static int	mpd_enable_communication(struct mpd_args *mpdargs,
    struct vdi_comm_setattr *cin, struct vdi_comm_createattr *commattrs);

int
mpd_barrier(void)
{
	static int32_t barr_epoch;

	if (mpdargs.myrank == 0) {
		int ngot = 0;
		int sock, i;
		int32_t buf;

		if (addrs == NULL) {
			printf("Must have initialized addresses first!\n");
			return 1;
		}

		while (ngot < (mpdargs.np - 1)) {
			
			if (recvfrom(mpdserv.sock, &buf, sizeof(buf), 0,
				NULL, NULL) == -1) {
				printf("failed in reading barrier\n");
				return 1;
			}

			if (buf != barr_epoch)
				printf("Got invalid barrier epoch (want: %d, got: %d)!\n", barr_epoch, buf);

			ngot++;
		}

		sock = socket(AF_INET, SOCK_DGRAM, 0);
		if (sock == -1) {
			perror("socket");
			return 1;
		}

		barr_epoch++;

		for (i = 0; i < mpdargs.np; i++) {
			if (i == 0)
				continue;

			if (sendto(sock, &barr_epoch, sizeof(barr_epoch), 0,
			    (struct sockaddr *)&addrs[i], sizeof(addrs[i]))
			    == -1) {
				perror("sendto");
				return 1;
			}
		}
	} else {
		int32_t new_epoch;

		/* send my barrier epoch */
		if (write(mpdconn.sock, &barr_epoch, sizeof(barr_epoch))
		    != sizeof(barr_epoch)) {
			printf("Failed to send epoch barrier\n");
			return 1;
		}

		/* wait to hear back... */
		if (recvfrom(mpdserv.sock, &new_epoch, sizeof(new_epoch),
			0, NULL, NULL) == -1) {
			printf("failed to read epoch barrier\n");
			return 1;
		}

		if (new_epoch != (barr_epoch + 1))
			printf("Rank zero sent me a bogus barrier epoch (got: %d want: %d)\n",
			    new_epoch, barr_epoch + 1);
		barr_epoch = new_epoch;
	}

	return 0;		
}

static int
mpd_create_server(struct mpd_serv *serv, int *port)
{
	struct sockaddr_in sin;
	int socklen;

	memset(serv, 0, sizeof(struct mpd_serv));

	if (gethostname(serv->hname, sizeof(serv->hname)) == -1) {
		printf("gethostname failure\n");
		return 1;
	}

	serv->sock = socket(PF_INET, SOCK_DGRAM, 0);
	if (serv->sock == -1) {
		perror("socket");
		return 1;
	}

	serv->sin.sin_family = AF_INET;
	serv->sin.sin_addr.s_addr = htonl(INADDR_ANY);
	serv->sin.sin_port = 0;

	if (bind(serv->sock, (struct sockaddr *)&serv->sin, sizeof(serv->sin))
	    == -1) {
		perror("bind");
		return 1;
	}

	socklen = sizeof(sin);
	if (getsockname(serv->sock, (struct sockaddr *)&sin, &socklen) == -1) {
		perror("getsockname");
		return 1;
	}

	*port = ntohs(sin.sin_port);

	return 0;
}

static int
mpd_connect_to_server(const char *servname, int port, struct mpd_conn *conn)
{
	char servip[16];
	struct hostent *hent;

	memset(conn, 0, sizeof(struct mpd_conn));

#if 1
	hent = gethostbyname(servname);
	if (hent == NULL) {
		printf("gethostbyname failed\n");
		return 1;
	}

	memcpy(&conn->sin.sin_addr.s_addr, hent->h_addr_list[0],
	    hent->h_length);
#else
	conn->sin.sin_addr.s_addr = inet_addr(servname);
#endif
	
	conn->sin.sin_family = AF_INET;
	conn->sin.sin_port = htons(port);

	conn->sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (conn->sock == -1) {
		printf("socket: %s\n", strerror(errno));
		return 1;
	}

	if (connect(conn->sock, (struct sockaddr *)&conn->sin,
	    sizeof(conn->sin)) == -1) {
		printf("connect: %s\n", strerror(errno));
		return 1;
	}

	return 0;
}

/* XXX: our args must be first! */
static void
mpd_parse_args(int *ac, char ***av, struct mpd_args *args)
{
	char **t;
	int i, j;
	int newac, nargs;
	char *env;

	newac = *ac;

	for (t = *av; t[0] != NULL;) {
		nargs = 0;
		if (strcmp(t[0], "-server") == 0) {
			snprintf(args->server, sizeof(args->server),
			    "%s", t[1]);
			nargs = 2;
		} else if (strcmp(t[0], "-port") == 0) {
			args->port = atoi(t[1]);
			nargs = 2;
		} else if (strcmp(t[0], "-np") == 0) {
			args->np = atoi(t[1]);
			nargs = 2;
		} else if (strcmp(t[0], "-rank") == 0) {
			args->myrank = atoi(t[1]);
			nargs = 2;
		} else {
			t++;
			continue;
		}

		for (j = 0; j < nargs; j++)
			t[j] = NULL;
		newac -= nargs;
		t += nargs;
	}

	for (i = 0, j = 0, t = *av; i < *ac; i++)
		if (t[i] != NULL)
			t[j++] = t[i];

	(*av)[newac] = NULL;
	*ac = newac;

	/* We might have environment variables... */
	env = getenv("CDI_PORT");
	if (env != NULL)
		args->port = atoi(env);

	env = getenv("CDI_SERVER");
	if (env != NULL)
		snprintf(args->server, sizeof(args->server),
		    "%s", env);

	env = getenv("CDI_RANK");
	if (env != NULL)
		args->myrank = atoi(env);

	env = getenv("CDI_NP");
	if (env != NULL)
		args->np = atoi(env);
}

int
mpd_init(int *ac, char ***av, int *np, int *rank)
{
	struct vdi_comm_createattr *commattrs;
	struct vdi_comm_setattr *cinfo;
	struct rlimit res;

	/* turn on core dumping... */
	res.rlim_cur = 10000000;
	res.rlim_max = 10000000;

	if (setrlimit(RLIMIT_CORE, &res) == -1) {
		printf("ERROR: Can't set rlimit_core\n");
		return 1;
	}


	/* first parse our arguments */
	mpd_parse_args(ac, av, &mpdargs);

	*np = mpdargs.np;
	*rank = mpdargs.myrank;

	if (VDI_FAILED(vdi_create(&cdidev))) {
		printf("failed to create vdi dev\n");
		return 1;
	}

	if (VDI_FAILED(vdi_init(cdidev))) {
		printf("failed to initialize device\n");
		return 1;
	}

	if (VDI_FAILED(vdi_create_comms(cdidev, mpdargs.np, mpdargs.myrank,
		&commattrs))) {
		printf("failed to create comms\n");
		return 1;
	}

	cinfo = (struct vdi_comm_setattr *)
	    malloc(sizeof(struct vdi_comm_setattr) * mpdargs.np);
	
	if (mpd_enable_communication(&mpdargs, cinfo, commattrs) != 0) {
		printf("failed to enable communication\n");
		return 1;
	}

	/* set the comm info and enable comms */
	if (VDI_FAILED(vdi_set_comms_info(cdidev, cinfo))) {
		printf("failed to set comm info\n");
		return 1;
	}

	if (VDI_FAILED(vdi_enable_comms(cdidev))) {
		printf("failed to enable comms\n");
		return 1;
	}

	/* barrier here */
	mpd_barrier();

	return 0;
}

/* Shutdown sockets */
int
mpd_uninit(void)
{

	close(mpdserv.sock);
	close(mpdconn.sock);

	return 0;
}


static int
mpd_enable_communication(struct mpd_args *mpdargs,
    struct vdi_comm_setattr *cinfo, struct vdi_comm_createattr *commattrs)
{
	struct mpd_server_comminfo *servercomms;
	struct mpd_client_info *pak;
	int i, j, port;
	int sock;
	char *buf;
	size_t buflen;
	struct sockaddr_in from;
	socklen_t fromlen;

	if (mpdargs->myrank == 0) {
		long *lids;
		long **qps;

		/*
		 * We are the rank zero node...this means we have to
		 * act the server for QP/LID collection.
		 */
		
		if (mpd_create_server(&mpdserv, &port) != 0) {
			printf("failed to create mpd server\n");
			return 1;
		}

		printf("Server port: %d cdi_listen_port\n", port);
		fflush(stdout);

		lids = (long *)malloc(sizeof(long) * mpdargs->np);
		if (lids == NULL) {
			printf("Allocation error\n");
			return 1;
		}

		qps = (long **)malloc(sizeof(long *) * mpdargs->np);
		if (qps == NULL) {
			printf("Allocation error\n");
			return 1;
		}

		for (i = 0; i < mpdargs->np; i++) {
			qps[i] = (long *)malloc(sizeof(long) * mpdargs->np);
			if (qps[i] == NULL) {
				printf("Allocation error\n");
				return 1;
			}
		}
		
		buflen = sizeof(struct mpd_client_info) +
		    sizeof(struct mpd_client_comminfo) * mpdargs->np;
		buf = (char *)malloc(buflen);
		if (buf == NULL) {
			printf("Allocation error\n");
			return 1;
		}

		addrs = malloc(sizeof(struct sockaddr_in) * mpdargs->np);
		if (addrs == NULL) {
			printf("Allocation error\n");
			return 1;
		}

		/* set my comm attributes */
		lids[0] = commattrs->lid;
		for (i = 0; i < mpdargs->np; i++)
			qps[0][i] = commattrs->qps[i];

		memset(addrs, 0, sizeof(struct sockaddr_in) * mpdargs->np);

		for (i = 0; i < mpdargs->np - 1; i++) {
			fromlen = sizeof(from);
			if (recvfrom(mpdserv.sock, buf, buflen, 0,
			    (struct sockaddr *)&from, &fromlen) == -1) {
				printf("failed reading message\n");
				return 1;
			}

			pak = (struct mpd_client_info *)buf;
			addrs[pak->comm].sin_family = AF_INET;
			addrs[pak->comm].sin_port = htons(pak->port);
			addrs[pak->comm].sin_addr.s_addr = from.sin_addr.s_addr;

			lids[pak->comm] = pak->lid;
			for (j = 0; j < mpdargs->np; j++) {
				if (j == pak->comm)
					continue;
				qps[pak->comm][j] =
				    pak->comminfo[j].qp;
			}
		}

		free(buf);

		buf = malloc(sizeof(struct mpd_server_comminfo) * mpdargs->np);
		if (buf == NULL) {
			printf("Allocation error\n");
			return 1;
		}

		servercomms = (struct mpd_server_comminfo *)buf;

		sock = socket(AF_INET, SOCK_DGRAM, 0);
		if (sock == -1) {
			perror("socket");
			return 1;
		}

		/* Now send out transposed matrix */
		for (i = 0; i < mpdargs->np; i++) {
			if (i == 0)
				/* that's me! */
				continue;

			for (j = 0; j < mpdargs->np; j++) {
				servercomms[j].lid = lids[j];
				servercomms[j].qp = qps[j][i];
			}

			if (sendto(sock, buf,
			    sizeof(struct mpd_server_comminfo) * mpdargs->np,
			    0, (struct sockaddr *)&addrs[i],
			    sizeof(addrs[i])) == -1) {
				perror("sendto");
				return 1;
			}
		}

		/* set my comm info */
		for (i = 0; i < mpdargs->np; i++) {
			cinfo[i].lid = lids[i];
			cinfo[i].qp_num = qps[i][0];
		}
		free(buf);
	} else {
		/* Not rank zero! */

		if (mpd_connect_to_server(mpdargs->server, mpdargs->port,
			&mpdconn) != 0) {
			printf("can't connect to server\n");
			return 1;
		}

		if (mpd_create_server(&mpdserv, &port) != 0) {
			printf("can't create server\n");
			return 1;
		}

		buflen = sizeof(struct mpd_client_info) +
		    sizeof(struct mpd_client_comminfo) * mpdargs->np;
		buf = malloc(buflen);
		if (buf == NULL) {
			printf("Allocation error\n");
			return 1;
		}

		pak = (struct mpd_client_info *)buf;
		pak->port = port;
		pak->comm = mpdargs->myrank;
		pak->lid = commattrs->lid;
		for (i = 0; i < mpdargs->np; i++) {
			if (i == mpdargs->myrank)
				continue;

			pak->comminfo[i].qp = commattrs->qps[i];
		}

		if (write(mpdconn.sock, buf, buflen) != buflen) {
			printf("Failed to send %d buflen bytes\n",
			    buflen);
			fflush(stdout);
			return 1;
		}

		free(buf);

		/* now retrieve the qp/lid's from the master */
		buflen = sizeof(struct mpd_server_comminfo) * mpdargs->np;
		buf = malloc(buflen);
		if (buf == NULL) {
			printf("Allocation failed\n");
			return 1;
		}

		servercomms = (struct mpd_server_comminfo *)buf;

		if (recvfrom(mpdserv.sock, buf, buflen, 0,
			NULL, NULL) == -1) {
			printf("failed to read message\n");
			return 1;
		}

		for (i = 0; i < mpdargs->np; i++) {
			cinfo[i].qp_num = servercomms[i].qp;
			cinfo[i].lid = servercomms[i].lid;
		}

		free(buf);
	}

	return 0;
}
