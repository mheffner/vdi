/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: linklist.h 3858 2005-07-15 19:13:39Z mheffner $
 */

/*
 * Documentation courtesy of the confused: (NJ, 8 Sept 2004)
 *
 * uck_linklist_t ll;                   <-- Definition of ll object in code.
 * uck_linklist_iter_t iter;            <-- Definition of iterator for ll.
 * void *data;                          <-- Some data element.
 *
 * ll   = uck_ll_create();              <-- Instantiation of ll object.
 * (void) uck_ll_free();                <-- Free ll.
 * 
 * (void) uck_ll_free_func();		<-- Call free_func on each data elem
 * 					    and then free list
 *
 * iter = uck_ll_add_tail(ll, data);    <-- Addition of an element. New node.
 * iter = uck_ll_add_head(ll, data);    <-- Addition of an element. New node.
 * data = uck_ll_pop_tail(ll);          <-- Absolute. Removes.
 * data = uck_ll_pop_head(ll);          <-- Absolute. Removes.
 * data = uck_ll_iter_data(iter);       <-- Reference to data at iterator.
 * iter = uck_ll_iter_head(ll);         <-- Iterator starting at head.
 * iter = uck_ll_iter_next(iter);       <-- Next node. Actual iterator.
 * iter = uck_ll_remove_iter(ll, iter); <-- Free at iter. Return next iter.
 * iter = uck_ll_preinsert_iter(ll, iter, data);
 *                                      <-- Insert before iter. Iter = data.
 * len	= uck_ll_size();                <-- Return # of elements in list.
 */

#ifndef __LINKLIST_H__
#define __LINKLIST_H__

#include <stdlib.h>
#include "uck_config.h"
#include "uck_assert.h"
#include "sl_list.h"

/* Link list with iterator */

typedef void* uck_ll_elem;

struct uck_linklist_entry {
	uck_ll_elem data;
	struct uck_linklist_entry *prev, *next;
};

typedef struct uck_linklist_entry *uck_linklist_iter_t;
typedef struct uck_linklist_entry *uck_linklist_entry_t;
typedef struct uck_linklist_entry *uck_ll_elem_t;

struct uck_linklist {
	int len;
	struct uck_linklist_entry *head, *tail;
	uck_comp_lt_t *lt;	
};

typedef struct uck_linklist *uck_linklist_t;

/*
 * Prototypes
 */
static inline uck_linklist_t       uck_ll_create(void);
static inline uck_linklist_t       uck_ll_ordered_create(uck_comp_lt_t lt);
static inline void                 uck_ll_clear(uck_linklist_t ll);
static inline void                 uck_ll_destroy(uck_linklist_t ll);
static inline void                 uck_ll_free_func(uck_linklist_t ll, void (*func)(void*));
static inline uck_linklist_iter_t  uck_ll_add_tail(uck_linklist_t ll, void *data);
static inline uck_linklist_iter_t  uck_ll_add_head(uck_linklist_t ll, void *data);
static inline void                *uck_ll_pop_head(uck_linklist_t ll);
static inline void                *uck_ll_pop_tail(uck_linklist_t ll);
static inline void                *uck_ll_iter_data(uck_linklist_iter_t iter);
static inline uck_linklist_iter_t  uck_ll_iter_head(uck_linklist_t ll);
static inline uck_linklist_iter_t  uck_ll_iter_tail(uck_linklist_t ll);
static inline uck_linklist_iter_t  uck_ll_iter_next(uck_linklist_iter_t le);
static inline uck_linklist_iter_t  uck_ll_iter_prev(uck_linklist_iter_t le);
static inline uck_linklist_iter_t  uck_ll_iter_extract(uck_linklist_t ll, uck_linklist_iter_t le);
static inline uck_linklist_iter_t  uck_ll_iter_insert_at_head(uck_linklist_t ll, uck_linklist_iter_t le);
static inline uck_linklist_iter_t  uck_ll_iter_insert_at_tail(uck_linklist_t ll, uck_linklist_iter_t le);
static inline uck_linklist_iter_t  uck_ll_iter_move_to_tail(uck_linklist_t ll, uck_linklist_iter_t le);
static inline uck_linklist_iter_t  uck_ll_iter_move_to_head(uck_linklist_t ll, uck_linklist_iter_t le);

