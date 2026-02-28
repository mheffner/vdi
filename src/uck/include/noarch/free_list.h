/******************************************************************************
 * File Name: free_list.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   10/31/2004
 * Modified:  $Id: free_list.h 2109 2005-04-05 01:40:18Z jruscio $
 *
 * Description: This is a structure that can take any pieces of allocated
 * data and store it until an appropriate time where it may be free()'d.
 * If one intends to use the free_list to store chunks for reuse, then it 
 * is up to the user to ensure they only place chunks of that certain 
 * size in the list, as free_list is non-discriminatory.
 *
 ******************************************************************************
 */
#ifndef FREE_LIST_H
#define FREE_LIST_H
#include <stdlib.h>

struct uck_freelist_entry
{
	struct uck_freelist_entry *next;
};

typedef struct uck_freelist_entry * uck_freelist_iter_t;

struct uck_freelist
{
	uck_freelist_iter_t head;
};

typedef struct uck_freelist* uck_freelist_t;

static inline uck_freelist_t
uck_fl_create(void)
{
	uck_freelist_t fl;

	fl = malloc(sizeof(*fl));
	fl->head = NULL;

	return fl;
}

static inline void
uck_fl_push(uck_freelist_t fl, void *chunk)
{
	if(fl->head == NULL)
	{
		((uck_freelist_iter_t)(chunk))->next = NULL;
	}
	else
	{
		((uck_freelist_iter_t)(chunk))->next = fl->head;
	}

	fl->head = chunk;
}

static inline void*
uck_fl_pop(uck_freelist_t fl)
{
	uck_freelist_iter_t tmp;

	if(fl->head == NULL)
	{
		return NULL;
	}

	tmp = fl->head;
	fl->head = fl->head->next;
	return tmp;
}

static inline void
uck_fl_garbage_collect(uck_freelist_t fl)
{
	void *gc = NULL;

	if(fl == NULL)
		return;

	while( (gc = uck_fl_pop(fl)) != NULL)
	{
		free(gc);
	}
}
#endif /* FREE_LIST_H */
