/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: thrpool_check.c 3884 2005-07-19 16:11:00Z mheffner $
 */

#include <ctypes.h>
__RCSID("$Id");

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>

//#define NOCHECK

#ifndef NOCHECK
#include <check.h>
#endif

#include "uck_thrpool.h"
#include "uck_sck_utils.h"

#ifdef NOCHECK
#define fail_unless(a, fmt, args...) 		\
do {						\
	if (!(a)) {				\
		fprintf(stderr, fmt , ##args);	\
		fprintf(stderr, "\n");		\
		return -1;			\
	}					\
} while (0)
#endif

static int
thrpool_check_server(int fd, struct sockaddr *sai_in, socklen_t sai_len)
{
	struct sockaddr_storage sin;
	socklen_t socklen;
	char buf[512];
	ssize_t r;

	/* check these ?? */
	fail_unless(uck_thrpool_getfd() == fd,
	    "Received fd doesn't match passed fd");

	socklen = sizeof(sin);
	uck_thrpool_getpeername((struct sockaddr *)&sin, &socklen);
	fail_unless(socklen > 0,
	    "Failed to retrieve peername");

	fail_unless(sai_len == socklen && memcmp(sai_in, &sin, socklen) == 0,
	    "Sockaddr's don't match");

	while ((r = read(fd, buf, sizeof(buf))) > 0)
		write(fd, buf, r);

	close(fd);
}

#define MAX_TEST_SOCKS	10

#ifndef NOCHECK
START_TEST(thrpool_check_dynamic)
#else
static int thrpool_check_dynamic(void)
#endif
{
	int i, s;
	uint16_t port;
	int conns[MAX_TEST_SOCKS];
	const char wrbuf[] = "HELLO THIS IS A MESSAGE";
	char rdbuf[512];
	ssize_t rd;
	uck_thrpool_t thrpool;

	s = uck_inet_tcp_skt();
	fail_unless(s != -1,
	    "Could not create socket");

	s = uck_inet_bind_listen(s, "127.0.0.1", 0, MAX_TEST_SOCKS);

	port = uck_inet_get_port(s);

	thrpool = uck_thrpool_start(s, UCK_THRPOOL_DYNAMIC, TRUE,
	    thrpool_check_server, 5, 7, MAX_TEST_SOCKS);
	fail_unless(thrpool != NULL,
	    "Failed to start thread pool");

	for (i = 0; i < MAX_TEST_SOCKS; i++) {
		conns[i] = uck_inet_tcp_skt();
		fail_unless(conns[i] != -1,
		    "Failed to create %d socket", i);

		fail_unless(uck_inet_connect(conns[i], "127.0.0.1", port) != -1,
		    "Failed to connect socket %d", i);
	}

	/* now do a write/read test */
	for (i = 0; i < MAX_TEST_SOCKS; i++) {
		fail_unless(write(conns[i], wrbuf, sizeof(wrbuf)) ==
		    sizeof(wrbuf), "Failed to write all data");
		rd = read(conns[i], rdbuf, sizeof(wrbuf));
		fail_unless(rd == sizeof(wrbuf),
		    "Only read %ud of %ud bytes", rd, sizeof(wrbuf));
		fail_unless(memcmp(rdbuf, wrbuf, sizeof(wrbuf)) == 0,
		    "Failed to compare buffers");
	}

	for (i = 0; i < MAX_TEST_SOCKS; i++)
		close(conns[i]);

	/* this should kill the server... */
	close(s);

	uck_thrpool_shutdown(thrpool);

	return 0;
}
#ifndef NOCHECK
END_TEST
#endif

#ifndef NOCHECK
START_TEST(thrpool_check_static)
#else
static int thrpool_check_static(void)
#endif
{
	int i, s;
	uint16_t port;
	int conns[MAX_TEST_SOCKS];
	const char wrbuf[] = "HELLO THIS IS A MESSAGE";
	char rdbuf[512];
	ssize_t rd;
	uck_thrpool_t thrpool;

	s = uck_inet_tcp_skt();
	fail_unless(s != -1,
	    "Could not create socket");

	s = uck_inet_bind_listen(s, "127.0.0.1", 0, MAX_TEST_SOCKS);

	port = uck_inet_get_port(s);

	thrpool = uck_thrpool_start(s, UCK_THRPOOL_STATIC, TRUE,
	    thrpool_check_server, MAX_TEST_SOCKS, -1, -1);
	fail_unless(thrpool != NULL,
	    "Failed to start thread pool");

	for (i = 0; i < MAX_TEST_SOCKS; i++) {
		conns[i] = uck_inet_tcp_skt();
		fail_unless(conns[i] != -1,
		    "Failed to create %d socket", i);

		fail_unless(uck_inet_connect(conns[i], "127.0.0.1", port) != -1,
		    "Failed to connect socket %d", i);
	}

	/* now do a write/read test */
	for (i = 0; i < MAX_TEST_SOCKS; i++) {
		fail_unless(write(conns[i], wrbuf, sizeof(wrbuf)) ==
		    sizeof(wrbuf), "Failed to write all data");
		rd = read(conns[i], rdbuf, sizeof(wrbuf));
		fail_unless(rd == sizeof(wrbuf),
		    "Only read %ud of %ud bytes", rd, sizeof(wrbuf));
		fail_unless(memcmp(rdbuf, wrbuf, sizeof(wrbuf)) == 0,
		    "Failed to compare buffers");
	}

	for (i = 0; i < MAX_TEST_SOCKS; i++)
		close(conns[i]);

	/* this should kill the server... */
	close(s);

	uck_thrpool_shutdown(thrpool);

	return 0;
}
#ifndef NOCHECK
END_TEST
#endif

#ifdef NOCHECK
int main(int ac __argunused, char **av __argunused)
{

	printf("Thread pool check dynamic...");
	if (thrpool_check_dynamic() == 0)
		printf("PASS\n");
	else
		printf("FAIL\n");

	printf("Thread pool check static...");
	if (thrpool_check_static() == 0)
		printf("PASS\n");
	else
		printf("FAIL\n");

	return 0;
}
#endif

#ifndef NOCHECK
Suite *
thrpool_suite(void)
{
	Suite *s = suite_create("Thread pool");
	TCase *tc = tcase_create("Thread pool check");

	tcase_add_test(tc, thrpool_check_dynamic);
	tcase_add_test(tc, thrpool_check_static);
	suite_add_tcase(s, tc);

	return s;
}
#endif