static inline void		   uck_ll_remove(uck_linklist_t ll, uck_linklist_entry_t le);
static inline uck_linklist_iter_t  uck_ll_remove_iter(uck_linklist_t ll, uck_linklist_iter_t le);
static inline uck_linklist_iter_t  uck_ll_preinsert_iter(uck_linklist_t ll,
                                                         uck_linklist_iter_t iter,
                                                         uck_ll_elem data);
static inline int64_t              uck_ll_size(uck_linklist_t ll);
static inline void		   uck_ll_remove_and_free(uck_linklist_t ll, uck_ll_elem_t le);


#define UCK_LL_FOREACH_FWD(list, iter)			\
	for (iter = uck_ll_iter_head(list);		\
	     (iter) != NULL;				\
	     iter = uck_ll_iter_next(iter))

#define UCK_LL_FOREACH_REV(list, iter)			\
	for (iter = uck_ll_iter_tail(list);		\
	     (iter) != NULL;				\
	     iter = uck_ll_iter_prev(iter))

/*
 * Definitions
 */


static inline void
uck_ll_assertions(uck_linklist_t ll)
{
	assert(ll->len >= 0);
	if(ll->head == NULL) {
		/* If the head is null, then tail must be, and no elements */
		assert(ll->tail == NULL);
		assert(ll->len == 0);
	}
	if(ll->tail == NULL) {
		/* If the tail is null, then head must be, and no elements */
		assert(ll->head == NULL);
		assert(ll->len == 0);
	}
	if(ll->head != NULL) {
		/* Has elements, so must have the count valid. */
		assert(ll->len > 0);
		if(ll->head == ll->tail) {
			/* Head == Tail --> One element. */
			assert(ll->len == 1);
		}
	}

	if(ll->len == 0) {
		assert(ll->head == NULL);
		assert(ll->tail == NULL);
	}

	if(ll->len == 1) {
		assert(ll->head == ll->tail);
	}

	if(ll->len == 2) {
		assert(ll->head != ll->tail);
		assert(ll->head->next == ll->tail);
		assert(ll->tail->prev == ll->head);
	}

	if(ll->len > 0) {
		assert(ll->head->prev == NULL);
		assert(ll->tail->next == NULL);
	}
}


static inline uck_linklist_t
uck_ll_create(void)
{
	uck_linklist_t ll;

	ll = (uck_linklist_t)malloc(sizeof(struct uck_linklist));
	if (ll == NULL)
		return NULL;

	ll->len = 0;
	ll->head = ll->tail = NULL;

	/* this is an unordered list */
	ll->lt = NULL;

	uck_ll_assertions(ll);
	return ll;
}

static inline uck_linklist_t
uck_ll_ordered_create(uck_comp_lt_t *lt)
{
	uck_linklist_t ll;

	ll = uck_ll_create();
	ll->lt = lt;

	return ll;
}




/* quick and dirty, but should only be used if data is not a pointer
 * to dynamically allocated memory. If so, use the _func variants instead
 */
static inline void
uck_ll_clear(uck_linklist_t ll)
{
	while (uck_ll_pop_head(ll) != NULL);
	uck_ll_assertions(ll);
}

static inline void
uck_ll_destroy(uck_linklist_t ll)
{
	uck_ll_clear(ll);
	free(ll);
}

#define uck_ll_free	uck_ll_destroy

static inline void
uck_ll_clear_func(uck_linklist_t ll, void (*func)(void*))
{
	void *data = NULL;

	while ((data = uck_ll_pop_head(ll)) != NULL) {
		func(data);
	}
}

/* Frees the ll, and calls func with the void* arg of the data */
static inline void
uck_ll_free_func(uck_linklist_t ll, void (*func)(void*))
{
	uck_ll_clear_func(ll, func);
	free(ll);
}

static inline uck_linklist_iter_t
uck_ll_add_tail(uck_linklist_t ll, void *data)
{
	uck_linklist_iter_t le;

	uck_ll_assertions(ll);

	le = (uck_linklist_iter_t)malloc(sizeof(struct uck_linklist_entry));
	if (le == NULL)
		return NULL;

	le->data = data;

	return uck_ll_iter_insert_at_tail(ll, le);
}


