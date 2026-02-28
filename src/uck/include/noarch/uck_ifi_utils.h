/******************************************************************************
 * File Name: uck_ifi_utils.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   4/18/2005
 *
 * Description: This is a set of utilities to query interface information
 * from the system. It is based heavily off of [Stevens, UNP] pgs 471-480
 *
 ******************************************************************************
 */
#ifndef UCK_IFI_UTILS_H
#define UCK_IFI_UTILS_H
#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <net/if.h>
#include <linklist.h>

#define IFI_HADDR 8 /* allow for 64-bit EUI in future */

#define IFI_ALIAS 1

struct uck_ifi{
	char ifi_name[IFNAMSIZ];	/* null terminated interface name */
	short ifi_index;		/* interface index		  */
	short ifi_mtu;			/* interface mtu		  */
	uint8_t  ifi_haddr[IFI_HADDR];	/* hardware address */
	uint16_t ifi_hlen;		/* # bytes in hardware address: 0/6/8 */
	int16_t ifi_flags;		/* IFF_xxx constants from <net/if.h> */
	int16_t ifi_myflags;		/* our own IFI_xxx flags */
	struct sockaddr  *ifi_addr;	/* primary address */
	struct sockaddr  *ifi_brdaddr;	/* broadcast address */
	struct sockaddr  *ifi_dstaddr;	/* destination address */
	struct ifi_info  *ifi_next;	/* next of these structures */
};
typedef struct uck_ifi* uck_ifi_t;

typedef uck_linklist_t uck_ifi_list_t;
typedef uck_linklist_iter_t uck_ifi_iter_t;

static inline uck_ifi_iter_t
uck_ifi_iter(uck_ifi_list_t list)
{
	return uck_ll_iter_head(list);
}

static inline uck_ifi_iter_t
uck_ifi_iter_next(uck_ifi_iter_t ti)
{
	return uck_ll_iter_next(ti);
}

static inline uck_ifi_t
uck_ifi_iter_data(uck_ifi_iter_t ti)
{
	return (uck_ifi_t) uck_ll_iter_data(ti);
}

/* return a list of all interfaces in a given family
 * with or without aliases
 */
uck_ifi_list_t
uck_ifi_get_list(int, int);

/* free the memory that was allocated in creating the list of interfaces */
void
uck_ifi_free_list(uck_ifi_list_t);

int
uck_ifi_inet_name(const char*, const char*, struct sockaddr_in*);

#endif /* UCK_IFI_UTILS_H */
