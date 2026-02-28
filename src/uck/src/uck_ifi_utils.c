/******************************************************************************
 * File Name: uck_ifi_utils.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   4/18/2005
 * Modified:  $Id: uck_ifi_utils.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: For a detailed module description refer to uck_ifi_utils.h
 * 
 ******************************************************************************
 */
#include <uck_ifi_utils.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>

#ifdef __APPLE__
#include <net/if_dl.h>
#endif

#include <ctypes.h>
__RCSID("$Id: uck_ifi_utils.c 4087 2005-08-02 20:34:51Z njones $");

#include <uck_sck_utils.h>

#include <logger.h>


static void
uck_ifi_get_ifconf(int s, struct ifconf *ifc)
{

	int len, lastlen;

	lastlen = 0;
	len = 100 * sizeof(struct ifreq);       /* initial buffer size guess */

	/* Not all implmentations return an error if the buffer is too
	 * small, they merely truncate the data and return success.
	 * We need to loop on calls to icotl with a larger and
	 * larger buffer until its definitely the right size
	 */
	for ( ; ; ) {
		ifc->ifc_buf = malloc(len);

#ifdef DEJAVU
		/* ioctl cannot be passed write-protected memory */
		memset(ifc->ifc_buf, 0x00, len);
#endif

		ifc->ifc_len = len;
		if (ioctl(s, SIOCGIFCONF, ifc) < 0) {
			if (errno != EINVAL || lastlen != 0){
				perror("ioctl error");
				exit(1);
			}
		} else {
			if (ifc->ifc_len == lastlen)
				break;       /* success, len has not changed */
			lastlen = ifc->ifc_len;
		}
		len += 10 * sizeof(struct ifreq);       /* increment */
		free(ifc->ifc_buf);
	}
}

static int
uck_ifi_ifr_len(struct ifreq *ifr)
{
	int len;

//#ifdef HAVE_SOCKADDR_SA_LEN
#ifdef __APPLE__
	len = uck_max(sizeof(SA), ifr->ifr_addr.sa_len);
#else
	switch(ifr->ifr_addr.sa_family){
#ifdef  IPV6
		case AF_INET6:
			len = sizeof(struct sockaddr_in6);
			break;
#endif
		case AF_INET:
		default:
			len = sizeof(struct sockaddr);
			break;
	}
#endif  /* HAVE_SOCKADDR_SA_LEN */

	vlprintf(LCOMM, "ifr.sa_len:%d len:%d \n", ifr->ifr_addr.sa_len, len);
	return len;
}

static void
uck_ifi_cpy_addr(uck_ifi_t ifi, struct ifreq* ifr, struct ifreq* ifrcopy, int s)
{
	struct sockaddr_in      *sinptr;
	struct sockaddr_in6     *sin6ptr;

	switch (ifr->ifr_addr.sa_family) {
		case AF_INET:
			sinptr = (struct sockaddr_in *) &ifr->ifr_addr;
			ifi->ifi_addr = malloc(sizeof(*sinptr));
			memset(ifi->ifi_addr, 0x00, sizeof(*sinptr));
			memcpy(ifi->ifi_addr, sinptr, sizeof(*sinptr));

#ifdef  SIOCGIFBRDADDR  
			if (ifi->ifi_flags & IFF_BROADCAST) {
				SYS_ASSERT(ioctl(s, SIOCGIFBRDADDR, ifrcopy));
				sinptr = (struct sockaddr_in *)
					&ifrcopy->ifr_broadaddr;
				ifi->ifi_brdaddr = malloc(sizeof(*sinptr));
				memset(ifi->ifi_brdaddr, 0x00, sizeof(*sinptr));
				memcpy(ifi->ifi_brdaddr, sinptr,
						sizeof(*sinptr));
			}
#endif

#ifdef  SIOCGIFDSTADDR  
			if (ifi->ifi_flags & IFF_POINTOPOINT) {
				SYS_ASSERT(ioctl(s, SIOCGIFDSTADDR, ifrcopy));
				sinptr = (struct sockaddr_in *)
					&ifrcopy->ifr_dstaddr;
				ifi->ifi_dstaddr = malloc(sizeof(*sinptr));
				memset(ifi->ifi_dstaddr, 0x00, sizeof(*sinptr));
				memcpy(ifi->ifi_dstaddr, sinptr,
						sizeof(*sinptr));
			}
#endif
			break;

		case AF_INET6:
			sin6ptr = (struct sockaddr_in6 *) &ifr->ifr_addr;
			ifi->ifi_addr = malloc(sizeof(*sin6ptr));
			memcpy(ifi->ifi_addr, sin6ptr, sizeof(*sin6ptr));

#ifdef  SIOCGIFDSTADDR
			if (ifi->ifi_flags & IFF_POINTOPOINT) {
				SYS_ASSERT(ioctl(s, SIOCGIFDSTADDR, ifrcopy));
				sin6ptr = (struct sockaddr_in6 *)
					&ifrcopy->ifr_dstaddr;
				ifi->ifi_dstaddr = malloc(sizeof(*sin6ptr));
				memset(ifi->ifi_dstaddr, 0x00, sizeof(*sin6ptr));
				memcpy(ifi->ifi_dstaddr, sin6ptr,
						sizeof(*sin6ptr));
			}
#endif
			break;

		default:
			assert(0);
			break;
		}
}

