/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: mpc.c 3786 2005-07-11 20:59:07Z mheffner $");

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <unistd.h>

#include <uck_ioutils.h>
#include <uck_sck_utils.h>

#include "mpc.h"

#ifndef MAXHOSTNAMELEN
#define MAXHOSTNAMELEN 64
#endif

struct mpc_client {
	struct sockaddr_storage	sin;
	socklen_t		sinlen;
	int			sock;
};

struct mpc_conn {
	int			 rank;
	int			 np;

	int			 epoch;

	int			 sock;
	struct sockaddr_in	 sin;

	char			 hname[MAXHOSTNAMELEN];
	char			 fname[PATH_MAX];

	struct mpc_client	*clients;
};

struct mpc_client_hello {
	int			 rank;
	char			 hname[MAXHOSTNAMELEN];
};

static int	mpc_startup_master(mpc_conn_t conn);
static int	mpc_startup_slave(mpc_conn_t conn, const char *server,
		    int port);

#define ADD_OFFSET(ptr, off)	(void *)((intptr_t)(ptr) + (off))
#define COPY_OFF(buf, off, src, len)					\
	memcpy(ADD_OFFSET(buf, off), src, len)

mpc_conn_t
mpc_create(int rank, int np, int *port)
{
	mpc_conn_t conn;
	FILE *file;

	conn = (mpc_conn_t)calloc(1, sizeof(*conn));
	if (conn == NULL)
		return NULL;

	conn->rank = rank;
	conn->np = np;

	conn->epoch = 0;

	conn->sock = -1;

	if (rank == 0) {
		/* Start the listening server. */
		memset(&conn->sin, 0, sizeof(conn->sin));

		if (gethostname(conn->hname, sizeof(conn->hname)) == -1) {
			free(conn);
			return NULL;
		}

		conn->sock = uck_inet_tcp_skt();
		if (conn->sock == -1) {
			free(conn);
			return NULL;
		}

		conn->sin.sin_family = AF_INET;
		conn->sin.sin_port = htons(0);
		conn->sin.sin_addr.s_addr = htonl(INADDR_ANY);

		if (uck_sck_bind(conn->sock, (SA *)&conn->sin,
		    sizeof(conn->sin)) == -1) {
			close(conn->sock);
			free(conn);
			return NULL;
		}

		if (uck_sck_listen(conn->sock, SOMAXCONN) == -1) {
			close(conn->sock);
			free(conn);
			return NULL;
		}

		*port = uck_inet_get_port(conn->sock);

		snprintf(conn->fname, sizeof(conn->fname),
		    "/var/run/mpc-%d.port", getpid());
		file = fopen(conn->fname, "w");
		if (file != NULL) {
			fprintf(file, "%d", *port);

			fclose(file);
		}
	}

	return conn;
}

int
mpc_startup(mpc_conn_t conn, const char *server, int port)
{

	if (conn->rank == 0)
		return mpc_startup_master(conn);
	else
		return mpc_startup_slave(conn, server, port);
}

void
mpc_shutdown(mpc_conn_t conn)
{
	int i;

	if (conn->rank == 0) {
		if (conn->clients != NULL) {
			for (i = 1; i < conn->np; i++) {
				if (conn->clients[i].sock != -1)
					close(conn->clients[i].sock);
			}

			free(conn->clients);
			conn->clients = NULL;
		}

		unlink(conn->fname);
	}

	if (conn->sock != -1)
		close(conn->sock);
	conn->sock = -1;
}

void
mpc_destroy(mpc_conn_t conn)
{

	free(conn);
}

static int
mpc_startup_master(mpc_conn_t conn)
{
	struct sockaddr_storage from;
	socklen_t fromlen;
	int i, sock;
	struct mpc_client_hello clhello;

	conn->clients = (struct mpc_client *)
	    calloc(1, sizeof(struct mpc_client) * conn->np);
	if (conn->clients == NULL) {
		close(conn->sock);
		return 1;
	}

	/* Initialize to all closed. */
	for (i = 0; i < conn->np; i++)
		conn->clients[i].sock = -1;

	/* Accept loop! */

	for (i = 0; i < conn->np - 1; i++) {
		fromlen = sizeof(from);

		sock = accept(conn->sock, (struct sockaddr *)&from, &fromlen);
		if (sock == -1) {
			mpc_shutdown(conn);
			return 1;
		}

		if (uck_readn(sock, &clhello, sizeof(clhello))
		    != sizeof(clhello)) {
			mpc_shutdown(conn);
			return 1;
		}

		conn->clients[clhello.rank].sock = sock;
		conn->clients[clhello.rank].sinlen = fromlen;
		memcpy(&conn->clients[clhello.rank].sin, &from, fromlen);
	}

	return 0;
}

