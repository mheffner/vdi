/******************************************************************************
 * File Name: circular_buffer.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   9/15/2004
 * Modified:  $Id: circular_buffer.c 1482 2005-02-24 07:56:24Z jruscio $
 * 
 * Description: For a detailed module description refer to circular_buffer.h
 * 
 ******************************************************************************
 */

#include <ctypes.h>
__RCSID("$Id: circular_buffer.c 1482 2005-02-24 07:56:24Z jruscio $");

#include <uck_assert.h>
#include <circular_buffer.h>

/******************************************************************************
 * Name: lifecycle operations 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 9/17/2004
 * Description: Allocate and deallocate resources for a cb 
 * 
 ******************************************************************************
 */

inline uck_circular_buffer_t 
uck_cb_create(size_t size)
{
	uck_circular_buffer_t cb;

#ifndef CHECK
	lprintf(LGENR, "Allocating circular buffer of size %d\n", size);
#endif
	
	/* allocate the space */
	cb = malloc(sizeof(struct uck_cb));
	cb->start = malloc(size);

	/* init the iterators 
	 * head always points to first readable byte
	 * tail always points to first writable byte */
	cb->head = cb->tail = cb->start;

	/* end points to one past last byte in buffer */
	cb->end = cb->start + size;

	/* set the last op as a read so (head == tail)
	 * is interpreted as empty list
	 */
	cb->prev_op = CB_READ;

#ifndef CHECK
	lprintf(LGENR, "Circular buffer at %#lX -> %#lX \n",
			cb->start, cb->end);
#endif

	return cb;
}

inline void
uck_cb_free(uck_circular_buffer_t cb)
{
	free(cb->start);
	free(cb);
}

/******************************************************************************
 * Name: status operations 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 9/17/2004
 * Description: Query various status of the cb:
 * 1. Is it full?
 * 2. Is it empty?
 * 3. How much data does it contain?
 ******************************************************************************
 */

int 
uck_cb_full(uck_circular_buffer_t cb) 
{
	/* empty if cb->tail == cb->head 
	 * i.e. cb->tail - cb->head == 0
	 * AND last op was write 
	 */
	return (!(cb->tail - cb->head)&(cb->prev_op == CB_WRITE));
}

int 
uck_cb_empty(uck_circular_buffer_t cb) 
{
	/* empty if cb->tail == cb->head 
	 * i.e. cb->tail - cb->head == 0
	 * AND last op was read
	 */
	return (!(cb->tail - cb->head)&(cb->prev_op == CB_READ));
}

ssize_t
uck_cb_size(uck_circular_buffer_t cb)
{
	if(cb->tail > cb->head)
	{
		return (cb->tail - cb->head);
	}
	else if(cb->tail < cb->head)
	{
			return ( (cb->end - cb->head) +
					(cb->tail - cb->start) );
	}
	else /* (cb->tail == cb->head) */
	{
		if(cb->prev_op == CB_READ)
			return 0;
		else
			return uck_cb_capacity(cb);
	}

}

ssize_t
uck_cb_capacity(uck_circular_buffer_t cb)
{
	return (cb->end - cb->start);
}

/******************************************************************************
 * Name: The copy operations 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 9/15/2004
 * Description: Copy operations are always called with the cb->buffer specified
 * first, whether that is the destination depends on if its a read or write
 * hence the function signatures
 ******************************************************************************
 */
static void
uck_cb_read_copy(void *src, void *dest, size_t count)
{
#ifndef CHECK
	lprintf(LGENR, "Circular buffer reading %d bytes from "
			"src %#lX to dest %#lX\n", count, src, dest);
#endif

	memcpy(dest, src, count);
}

static void
uck_cb_write_copy(void *dest, void *src, size_t count)
{
#ifndef CHECK
	lprintf(LGENR, "Circular buffer writing %d bytes from "
			"src %#lX to dest %#lX\n", count, src, dest);
#endif
	memcpy(dest, src, count);
}