static inline uck_linklist_iter_t
uck_ll_add_head(uck_linklist_t ll, void *data)
{
	uck_linklist_iter_t le;

	uck_ll_assertions(ll);

	le = (uck_linklist_iter_t)malloc(sizeof(struct uck_linklist_entry));
	if (le == NULL)
		return NULL;

	le->data = data;

	return uck_ll_iter_insert_at_head(ll, le);
}

static inline void *
uck_ll_pop_head(uck_linklist_t ll)
{
	void *data;

	if (ll->len == 0)
		return NULL;

	data = ll->head->data;

	uck_ll_remove_and_free(ll, ll->head);

	return data;
}

static inline void *
uck_ll_pop_tail(uck_linklist_t ll)
{
	void *data;

	if (ll->len == 0)
		return NULL;

	data = ll->tail->data;

	uck_ll_remove_and_free(ll, ll->tail);

	return data;
}

static inline void *
uck_ll_iter_data(uck_linklist_iter_t iter)
{
	assert( iter != NULL );
	return iter->data;
}

static inline void *
uck_ll_elem_data(uck_ll_elem_t elem)
{
	assert(NULL != elem);
	return elem->data;
}

static inline void *
uck_ll_data(uck_linklist_entry_t le)
{
	return uck_ll_iter_data(le);
}

static inline uck_linklist_iter_t 
uck_ll_iter_head(uck_linklist_t ll)
{
	uck_ll_assertions(ll);
	return ll->head;
}

static inline uck_linklist_entry_t
uck_ll_head(uck_linklist_t ll)
{
	return uck_ll_iter_head(ll);
}

static inline uck_linklist_iter_t 
uck_ll_iter_tail(uck_linklist_t ll)
{
	uck_ll_assertions(ll);
	return ll->tail;
}

static inline uck_linklist_entry_t
uck_ll_tail(uck_linklist_t ll)
{
	return uck_ll_iter_tail(ll);
}

static inline uck_linklist_iter_t 
uck_ll_iter_next(uck_linklist_iter_t le)
{
	assert(le != NULL);
	return le->next;
}

static inline uck_linklist_entry_t
uck_ll_next(uck_linklist_entry_t le)
{
	return uck_ll_iter_next(le);
}

static inline uck_linklist_iter_t 
uck_ll_iter_prev(uck_linklist_iter_t le)
{

	assert(le != NULL);
	return le->prev;
}

static inline uck_linklist_entry_t
uck_ll_prev(uck_linklist_entry_t le)
{
	return uck_ll_iter_prev(le);
}

static inline uck_linklist_iter_t 
uck_ll_iter_extract(uck_linklist_t ll, uck_linklist_iter_t le)
{

	uck_ll_assertions(ll);
	uck_ll_remove(ll, le);
	uck_ll_assertions(ll);

	return le;
}

static inline uck_linklist_iter_t 
uck_ll_iter_insert_at_head(uck_linklist_t ll, uck_linklist_iter_t le)
{

	uck_ll_assertions(ll);

	le->next = ll->head;
	le->prev = NULL;

	if (ll->head != NULL)
		ll->head->prev = le;
	else
		ll->tail = le;

	ll->head = le;

	ll->len++;
	uck_ll_assertions(ll);

	return le;
}

static inline uck_ll_elem_t 
uck_ll_shift_elem(uck_linklist_t ll, uck_ll_elem_t le)
{
	return uck_ll_iter_insert_at_head(ll, le);
}

static inline uck_linklist_iter_t 
uck_ll_iter_insert_at_tail(uck_linklist_t ll, uck_linklist_iter_t le)
{

	uck_ll_assertions(ll);

	le->prev = ll->tail;
	le->next = NULL;

	if (ll->tail != NULL)
		ll->tail->next = le;
	else
		ll->head = le;

	ll->tail = le;

	ll->len++;
	uck_ll_assertions(ll);

	return le;
}

static inline uck_ll_elem_t
uck_ll_push_elem(uck_linklist_t ll, uck_ll_elem_t le)
{
	return uck_ll_iter_insert_at_tail(ll, le);
}

