/******************************************************************************
 * File Name: uck_sck_utils.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   4/14/2005
 *
 * Description: 
 *
 ******************************************************************************
 */
#ifndef UCK_SCK_UTILS_H
#define UCK_SCK_UTILS_H

#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>

typedef struct sockaddr SA;

/*
 * Generic socket routines.
 */
int		 uck_sck_socket(int domain, int type, int protocol);
int		 uck_sck_close(int fd);
int		 uck_sck_bind(int s, SA *my_addr, socklen_t addrlen);
int		 uck_sck_listen(int s, int backlog);
int		 uck_sck_select(int s, int seconds);
int		 uck_sck_accept(int s);
int		 uck_sck_connect(int s, const SA *serv_addr,
		    socklen_t addrlen);
int		 uck_sck_set_async(int s);
int		 uck_sck_set_reuse(int s);
char		*uck_sck_gethostname(const SA *sa, socklen_t salen, int flags);

/*
 * AF_INET specific functions.
 */
const char	*uck_inet_ntoa(struct sockaddr_in *addr);
int		 uck_inet_getsockname(int s, struct sockaddr_in *addr);
uint16_t	 uck_inet_get_port(int s);
const char	*uck_inet_straddr(int s);
const char	*uck_inet_straddr_dup(int s);

int		 uck_inet_bind(int s, const char *ip, uint16_t port);
int		 uck_inet_connect(int s, const char *host, uint16_t port);
int		 uck_inet_bind_listen(int s, const char* ip, uint16_t port,
		    int backlog);
int		 uck_inet_bind_listen_async(int s, const char *ip,
		    uint16_t port, int backlog);

/*
 * AF_LOCAL specific functions.
 */
int		 uck_local_bind(int s, const char *path);
int		 uck_local_bind_listen(int s, const char *path, int backlog);
int		 uck_local_connect(int s, const char *path);

/*
 * Inline socket setups.
 */
static inline int
uck_inet_tcp_skt(void)
{

	return uck_sck_socket(AF_INET, SOCK_STREAM, 0);
}

static inline int
uck_inet_udp_skt(void)
{

	return uck_sck_socket(AF_INET, SOCK_DGRAM, 0);
}

static inline int
uck_local_tcp_skt(void)
{

	return uck_sck_socket(AF_LOCAL, SOCK_STREAM, 0);
}

static inline int
uck_local_udp_skt(void)
{

	return uck_sck_socket(AF_LOCAL, SOCK_DGRAM, 0);
}

#endif /* UCK_SCK_UTILS_H */
