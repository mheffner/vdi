#ifndef PRIORITY_QUEUE_H
#define PRIORITY_QUEUE_H
/******************************************************************************
* File Name: priority_queue.h
* Author:    Joseph Ruscio
* Created:   09/24/2003
*
* Description: 
*
*******************************************************************************
* Copyright (C) 2003  Joseph Ruscio  http://csrl.cs.vt.edu
******************************************************************************/
#include <string.h>
#include <stdlib.h>
#include <uck_config.h>
#include <ctypes.h>
#include <heap.h>

typedef uck_hp_elem uck_pq_elem;

struct uck_pq {
  uck_heap_t hp;
};

typedef struct uck_pq* uck_priority_queue_t;

/******************************************************************************
* Name: new_priority_queue()
* Author: Joseph Ruscio
*
* Description:
*
*
*******************************************************************************
* Date         Author            Comments
* ----------   ----------        ----------------------------------------------
* 09/24/2003   jruscio           Function created.
* 08/26/2004   jruscio           Switched to using uck_linklist_t as backing.
* 10/18.2004   jruscio		 Switched to using uck_heap_t as backing.
******************************************************************************/
static inline uck_priority_queue_t 
uck_pq_create(int (*comp_lt)(uck_pq_elem, uck_pq_elem), 
		int(*comp_eq)(uck_pq_elem, uck_pq_elem))
{
  	uck_priority_queue_t pq = malloc(sizeof(struct uck_pq));
 
	/* record the comparator functions */
	/* allocate the heap */
	pq->hp = uck_hp_create(comp_lt, comp_eq, 0);

	return pq;
}

static inline void 
uck_pq_free(uck_priority_queue_t pq)
{
	uck_hp_free(pq->hp);
	free(pq);
}

static inline void 
uck_pq_insert(uck_priority_queue_t pq, uck_pq_elem elem)
{
	uck_hp_insert(pq->hp, elem);
}

static inline uck_pq_elem 
uck_pq_examine_next(uck_priority_queue_t pq)
{
	return uck_hp_examine(pq->hp);
}

static inline uck_pq_elem 
uck_pq_remove_next(uck_priority_queue_t pq)
{
	/* get the next element in the queue */
	return uck_hp_extract(pq->hp);
}

static inline uck_pq_elem 
uck_pq_remove(uck_priority_queue_t pq, uck_pq_elem elem)
{
	return uck_hp_remove(pq->hp, elem);
}

#ifdef DEBUG
static inline void 
uck_pq_dump_list(uck_priority_queue_t pq,  void(*print_elem)(int, uck_pq_elem))
{
	uck_hp_dump_list(pq->hp, print_elem);
}
#endif

#endif
