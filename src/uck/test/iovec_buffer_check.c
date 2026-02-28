/******************************************************************************
 * File Name: iovec_buffer_check.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   10/04/2004
 * Modified:  $Id: iovec_buffer_check.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: Contains the unit tests for iovec buffer 
 * 
 ******************************************************************************
 */
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include <fcntl.h>
#include <check.h>
#include <iovec_buffer.h>
#include <uck_check.h>

/* 
 * The total amount of data to read and write, should be a multiple of 8 
 * as we'll use a buffer 1/8 the size to ensure lots of wrapping goodness
 * */
#define IVB_IOV_COUNT 1024
#define IVB_MAX_IOV_LEN 1024
#define MAX_IOV_MULTIPLE 3
#define DUMMY_HEADER_LEN 32

#define MAX_DGRAM_SIZE ((IVB_MAX_IOV_LEN * MAX_IOV_MULTIPLE) + DUMMY_HEADER_LEN)
#define MAX_BUFFER_SIZE (IVB_IOV_COUNT*IVB_MAX_IOV_LEN)

/*
 * Test fixture
 */
uck_ivb_t core_ivb;

/* our local copy of iovector data to test incrementing and decrementing */
struct iovec *iov;
int iov_idx, iov_offset;
size_t iov_total_size, iov_total_offset;

/* buffers the data before and after being run through the iovec buffer */
char *recv_buffer, *pre_test_buffer;

/* sockets used to send and recv the data */
int recv_fd, send_fd;
struct sockaddr_in recv_addr;
struct msghdr recv_msghdr;

/* dummy header that we send with every transmission and ignore */
struct iovec hdr_iov;
char hdr[DUMMY_HEADER_LEN];

void 
ivb_core_setup(void)
{
	size_t i;
	char *pre;

	core_ivb = uck_ivb_create();
	iov_idx = 0;
	iov_total_size = 0;
	iov_total_offset = 0;

	iov = malloc(sizeof(struct iovec) * IVB_IOV_COUNT);
	recv_buffer = malloc(MAX_BUFFER_SIZE);
	pre_test_buffer = malloc(MAX_BUFFER_SIZE);
	
	/* get the pattern */
	pattern_fill(pre_test_buffer, MAX_BUFFER_SIZE);
	memset(recv_buffer, 0x00, MAX_BUFFER_SIZE);

	pre = pre_test_buffer;

	/* create the iov's*/
	for(i = 0; i < IVB_IOV_COUNT; i++)
	{
		/* 
		 * randomly generate a length and then malloc 
		 * a buffer of that size
		 */
		iov[i].iov_len  = (rand() % IVB_MAX_IOV_LEN)+1;
		iov[i].iov_base = malloc(iov[i].iov_len);
		
		/* copy the unique pattern in */
		memcpy(iov[i].iov_base, pre, iov[i].iov_len);
		pre += iov[i].iov_len;
			
		/* put it in the data structure and mark in totals */
		uck_ivb_push(core_ivb, &(iov[i]));
		iov_total_size += iov[i].iov_len;
	}

}

void 
ivb_core_teardown(void)
{
	int i;

	uck_ivb_free(core_ivb);
	free(recv_buffer);
	free(pre_test_buffer);
	for(i = 0; i < IVB_IOV_COUNT; i++){
		free(iov[i].iov_base);
	}
	free(iov);
}

/*
 * Test Utilities
 */
void iov_increment(size_t sz)
{
	size_t total = sz;
	size_t bytes_left;

	while(total)
	{
		bytes_left = (iov[iov_idx].iov_len - iov_offset);

		if(bytes_left > total)
		{
			iov_offset += total;
			total = 0;
		}
		else if(bytes_left <= total)
		{
			total -= bytes_left;
			iov_offset = 0;
			iov_idx++;
		}
	}
}

void iov_decrement(size_t sz)
{
	size_t total = sz;

	while(total)
	{

		if(iov_offset >= total)
		{
			iov_offset -= total;
			total = 0;
		}
		else if(iov_offset < total)
		{
			total -= iov_offset;
			iov_idx--;
			iov_offset = iov[iov_idx].iov_len;
		}
	}
}
	