static int
mpc_startup_slave(mpc_conn_t conn, const char *server, int port)
{
	struct mpc_client_hello clhello;

	if (gethostname(clhello.hname, sizeof(clhello.hname)) != 0)
		return -1;

	conn->sock = uck_inet_tcp_skt();
	if (conn->sock == -1)
		return -1;

	if (uck_inet_connect(conn->sock, server, port) == -1) {
		close(conn->sock);
		return -1;
	}

	clhello.rank = conn->rank;

	if (uck_writen(conn->sock, &clhello, sizeof(clhello)) !=
	    sizeof(clhello)) {
		close(conn->sock);
		return -1;
	}

	return 0;
}

int
mpc_get_rank(mpc_conn_t conn)
{

	return conn->rank;
}

int
mpc_get_np(mpc_conn_t conn)
{

	return conn->np;
}

int
mpc_scatter_all(mpc_conn_t conn, void *data, size_t len, void *collect)
{
	void *buf;
	int i;

	if (conn->rank == 0) {
		buf = malloc(len);
		if (buf == NULL)
			return -1;

		/* read from all clients */
		for (i = 1; i < conn->np; i++) {
			if (uck_readn(conn->clients[i].sock, buf, len)
			    != (ssize_t)len) {
				free(buf);
				return -1;
			}

			COPY_OFF(collect, (i * len), buf, len);
		}

		memcpy(collect, data, len);
		free(buf);

		/* write back result to all clients */
		for (i = 1; i < conn->np; i++) {
			if (uck_writen(conn->clients[i].sock, collect,
				conn->np * len) != (ssize_t)(conn->np * len))
				return -1;
		}
	} else {
		/* write to master */
		if (uck_writen(conn->sock, data, len) != (ssize_t)len)
			return -1;

		/* now read result from master */
		if (uck_readn(conn->sock, collect, conn->np * len) !=
		    (ssize_t)(conn->np * len))
			return -1;
	}

	return 0;
}

int
mpc_scatterv_all(mpc_conn_t conn, void *data, size_t len, void *collect)
{
	void *buf, *matrix;
	int i, j;

	if (conn->rank == 0) {
		matrix = malloc(len * conn->np * conn->np);
		if (matrix == NULL)
			return -1;

		/* Copy our data in. */
		memcpy(matrix, data, len * conn->np);

		/* Read in each vector from clients. */
		for (i = 1; i < conn->np; i++) {
			if (uck_readn(conn->clients[i].sock,
			    (void *)((intptr_t)matrix + (i * len * conn->np)),
			    len * conn->np) != (ssize_t)(len * conn->np)) {
				free(matrix);
				return -1;
			}
		}

		buf = malloc(len * conn->np);
		if (buf == NULL) {
			free(matrix);
			return -1;
		}

		/* Write out the tranposed matrix columns to each client. */
		for (i = 0; i < conn->np; i++) {

			/* Build column */
			for (j = 0; j < conn->np; j++) {
				COPY_OFF(buf, j * len,
				    ADD_OFFSET(matrix,
					(j * len * conn->np) + (i * len)),
				    len);
			}

			if (i == 0)
				/* simply copy to self */
				memcpy(collect, buf, len * conn->np);
			else
				if (uck_writen(conn->clients[i].sock,
					buf, len * conn->np)
				    != (ssize_t)len * conn->np) {
					free(buf);
					free(matrix);
					return -1;
				}
		}

		free(buf);
		free(matrix);

	} else {
		/* write buffer to master */
		if (uck_writen(conn->sock, data, len * conn->np)
		    != (ssize_t)len * conn->np)
			return -1;

		/* now read back our vector */
		if (uck_readn(conn->sock, collect, len * conn->np)
		    != (ssize_t)len * conn->np)
			return -1;
	}

	return 0;
}

int
mpc_barrier(mpc_conn_t conn)
{
	int epoch, i;

	if (conn->rank == 0) {
		for (i = 1; i < conn->np; i++) {
			if (uck_readn(conn->clients[i].sock, &epoch,
			    sizeof(epoch)) != (ssize_t)sizeof(epoch))
				return -1;
			if (epoch != conn->epoch)
				return -1;
		}

		conn->epoch++;
		for (i = 1; i < conn->np; i++)
			if (uck_writen(conn->clients[i].sock, &conn->epoch,
			    sizeof(conn->epoch))
			    != (ssize_t)sizeof(conn->epoch))
				return -1;
	} else {
		if (uck_writen(conn->sock, &conn->epoch, sizeof(conn->epoch))
		    != (ssize_t)sizeof(conn->epoch))
			return -1;

		if (uck_readn(conn->sock, &epoch, sizeof(epoch))
		    != sizeof(epoch))
			return -1;

		if (epoch != conn->epoch + 1)
			return -1;

		conn->epoch = epoch;
	}

	return 0;
}
