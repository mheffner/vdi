/******************************************************************************
 * File Name: iovec_buffer.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   10/4/2004
 * Modified:  $Id: iovec_buffer.c 3157 2005-05-30 12:55:53Z jruscio $
 * 
 * Description: For a detailed module description refer to iovec_buffer.h
 * 
 ******************************************************************************
 */
#include <string.h>

#include <ctypes.h>
__RCSID("$Id: iovec_buffer.c 3157 2005-05-30 12:55:53Z jruscio $");

#include <iovec_buffer.h>

struct uck_iovec_buffer {
	ssize_t total_offset;
	ssize_t total_size;
	uck_linklist_t ll;

	uck_linklist_iter_t curr_iov;
	ssize_t iov_offset;
};

/******************************************************************************
 * Name: 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/4/2004
 * Description: Lifecycle functions
 *
 ******************************************************************************
 */

uck_ivb_t
uck_ivb_create()
{
	uck_ivb_t ivb;

	/* total space */
	ivb = malloc(sizeof(*ivb));

	/* allocated internals */
	ivb->ll = uck_ll_create();

	/* Initialization */
	ivb->total_offset = 0;
	ivb->total_size   = 0;
	ivb->curr_iov     = NULL;
	ivb->iov_offset  = 0;

	return ivb;
}

void
uck_ivb_free(uck_ivb_t ivb)
{
	/* free internals */
	uck_ll_free(ivb->ll);

	/* big free */
	free(ivb);
}

void
uck_ivb_clear(uck_ivb_t ivb)
{
	uck_ll_clear(ivb->ll);
}

/******************************************************************************
 * Name: 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/4/2004
 * Description:
 *
 ******************************************************************************
 */
void
uck_ivb_increment(uck_ivb_t ivb, size_t sz)
{
	struct iovec *iov;
	size_t bytes_left = 0, total = sz;

	/* can't increment more than the end */
	assert(((ssize_t)sz + ivb->total_offset) <= ivb->total_offset);

	/* update total */
	ivb->total_offset += total;

	while(total) {
		/* determine how much is left in the current iovec */
		assert(ivb->curr_iov != NULL);
		iov = (struct iovec *) uck_ll_iter_data(ivb->curr_iov);

		bytes_left = iov->iov_len - ivb->iov_offset;

		if(bytes_left > total) {
			/* need to increment the offset in our current iov */
			ivb->iov_offset += total;
			total = 0;
		} else if(bytes_left == total) {
			/* 
			 * happened to fall on a boundary
			 * update offsets and move to next iov
			 */
			ivb->iov_offset = 0;
			total = 0;
			ivb->curr_iov = uck_ll_iter_next(ivb->curr_iov);
		} else {
			ivb->iov_offset = 0;
			ivb->curr_iov = uck_ll_iter_next(ivb->curr_iov);
			total -= bytes_left;
		}
	}

}

void
uck_ivb_decrement(uck_ivb_t ivb, size_t sz)
{
	struct iovec *iov;
	ssize_t total = (ssize_t)sz;

	/* can't decrement more than the beginning */
	assert(((ssize_t)total - ivb->total_offset) >= 0);

	/* update total */
	ivb->total_offset -= total;

	while(total) {
		/* determine how much can be decremented in the current iovec */
		assert(ivb->curr_iov != NULL);

		if(ivb->iov_offset >= total) {
			/* need to decrement the offset in our current iov */
			ivb->iov_offset -= total;
			total = 0;
		} else {
			/* count off the bytes from the curr entry */
			total -= ivb->iov_offset;

			/* roll back to the previous entry */
			ivb->curr_iov = uck_ll_iter_prev(ivb->curr_iov);
			assert(ivb->curr_iov != NULL);
			iov = (struct iovec *)
				uck_ll_iter_data(ivb->curr_iov);

			/* set the new offset */
			ivb->iov_offset = iov->iov_len;
		}
	}
}

static int
uck_ivb_iov_count(uck_ivb_t ivb, size_t sz)
{
	int n = 0;
	ssize_t total = sz;
	struct iovec *iov;
	uck_linklist_iter_t iter = ivb->curr_iov;

	/* do the first one since it involves an offset */
	iov = uck_ll_iter_data(iter);
	total -= (iov->iov_len - ivb->iov_offset);
	n++;

	while(total > 0) {
		iter = uck_ll_iter_next(iter);
		iov = (struct iovec *) uck_ll_iter_data(iter);
		total -= iov->iov_len;
		n++;
	}

	return n;
}

/******************************************************************************
 * Name: uck_ivb_sendmsg() 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/4/2004
 * Description:
 *
 ******************************************************************************
 */
ssize_t
uck_ivb_sendmsg(uck_ivb_t ivb, int sockfd, struct msghdr* msgsend,
		struct iovec *hdr, size_t sz, int flags)
{
	size_t count = 0;
	struct iovec *iovsend;
	struct iovec *iov;
	int i, err;
	int iov_count = uck_ivb_iov_count(ivb, sz)+1;

	iovsend = malloc(sizeof(struct iovec) * iov_count);

	/* do the header */
	memcpy(iovsend, hdr, sizeof(struct iovec));

	/* first data iov may have an offset, so we do math */
	iov = (struct iovec *) uck_ll_iter_data(ivb->curr_iov);
	iovsend[1].iov_len  = iov->iov_len  - ivb->iov_offset;
	iovsend[1].iov_base = (void *)((intptr_t)iov->iov_base
			+ ivb->iov_offset);
	count += iovsend[1].iov_len;

	/* intermediate iov's are straight copies */
	for(i = 2; i < iov_count; i++) {
		ivb->curr_iov = uck_ll_iter_next(ivb->curr_iov);
		iov = uck_ll_iter_data(ivb->curr_iov);
		memcpy(&(iovsend[i]), iov, sizeof(struct iovec));
		count += iovsend[i].iov_len;
	}

	/* 
	 * last iov has been copied but now needs to be modified as
	 * it may only include part of the last data piece
	 */
	i--;
	assert(count >= sz);

	iovsend[i].iov_len = iovsend[i].iov_len - (count - sz);

	/* update the total and curr offset */
	ivb->total_offset += sz;

	/* if we never incremented the iterator, we increase
	 * the offset, if there was an increment, the offset 
	 * on that item was zero, and is now equivalent to the 
	 * leading length we took
	 */
	if(i == 1)
		ivb->iov_offset +=  iovsend[i].iov_len;
	else
		ivb->iov_offset = iovsend[i].iov_len;

	msgsend->msg_iov = iovsend;
	msgsend->msg_iovlen = iov_count;

	err = sendmsg(sockfd, msgsend, flags);

	free(iovsend);

	return err;
}

void
uck_ivb_push(uck_ivb_t ivb, struct iovec *iov)
{
	/* add it to the list */
	uck_ll_add_tail(ivb->ll, iov);

	/* if this is the first entry, initialize our iterator */
	if(ivb->total_size == 0)
		ivb->curr_iov = uck_ll_iter_head(ivb->ll);

	/* increment the size */
	ivb->total_size += iov->iov_len;
}