void
iov_setup_sockets()
{
	/* set up the recv socket and msg hdr */
   	struct sockaddr_in serv_addr;
	socklen_t addr_sz;
	long flags;

	recv_fd = socket(AF_INET, SOCK_DGRAM, 0);

  	/* set up the addr struct for bind */
  	bzero((char *)&serv_addr, sizeof(struct sockaddr_in));
  	serv_addr.sin_family = AF_INET;
  	serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
	serv_addr.sin_port = 0;

	bind(recv_fd, (struct sockaddr *)&serv_addr, 
			sizeof(struct sockaddr_in));

	/* query the name of the socket */
  	addr_sz = sizeof(struct sockaddr_in);
  	getsockname(recv_fd, (struct sockaddr *)&recv_addr, &addr_sz);

	/* set up the msghdr */
	recv_msghdr.msg_name    =  (void*)&(recv_addr);
	recv_msghdr.msg_namelen = sizeof(recv_addr);
	recv_msghdr.msg_control = NULL;
	recv_msghdr.msg_controllen = 0;
	recv_msghdr.msg_flags   = 0;

	/* set up the socket to send */
	send_fd = socket(AF_INET, SOCK_DGRAM, 0);
	
  	/* set up the addr struct for bind */
  	bzero((char *)&serv_addr, sizeof(struct sockaddr_in));
  	serv_addr.sin_family = AF_INET;
  	serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);
	serv_addr.sin_port = 0;

	bind(recv_fd, (struct sockaddr *)&serv_addr, 
			sizeof(struct sockaddr_in));

	/* 
	 * Make the send socket non-blocking, so we can do this single 
	 * process-like
	 */
	flags = fcntl(send_fd, F_GETFL); 
	fcntl(send_fd, F_SETFL, flags | O_NONBLOCK);

	/* finally set up the dummy "header" */
	hdr_iov.iov_base = hdr;
	hdr_iov.iov_len  = DUMMY_HEADER_LEN;
}

/* 
 * Creation test
 */
START_TEST(test_create_ivb)
{
	uck_ivb_t ivb = uck_ivb_create();

	/* test init stuff */
	
	uck_ivb_free(ivb);
}
END_TEST

/*
 * Core tests
 */
START_TEST(test_sendmsg_ivb)
{
	size_t total = iov_total_size;
	size_t send_sz, n;
	int sz_multiplier;
	char dgram_buffer[MAX_DGRAM_SIZE];
	char *data, *recv_buf;
   	struct sockaddr_in addr;
	socklen_t addr_sz;

	/* Setup all the test data */
	iov_setup_sockets();
	
	/*
	 * Now loop through on a send recv pair until all
	 * the data has been sent from the iovecbuf and into 
	 * recv_buf
	 */
	recv_buf = recv_buffer;
	while(total > 0)
	{
		send_sz = (rand() % IVB_MAX_IOV_LEN) + 1;
		sz_multiplier = (rand() % MAX_IOV_MULTIPLE) + 1;
		send_sz *= sz_multiplier;

		/* check for termination */
		if(send_sz > total)
			send_sz = total;

		/* non blocking send */
		uck_ivb_sendmsg(core_ivb, send_fd, &recv_msghdr, &hdr_iov, send_sz ,0);

		/* revc data */
		n = recvfrom(recv_fd, dgram_buffer, MAX_DGRAM_SIZE, 0, (struct sockaddr *)&addr, &addr_sz);

		fail_unless( n == (send_sz + DUMMY_HEADER_LEN), 
				"Size of received datagram larger than sent amount");

		/* copy the data into the recv buffer */
		data = dgram_buffer + DUMMY_HEADER_LEN;
		memcpy(recv_buf, data, send_sz);
		recv_buf += send_sz;
		total -= send_sz;
	}

	/* now the buffers should be equal */
	fail_unless(pre_post_pattern_match(pre_test_buffer, recv_buffer, iov_total_size), 
			"Data corrupted in receive buffer");
	
}
END_TEST

Suite *
ivb_suite (void)
{
	Suite *s = suite_create ("Iovector Buffer");

	/* Add the creation test */
	TCase *tc_create_ivb = tcase_create("create_ivb");
	suite_add_tcase(s, tc_create_ivb);
	tcase_add_test(tc_create_ivb, test_create_ivb);

	/* Add normal execution tests */
	TCase *tc_core_ivb = tcase_create("core_ivb");
	suite_add_tcase(s, tc_core_ivb);
	tcase_add_checked_fixture(tc_core_ivb, ivb_core_setup, ivb_core_teardown);
	tcase_add_test(tc_core_ivb, test_sendmsg_ivb);

	return s;
}
