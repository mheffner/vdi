#ifndef IOVEC_BUFFER_H
#define IOVEC_BUFFER_H
/******************************************************************************
 * File Name: iovec_buffer.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   10/4/2004
 * Modified:  $Id: iovec_buffer.h 2428 2005-04-26 14:49:58Z jruscio $
 *
 * Description: 
 *
 ******************************************************************************
 */
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/types.h>
#include <uck_config.h>
#include <linklist.h>


typedef struct uck_iovec_buffer* uck_ivb_t;

uck_ivb_t uck_ivb_create(void);
void uck_ivb_free(uck_ivb_t);
void uck_ivb_increment(uck_ivb_t, size_t);
void uck_ivb_decrement(uck_ivb_t, size_t);
ssize_t uck_ivb_sendmsg(uck_ivb_t, int, struct msghdr*, 
		struct iovec*, size_t, int);
void uck_ivb_push(uck_ivb_t, struct iovec *);
void uck_ivb_clear(uck_ivb_t);

#endif /* IOVEC_BUFFER_H */
