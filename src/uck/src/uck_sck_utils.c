/******************************************************************************
 * File Name: uck_sck_utils.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   4/14/2005
 * Modified:  $Id: uck_sck_utils.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: For a detailed module description refer to uck_sck_utils.h
 * 
 ******************************************************************************
 */
#include <ctypes.h>
__RCSID("$Id: uck_sck_utils.c 4087 2005-08-02 20:34:51Z njones $");

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <netinet/in.h>
#include <sys/un.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <unistd.h>
#include <fcntl.h>

#include <uck_sck_utils.h>
#include <uck_config.h>
#include <uck_assert.h>

/*
 * Error handling can be conditionally compiled to
 * something other than this, or as an alternative
 * we could create a runtime mutatable error reaction
 */
#ifdef DEJAVU
#define UCK_SCK_ERR(str)\
	do{\
		perror(str);\
		assert(0);\
		exit(1);\
	}while(0)
#elif defined(DEBUG)
#define UCK_SCK_ERR(str)\
	do{\
		perror(str);\
	}while(0)
#else
#define UCK_SCK_ERR(str)	EMPTY_MACRO
#endif

/*
 * static buffer used to mimic inet_ntoa() functionality without
 * using deprecated libc calls
 */
static char uck_inet_ntop_buf[INET_ADDRSTRLEN];

uint16_t
uck_inet_get_port(int s)
{
	socklen_t sz;
	struct sockaddr_in addr;
	int err;

	sz = sizeof(addr);

	if(0 > (err = getsockname(s, (SA *) &addr, &sz))){
		UCK_SCK_ERR("getsockname failed");
		return err;
	}

	return ntohs(addr.sin_port);
}

/*
 * mimic inet_ntoa() functionality without
 * using deprecated libc calls
 */
const char *
uck_inet_ntoa(struct sockaddr_in *addr)
{

	return inet_ntop(AF_INET, &addr->sin_addr, uck_inet_ntop_buf,
	    INET_ADDRSTRLEN);
}

int
uck_inet_getsockname(int s, struct sockaddr_in *addr)
{
	int err;
	socklen_t sz;

	sz = sizeof(*addr);

	if(0 > (err = getsockname(s, (SA *)addr, &sz))){
		UCK_SCK_ERR("getsockname failed");
		return err;
	}

	return s;
}

int
uck_sck_set_reuse(int s)
{
	int on = 1;

	if (setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) == -1) {
		UCK_SCK_ERR("setsockopt failed");
		return -1;
	}

	return 0;
}

const char *
uck_inet_straddr(int s)
{
	struct sockaddr_in addr;

	if(0 > uck_inet_getsockname(s, &addr))
		return NULL;

	return uck_inet_ntoa(&addr);
}

/*
 * Returns the string version of the AF_INET address in an allocated buffer
 * that must be freed by the caller
 */
const char *
uck_inet_straddr_dup(int s)
{

	return strdup(uck_inet_straddr(s));
}


/*
 * wrapper to socket(2)
 */
int
uck_sck_socket(int domain, int type, int protocol)
{
	int err;

	if( 0 > (err = socket(domain, type, protocol))){
		UCK_SCK_ERR("socket error");
	}

	return err;
}

/*
 * wrapper to bind(2)
 */
int
uck_sck_bind(int s, SA *my_addr, socklen_t addrlen)
{
	int err;

	if( 0 > (err = bind(s, my_addr, addrlen))){
		UCK_SCK_ERR("bind error");
	} else
		err = s;

	return err;
}

/*
 * wrapper to inet bind
 */
int
uck_inet_bind(int s, const char *ip, uint16_t port)
{
	struct sockaddr_in serv_addr;

	memset(&serv_addr, 0x00, sizeof(serv_addr));

	serv_addr.sin_family = AF_INET;
	serv_addr.sin_port = htons(port);

	if(ip){
		if(!inet_pton(AF_INET, ip, &serv_addr.sin_addr)){
			UCK_SCK_ERR("Invalid IP address");
			return -1;
		}
	} else
		serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);

	return uck_sck_bind(s, (SA *) &serv_addr, sizeof(serv_addr));
}

/*
 * wrapper to local bind
 */
int
uck_local_bind(int s, const char *path)
{
	struct sockaddr_un serv_addr;

	memset(&serv_addr, 0x00, sizeof(serv_addr));

	serv_addr.sun_family = AF_LOCAL;
	strcpy(serv_addr.sun_path, path);

	return uck_sck_bind(s, (SA *) &serv_addr, sizeof(serv_addr));
}

/*
 * wrapper to connect(2)
 */
int
uck_sck_connect(int s, const SA *serv_addr, socklen_t addrlen)
{

	return connect(s, serv_addr, addrlen);
}