static inline uck_ll_elem_t 
uck_ll_insert_elem(uck_linklist_t ll, uck_ll_elem_t elem)
{
	uck_ll_elem_t le;

	uck_ll_assertions(ll);

	/* unordered, empty list, or lt all, go head */
	if(NULL == ll->lt || 0 == ll->len 
			|| !ll->lt(ll->head->data, elem->data)){
		uck_ll_shift_elem(ll, elem);
		goto exit;
	}

	/* in the general case, this is an insertion sort !!*/
	le = ll->head;
	while(NULL != le && ll->lt(le->data, elem->data)){
		le = le->next;
	}

	/* whole list was less than, new tail */
	if(NULL == le){
		elem = uck_ll_push_elem(ll, elem);
		goto exit;
	}

	assert(le != ll->head);

	/* create elem, and insert it prior to le */
	elem->prev = le->prev;
	le->prev = elem;
	elem->next = le;
	elem->prev->next = elem;
	ll->len++;

exit:
	uck_ll_assertions(ll);
	return elem;
}

static inline uck_ll_elem_t
uck_ll_insert(uck_linklist_t ll, void* data)
{
	uck_ll_elem_t ins;

	uck_ll_assertions(ll);

	/* create elem, and insert it */
	ins = calloc(1, sizeof(*ins));
	ins->data = data;
	ins->prev = ins->next = NULL;

	ins = uck_ll_insert_elem(ll, ins);

	uck_ll_assertions(ll);
	return ins;
}

static inline uck_linklist_iter_t 
uck_ll_iter_move_to_tail(uck_linklist_t ll, uck_linklist_iter_t le)
{
	uck_linklist_iter_t extracted_le;

	uck_ll_assertions(ll);

	extracted_le = uck_ll_iter_extract(ll, le);
	uck_ll_iter_insert_at_tail(ll, extracted_le);

	return ll->tail;
}

static inline uck_linklist_iter_t 
uck_ll_iter_move_to_head(uck_linklist_t ll, uck_linklist_iter_t le)
{
	uck_linklist_iter_t extracted_le;

	uck_ll_assertions(ll);

	extracted_le = uck_ll_iter_extract(ll, le);
	uck_ll_iter_insert_at_head(ll, extracted_le);

	return ll->head;
}

static inline void
uck_ll_remove(uck_linklist_t ll, uck_linklist_entry_t le)
{
	/* boundary cases  for head/tail*/
	if (ll->head == le)
		ll->head = le->next;
	if (ll->tail == le)
		ll->tail = le->prev;

	if (le->prev != NULL)
		le->prev->next = le->next;

	if (le->next != NULL)
		le->next->prev = le->prev;

	le->prev = le->next = NULL;
	
	ll->len--;
}

static inline void
uck_ll_remove_and_free(uck_linklist_t ll, uck_ll_elem_t le)
{
	uck_ll_remove(ll, le);
	free(le);
}

static inline uck_linklist_iter_t 
uck_ll_remove_iter(uck_linklist_t ll, uck_linklist_iter_t le)
{
	uck_linklist_iter_t ret;

	ret = le->next;

	uck_ll_assertions(ll);
	uck_ll_remove(ll, le);
	uck_ll_assertions(ll);

	free(le);

	return ret;
}

/* what is best to return here? new or original entry? */
static inline uck_linklist_iter_t
uck_ll_preinsert_iter(uck_linklist_t ll, uck_linklist_iter_t iter,
    uck_ll_elem data)
{
	uck_linklist_iter_t le;

	uck_ll_assertions(ll);

	assert(iter != NULL);

	le = (uck_linklist_iter_t)malloc(sizeof(struct uck_linklist_entry));
	if (le == NULL)
		return NULL;

	le->data = data;

	/* no need to reinvent the wheel */
	if (iter == ll->head)
		return uck_ll_iter_insert_at_head(ll, le);

	/* link in */
	le->next = iter;
	le->prev = iter->prev;
	iter->prev->next = le;
	iter->prev = le;

	/* increase the length */
	ll->len++;

	uck_ll_assertions(ll);

	return le;
}

/* query the length of the list */
static inline int64_t
uck_ll_size(uck_linklist_t ll)
{
	uck_ll_assertions(ll);
	return ll->len;
}
#endif /* !__LINKLIST_H__ */