uck_ifi_list_t
uck_ifi_get_list(int family, int doaliases)
{
	uck_ifi_t ifi;
	uck_ifi_list_t ifi_list;
	int sockfd, flags, myflags, idx = 0, hlen = 0;
	char *ptr, lastname[IFNAMSIZ], *cptr, *haddr, *sdlname;
	struct ifconf           ifc;
	struct ifreq            *ifr, ifrcopy;

	sockfd = uck_inet_udp_skt();

	/* query the system ifc data */
	uck_ifi_get_ifconf(sockfd, &ifc);

	lastname[0] = '\0';
	sdlname = NULL;

	ifi_list = uck_ll_create();

	/* loop through all ifreq structures */
	for(ptr = ifc.ifc_buf; ptr < ifc.ifc_buf + ifc.ifc_len; /* IN_LOOP */){
		ifr = (struct ifreq *) ptr;

		/* get the length and increment for next iteration */
		ptr += sizeof(ifr->ifr_name) + uck_ifi_ifr_len(ifr);
		vlprintf(LCOMM, "\n");
		vlprintf(LCOMM, "This ifc is %s\n", ifr->ifr_name);

//#ifdef HAVE_SOCKADDR_DL_STRUCT
#ifdef __APPLE__
		/* assumes that AF_LINK precedes AF_INET or AF_INET6 */
		if (AF_LINK == ifr->ifr_addr.sa_family) {
			vlprintf(LCOMM, "This is an AF_LINK ifr\n");
			struct sockaddr_dl *sdl =
				(struct sockaddr_dl *)&ifr->ifr_addr;
			sdlname = ifr->ifr_name;
			idx = sdl->sdl_index;
			haddr = sdl->sdl_data + sdl->sdl_nlen;
			hlen = sdl->sdl_alen;
		}
#endif

		/* were we interested in this family */
		if(ifr->ifr_addr.sa_family != family){
			vlprintf(LCOMM, "This ifc is in family %d not in %d\n",
					ifr->ifr_addr.sa_family, family);
			continue;
		}

		myflags = 0;

		/* replace colon with null */
		if ( (cptr = strchr(ifr->ifr_name, ':')) != NULL)
			*cptr = '\0';

		if (!strncmp(lastname, ifr->ifr_name, IFNAMSIZ)) {
			/* already processed this interface ?*/
			if (!doaliases){
				vlprintf(LCOMM, "Skipping due to alias\n");
				continue;
			}

			myflags = IFI_ALIAS;
		}

		memcpy(lastname, ifr->ifr_name, IFNAMSIZ);

		ifrcopy = *ifr;
		SYS_ASSERT(ioctl(sockfd, SIOCGIFFLAGS, &ifrcopy));
		flags = ifrcopy.ifr_flags;

		/* ignore if interface not up */
		if (!(flags & IFF_UP)){
			vlprintf(LCOMM, "This interface is not up\n");
			continue;
		}

		/* allocate an uck_ifi_t and add it to the list being returned*/
		ifi = malloc(sizeof(*ifi));
		memset(ifi, 0x00, sizeof(*ifi));

		uck_ll_add_tail(ifi_list, ifi);

		ifi->ifi_flags = flags;         /* IFF_xxx values */
		ifi->ifi_myflags = myflags;     /* IFI_xxx values */

#if defined(SIOCGIFMTU) && defined(HAVE_STRUCT_IFREQ_IFR_MTU)
		SYS_ASSERT(ioctl(sockfd, SIOCGIFMTU, &ifrcopy));
		ifi->ifi_mtu = ifrcopy.ifr_mtu;
#else
		ifi->ifi_mtu = 0;
#endif
		memcpy(ifi->ifi_name, ifr->ifr_name, IFNAMSIZ);
		ifi->ifi_name[IFNAMSIZ-1] = '\0';

		vlprintf(LCOMM, "Parsing ifc %s\n", ifi->ifi_name);

		/* If the sockaddr_dl is from a different interface,
		 * ignore it
		 */
		if (sdlname == NULL || strcmp(sdlname, ifr->ifr_name))
			idx = hlen = 0;

		ifi->ifi_index = idx;
		ifi->ifi_hlen = hlen;
		if (ifi->ifi_hlen > IFI_HADDR)
			ifi->ifi_hlen = IFI_HADDR;
		if (hlen)
			memcpy(ifi->ifi_haddr, haddr, ifi->ifi_hlen);

		uck_ifi_cpy_addr(ifi, ifr, &ifrcopy, sockfd);
		vlprintf(LCOMM, "ifi->addr:%s\n", inet_ntoa(
		((struct sockaddr_in *)ifi->ifi_addr)->sin_addr));
	}
	vlprintf(LCOMM, "\n");

	free(ifc.ifc_buf);
	SYS_ASSERT(close(sockfd));

	return ifi_list;
}