/******************************************************************************
 * Name: uck_cb_operation
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 9/15/2004
 * Description: Performs all the math for either a write or read deferring the
 * only differentiating aspect (copy) to a higher level supplied function
 * The only trick necessary is swapping the head and tail, also performed
 * at a higher level. The reverse polarity is the read, mainly because 
 * this started out as purely a write
 *
 * Caveats:
 * I lied just a little. There are two exceptions where the no math difference
 * breaks down, simple enough to handle both of them at a higher level.
 *
 * 1. Read of empty buffer, write of full buffer
 * 2. Comparison of tail and head to determine end of first copy operation
 *    (<) or (<=)
 ******************************************************************************
 */
static ssize_t
uck_cb_operation(uck_circular_buffer_t cb, char **head, char **tail,
		void *buf, size_t count, void (copy_op)(void *, void *, size_t))
{
	size_t op_count; /* how much to operate on */
	size_t wrapped_op_count;
	size_t copy_space;  /* space available for a single memcpy */
	char *op_end;

	op_end = (*tail >= *head) ? cb->end : *head;

	/* determine how much space is availble to us in a 
	 * single memcpy
	 */
	copy_space = (size_t) ((intptr_t) op_end - (intptr_t) *tail);

	/* find out if that is enough */
	op_count = (count < copy_space) ? count : copy_space;

	/* copy the first chunk, may be the whole thing */
	copy_op(*tail, buf, op_count);
	(*tail) += op_count;

	if(*tail == cb->end)
	{
		*tail = cb->start;
	}

	/* 
	 * if there was enough space or the buffer is 
	 * full/empty, we just return
	 */
	if(op_count == count)
		return op_count;

	/* 
	 * if we got here the tail-->end space was too small 
	 * and we need to wrap and we need to use what
	 * we can
	 */
	assert(op_count < count);

	/* wrap the tail */
	copy_space = (*head) - (*tail);
	wrapped_op_count = ( (count - op_count) < copy_space)
		? (count - op_count) : copy_space;

	copy_op((*tail), buf + op_count, wrapped_op_count);
	(*tail) += wrapped_op_count;
	assert(*tail != cb->end);

	return(op_count + wrapped_op_count);
}

/******************************************************************************
 * Name: uck_cb_read
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 9/15/2004
 * Description: Used to read data out of the buffer, calls the operation
 * with head and tail swapped specifiying the read copy. Should the user 
 * desire the read call to be non-destructive, that is leave the data to 
 * be read again, peek should be set to TRUE, FALSE otherwise
 *
 ******************************************************************************
 */
ssize_t 
uck_cb_read(uck_circular_buffer_t cb, void *rbuf, size_t count, int peek)
{
	char *peek_start;
	size_t rd = 0;
	size_t rd_count;
	
	if (uck_cb_empty(cb)) return 0;
	
	rd_count = (uck_cb_size(cb) >= count) ? count : uck_cb_size(cb);
	
	/* save the read start position */
	peek_start = cb->head; 
		
	/* perform the read */
	rd = uck_cb_operation(cb, &(cb->tail), &(cb->head),
		rbuf, rd_count, uck_cb_read_copy);
	
	if(peek)
	{
		/* restore the read start position */
		cb->head = peek_start;
	}
	else
	{
		cb->prev_op = CB_READ;
	
		/* if empty reset */
		if (uck_cb_empty(cb))
			cb->head = cb->tail = cb->start;
	}

	return rd;
}

/******************************************************************************
 * Name: uck_cb_write
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 9/15/2004
 * Description: Used to write data into the buffer, calls the operation
 * with head and tail normal specifiying the write copy
 *
 ******************************************************************************
 */
inline ssize_t 
uck_cb_write(uck_circular_buffer_t cb, void *wbuf, size_t count)
{
	size_t wr_count, wr;

	if (uck_cb_full(cb)) return 0;
	
	wr_count = ((uck_cb_capacity(cb)-uck_cb_size(cb)) >= count) 
		? count : (uck_cb_capacity(cb)-uck_cb_size(cb));
	
	wr = uck_cb_operation(cb, &(cb->head), &(cb->tail),
			wbuf, wr_count, uck_cb_write_copy);

	cb->prev_op = CB_WRITE;

	return wr;
}
