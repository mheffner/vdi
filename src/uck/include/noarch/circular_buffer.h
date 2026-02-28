#ifndef CIRCULAR_BUFFER_H
#define CIRCULAR_BUFFER_H
/******************************************************************************
 * File Name: circular_buffer.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   9/15/2004
 * Modified:  $Id: circular_buffer.h 700 2004-12-07 16:25:51Z mheffner $
 *
 * Description: This is a module for the circular buffering of binary 
 * data. The user specifies the size of the buffer and then can 
 * either read or write to it. Currently data is read or written in a FIFO
 * manner.
 ******************************************************************************
 */
#include <string.h>
#include <stdint.h>
#include <sys/types.h>
#include <stdlib.h>
#include <uck_config.h>
#include <logger.h>

#define CB_READ 0
#define CB_WRITE 1

struct uck_cb {
	char *start;  /* abs buffer start */
	char *end;    /* abs buffer end   */
	char *head;   /* data start       */
	char *tail;   /* data end         */
	int  prev_op; /* Last op was a read or write */
};

typedef struct uck_cb* uck_circular_buffer_t;

uck_circular_buffer_t uck_cb_create(size_t);
void uck_cb_free(uck_circular_buffer_t);

int uck_cb_full(uck_circular_buffer_t);
int uck_cb_empty(uck_circular_buffer_t);

ssize_t uck_cb_size(uck_circular_buffer_t);
ssize_t uck_cb_capacity(uck_circular_buffer_t);

ssize_t uck_cb_write(uck_circular_buffer_t, void *, size_t);
ssize_t uck_cb_read(uck_circular_buffer_t, void *, size_t, int);

#endif /* CIRCULAR_BUFFER_H */