void
uck_ifi_free_list(uck_ifi_list_t ifi_list)
{
	uck_linklist_iter_t ti;
	uck_ifi_t ifi;

	UCK_LL_FOREACH_FWD(ifi_list, ti){
		ifi = uck_ll_iter_data(ti);

		/* free allocated address space */
		if(NULL != ifi->ifi_addr)
			free(ifi->ifi_addr);

		if (NULL != ifi->ifi_brdaddr)
			free(ifi->ifi_brdaddr);

		if (NULL != ifi->ifi_dstaddr)
			free(ifi->ifi_dstaddr);

		/* free ifi itself */
		free(ifi);
	}

	/* free the uck_ll */
	uck_ll_free(ifi_list);
}

int
uck_ifi_inet_name(const char* net_addr, const char *net_mask,
		struct sockaddr_in* ip_addr)
{
	uck_ifi_list_t ifi_list;
	uck_ifi_iter_t ti;
	uck_ifi_t ifi;

	struct in_addr n_mask, n_addr;
	struct sockaddr_in *addr;

	/* get the network versions of our addresses */
	SYS_ASSERT(inet_pton(AF_INET, net_addr, &n_addr));
	SYS_ASSERT(inet_pton(AF_INET, net_mask, &n_mask));

	ifi_list = uck_ifi_get_list(AF_INET, 1);

	for(ti = uck_ifi_iter(ifi_list); ti != NULL;
			ti = uck_ifi_iter_next(ti)){

		ifi = uck_ifi_iter_data(ti);
		addr = (struct sockaddr_in*) ifi->ifi_addr;

		vlprintf(LCOMM, "Checking interface %s\n", inet_ntoa(addr->sin_addr));

		if( n_addr.s_addr ==
				(n_mask.s_addr
				 & addr->sin_addr.s_addr) ){
			memcpy(ip_addr, addr, sizeof(*ip_addr));
			uck_ifi_free_list(ifi_list);
			return 0;
		}
	}

	uck_ifi_free_list(ifi_list);
	vlprintf(LCOMM, "Failed to find interface %s : %s\n", net_addr,
			net_mask);
	return -1;
}
