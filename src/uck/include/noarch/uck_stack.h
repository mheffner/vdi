#ifndef STACK_H
#define STACK_H
/******************************************************************************
 * File Name: stack.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   9/17/2004
 * Modified:  $Id: uck_stack.h 4389 2005-08-29 20:08:09Z mheffner $
 *
 * Description: A simple abstraction wrapper around the linked list that only
 * allows a push and pop operation. This is good for stacks that have no 
 * upper bound or whose worst case upper bound is far larger than the average
 * case.
 ******************************************************************************
 */

#include <uck_config.h>
#include <linklist.h>

struct stack_struct{
	uck_linklist_t	 ll;

	/* If maxsize != -1, the stack is a fixed sized stack. */
	int		 maxsize;
	int		 nelems;
	uck_ll_elem	*elems;
	int		 top;
};

typedef struct stack_struct *uck_stack_t;
typedef uck_ll_elem uck_stk_elem_t;

/*
 * Stack interface.
 */
static inline uck_stack_t
uck_stk_create(void)
{
	uck_stack_t stk;

	stk = malloc(sizeof(struct stack_struct));
	if (stk == NULL)
		return NULL;

	stk->ll = uck_ll_create();
	if (stk->ll == NULL) {
		free(stk);
		return NULL;
	}

	stk->maxsize = -1;

	return stk;
}

static inline uck_stack_t
uck_stk_create_fixed(int maxsize)
{
	uck_stack_t stk;

	assert(maxsize > 0);

	stk = malloc(sizeof(struct stack_struct));
	if (stk == NULL)
		return NULL;

	stk->elems = (uck_ll_elem *)malloc(sizeof(uck_ll_elem) * maxsize);
	if (stk->elems == NULL) {
		free(stk);
		return NULL;
	}

	stk->maxsize = maxsize;
	stk->nelems = 0;
	stk->top = 0;

	return stk;
}

#define uck_stk_free	uck_stk_destroy

static inline void
uck_stk_destroy(uck_stack_t stk)
{

	if (stk->maxsize == -1)
		uck_ll_destroy(stk->ll);
	else
		free(stk->elems);

	free(stk);
}

static inline void
uck_stk_push(uck_stack_t stk, uck_stk_elem_t elem)
{

	if (stk->maxsize == -1)
		uck_ll_add_head(stk->ll, elem);
	else {
		assert(stk->top < stk->maxsize);

		stk->elems[stk->top++] = elem;
		stk->nelems++;
	}
}

static inline uck_stk_elem_t 
uck_stk_pop(uck_stack_t stk)
{

	if (stk->maxsize == -1)
		return uck_ll_pop_head(stk->ll);
	else {
		assert(stk->top > 0);

		stk->nelems--;
		return stk->elems[--stk->top];
	}
}

static inline int64_t
uck_stk_depth(uck_stack_t stk)
{

	if (stk->maxsize == -1)
		return uck_ll_size(stk->ll);
	else
		return stk->top;
}


/*
 * Queue interface.
 */


typedef struct stack_struct *uck_queue_t;
typedef uck_ll_elem uck_queue_elem_t;


static inline uck_queue_t
uck_queue_create(void)
{

	return (uck_queue_t)uck_stk_create();
}

static inline uck_queue_t
uck_queue_create_fixed(int maxsize)
{

	return (uck_queue_t)uck_stk_create_fixed(maxsize);
}

#define uck_queue_free	uck_queue_destroy

static inline void
uck_queue_destroy(uck_queue_t queue)
{

	uck_stk_free((uck_stack_t)queue);
}

static inline int
uck_queue_size(uck_queue_t queue)
{

	return queue->maxsize == -1 ? uck_ll_size(queue->ll) : queue->nelems;
}

static inline void
uck_queue_enqueue(uck_queue_t queue, uck_queue_elem_t elem)
{

	assert(queue->maxsize == -1 || queue->nelems < queue->maxsize);

	if (queue->maxsize == -1)
		uck_ll_add_tail(queue->ll, elem);
	else {
		queue->elems[(queue->top + queue->nelems) % queue->maxsize] =
		    elem;
		queue->nelems++;
	}
}

static inline uck_queue_elem_t
uck_queue_dequeue(uck_queue_t queue)
{

	if (uck_queue_size(queue) == 0)
		return NULL;

	if (queue->maxsize == -1)
		return uck_ll_pop_head(queue->ll);
	else {
		uck_queue_elem_t elem;

		elem = queue->elems[queue->top++];

		queue->top %= queue->maxsize;
		queue->nelems--;

		return elem;
	}
}

#endif /* STACK_H */