/*
 * wrapper to inet connect
 */

int
uck_inet_connect(int s, const char *hname, uint16_t port)
{
	struct sockaddr_in dest_addr;
	struct hostent *h_ent;

	memset(&dest_addr, 0x00, sizeof(dest_addr));

	dest_addr.sin_family = AF_INET;
	dest_addr.sin_port = htons(port);

	if(!(h_ent = gethostbyname2(hname, AF_INET))){
		UCK_SCK_ERR("Invalid IP address");
		return -1;
	}

	/* XXX: Multiple addresses would require cycling through */
	memcpy(&dest_addr.sin_addr.s_addr, h_ent->h_addr, h_ent->h_length);

	return uck_sck_connect(s, (SA *) &dest_addr, sizeof(dest_addr));
}

/*
 * wrapper to local connect
 */

int
uck_local_connect(int s, const char *path)
{
	struct sockaddr_un dest_addr;

	memset(&dest_addr, 0x00, sizeof(dest_addr));

	dest_addr.sun_family = AF_LOCAL;
	strcpy(dest_addr.sun_path, path);

	return uck_sck_connect(s, (SA *) &dest_addr, sizeof(dest_addr));
}

/*
 * wrapper to listen(2)
 */
int
uck_sck_listen(int s, int backlog)
{
	int err;

	if(0 > (err = listen(s, backlog))){
		UCK_SCK_ERR("listen error");
	} else
		err = s;

	return err;
}

/*
 * wrapper to set a socket up for asynchronous I/O
 */
int
uck_sck_set_async(int fd)
{
	int err;
	long flags;
	char *str_err;

	/* set the owner of the socket for signal driven I/O */
	if(0 > (err = fcntl(fd, F_SETOWN, getpid()))){
		str_err = "F_SETOWN failed";
		goto SCK_ERR;
	}

	/* 
	 * turn on signal driven I/O for the socket 
	 * and make the socket non-blocking so we can "poll" it 
	 */
	if(0 > (flags = fcntl(fd, F_GETFL))){
		err = flags;
		str_err = "F_GETFL failed";
		goto SCK_ERR;
	}


	if(0 > (err = fcntl(fd, F_SETFL, flags|O_NONBLOCK|O_ASYNC))){
		str_err = "F_SETFL failed";
		goto SCK_ERR;
	}

	return fd;

SCK_ERR:
	UCK_SCK_ERR(str_err);
	return err;
}

int uck_sck_select(int s, int seconds)
{
	fd_set r;
	fd_set e;
	struct timeval tv;

	tv.tv_sec  = seconds;
	tv.tv_usec = 0;

	FD_ZERO(&r);
	FD_ZERO(&e);
	FD_SET(s, &r);
	FD_SET(s, &e);

	return select(s+1, &r, NULL, &e, &tv);
}

int uck_sck_accept(int s)
{
	struct sockaddr_storage sin;
	socklen_t sinlen;

	sinlen = sizeof(sin);
	return accept(s, (SA *)&sin, &sinlen);
}

/*
 * wrapper to bind and listen an inet socket in synchronous mode
 */
int
uck_inet_bind_listen(int s, const char *ip, uint16_t port, int backlog)
{
	int err;

	if(0 > (err = uck_inet_bind(s, ip, port)))
		return err;

	return uck_sck_listen(s, backlog);
}

/*
 * wrapper to bind and listen an inet socket in asynchronous mode
 */
int
uck_inet_bind_listen_async(int s, const char *ip, uint16_t port, int backlog)
{
	int err;

	if(0 > (err = uck_inet_bind(s, ip, port)))
		return err;

	if(0 > (err = uck_sck_set_async(s)))
		return err;

	return uck_sck_listen(s, backlog);
}

/*
 * wrapper to bind and listen a local socket in synchronous mode
 */
int
uck_local_bind_listen(int s, const char *path, int backlog)
{
	int err;

	if(0 > (err = uck_local_bind(s, path)))
		return err;

	return uck_sck_listen(s, backlog);
}

/*
 * wrapper to close(2)
 */
int
uck_sck_close(int fd)
{
	int err;

	if(0 > (err = close(fd))){
		UCK_SCK_ERR("close error");
	}

	return err;
}

char *
uck_sck_gethostname(const SA *sa, socklen_t salen, int flags)
{
	char   buf[NI_MAXHOST];
	size_t buflen;
	int    n;

	buflen = sizeof(buf);
	memset(buf, 0x00, sizeof(buf));

	memset(buf, 0, sizeof(buf));
	if ((n = getnameinfo(sa, salen, buf, buflen, NULL, 0, flags)) != 0) {
		fprintf(stderr, "getnameinfo() -- %s\n", gai_strerror(n));
		return NULL;
	}

	return strdup(buf);
}
