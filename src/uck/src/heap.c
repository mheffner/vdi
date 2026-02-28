/******************************************************************************
 * File Name: heap.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   10/17/2004
 * Modified:  $Id: heap.c 2322 2005-04-19 02:29:10Z jruscio $
 * 
 * Description: For a detailed module description refer to heap.h
 * 
 ******************************************************************************
 */

#include <ctypes.h>
__RCSID("$Id: heap.c 2322 2005-04-19 02:29:10Z jruscio $");

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <uck_config.h>
#include <uck_assert.h>
#include <logger.h>
#include <heap.h>

#define INITIAL_MAX_SIZE 8192

#define PARENT(i) ((i)>>1)
#define LEFT(i)   ((i)<<1)
#define RIGHT(i)  (((i)<<1) + 1)
//#define LAST_IDX(hp) ((hp)->heap_size - 1)

/******************************************************************************
 * Name: 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/17/2004
 * Description:
 *
 ******************************************************************************
 */
uck_heap_t
uck_hp_create(int (*comp_lt)(uck_hp_elem, uck_hp_elem), 
		int(*comp_eq)(uck_hp_elem, uck_hp_elem), int reserved)
{
	uck_heap_t heap;
	long max_size;

	heap = malloc(sizeof(struct uck_heap));

	max_size = (reserved == 0) ? INITIAL_MAX_SIZE : reserved;
	heap->heap = malloc(max_size*sizeof(uck_hp_elem));
	
	heap->max_size = max_size;
	heap->heap_size = 0;
	
	heap->comp_lt = comp_lt;
	heap->comp_eq = comp_eq;

	return heap;
}

void
uck_hp_free(uck_heap_t hp)
{
	free(hp->heap);
	free(hp);
}

/******************************************************************************
 * Name: 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/17/2004
 * Description:
 *
 ******************************************************************************
 */
static void
uck_hp_expand(uck_heap_t hp)
{
	uck_hp_elem *new_heap;

	/* for now increase exponentially by power of 2 */
	lprintf(LGENR, "Expanding heap from %ld to %ld\n", hp->max_size,
			hp->max_size<<1);
	hp->max_size <<= 1;
	new_heap = malloc(hp->max_size*sizeof(uck_hp_elem));

	memcpy((new_heap+1), (hp->heap+1),
			hp->heap_size*sizeof(uck_hp_elem));

	free(hp->heap);
	hp->heap = new_heap;
}

static void
uck_hp_heapify(uck_heap_t hp, long i)
{
	long l, r, largest;
	uck_hp_elem tmp;

	l = LEFT(i);
	r = RIGHT(i);

	if( (l <= hp->heap_size) && !hp->comp_lt(hp->heap[i], hp->heap[l]))
		largest = l;
	else
		largest = i;

	if( (r <= hp->heap_size) && !hp->comp_lt(hp->heap[largest], hp->heap[r]))
		largest = r;

	if(largest != i)
	{
		tmp = hp->heap[i];
		hp->heap[i] = hp->heap[largest];
		hp->heap[largest] = tmp;

		uck_hp_heapify(hp, largest);
	}
}

/******************************************************************************
 * Name: 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/17/2004
 * Description:
 *
 ******************************************************************************
 */
void
uck_hp_insert(uck_heap_t hp, uck_hp_elem elem)
{
	long i;
	uck_hp_elem tmp;

	/* check if we need to expand */
	if(hp->heap_size == hp->max_size)
	{
		uck_hp_expand(hp);
		assert(hp->heap_size < hp->max_size);
	}
	
	hp->heap_size++;
	
	if(hp->heap_size == 1)
	{
		hp->heap[1] = elem;
		return;
	}

	/* now insert the beastie */
	i = hp->heap_size; //LAST_IDX(hp);
	hp->heap[i] = elem;

	while( i!=1  && !hp->comp_lt(hp->heap[PARENT(i)], hp->heap[i]))
	{
		tmp = hp->heap[PARENT(i)];
		hp->heap[PARENT(i)] = hp->heap[i];
		hp->heap[i] = tmp;
		
		i = PARENT(i);
	}
}

/******************************************************************************
 * Name: 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/17/2004
 * Description:
 *
 ******************************************************************************
 */

uck_hp_elem
uck_hp_examine(uck_heap_t hp)
{
	if(hp->heap_size == 0)
		return NULL;

	return hp->heap[1];
}

uck_hp_elem
uck_hp_extract(uck_heap_t hp)
{
	uck_hp_elem elem;

	if(hp->heap_size == 0)
		return NULL;
	
	/* get a copy of the max valued elem */
	elem = hp->heap[1];

	/* set up for heapify */
	hp->heap[1] = hp->heap[hp->heap_size];
	hp->heap[hp->heap_size] = NULL;
	hp->heap_size--;

	uck_hp_heapify(hp, 1);

	/* now return extracted element */
	return elem;
}



/******************************************************************************
 * Name: 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/17/2004
 * Description:Finds the specified element, removes it from the heap, 
 * and restores the heap property. This is an O(n) operation and should
 * only be used if there is NO WAY to permit the element in question to 
 * percolate up through the heap and ignore it when it comes off the
 * top
 ******************************************************************************
 */

uck_hp_elem 
uck_hp_remove(uck_heap_t hp, uck_hp_elem elem)
{
	long i;
	uck_hp_elem ret;
	
	for(i=1; i <= hp->heap_size; i++)
	{
		if(hp->comp_eq(hp->heap[i], elem))
		{
			ret = hp->heap[i];

			/* now restore the heap property */
			hp->heap[i] = hp->heap[hp->heap_size];
			hp->heap[hp->heap_size] = NULL;
			hp->heap_size--;
			uck_hp_heapify(hp, i);

			return ret;
		}
	}

	/* guess it wasn't there */
	return NULL;
}

#ifdef DEBUG
void 
uck_hp_dump_list(uck_heap_t hp,  void(*print_elem)(int, uck_hp_elem))
{
	int i;

	for(i=1; i<=hp->heap_size; i++)
		print_elem(i, hp->heap[i]);
}
#endif
