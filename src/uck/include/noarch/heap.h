#ifndef HEAP_H
#define HEAP_H
/******************************************************************************
 * File Name: heap.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   10/17/2004
 * Modified:  $Id: heap.h 700 2004-12-07 16:25:51Z mheffner $
 *
 * Description: 
 *
 ******************************************************************************
 */

typedef void* uck_hp_elem;

struct uck_heap
{
	long max_size;
	long heap_size;
	uck_hp_elem *heap;
  	int (*comp_lt)(uck_hp_elem, uck_hp_elem);
 	int (*comp_eq)(uck_hp_elem, uck_hp_elem);
};

typedef struct uck_heap* uck_heap_t;

uck_heap_t uck_hp_create(int (*comp_lt)(uck_hp_elem, uck_hp_elem), 
		int(*comp_eq)(uck_hp_elem, uck_hp_elem), int);

void uck_hp_free(uck_heap_t);

void uck_hp_insert(uck_heap_t, uck_hp_elem);
uck_hp_elem uck_hp_extract(uck_heap_t);
uck_hp_elem uck_hp_examine(uck_heap_t);
uck_hp_elem uck_hp_remove(uck_heap_t, uck_hp_elem);
void uck_hp_dump_list(uck_heap_t,  void(*print_elem)(int, uck_hp_elem));


#endif /* HEAP_H */
