/******************************************************************************
 * File Name: int_data.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   10/24/2004
 * Modified:  $Id: int_data.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: For a detailed module description refer to int_data.h
 * 
 ******************************************************************************
 */
#include <int_data.h>
#include <stdio.h>

/* a in integer comparator for testing */
int 
less_than(void* l1, void* l2)
{ 
	return ( *((int*)l1) < *((int*)l2) ); 
}

int 
eq_to(void* l1, void* l2)
{ 
	return ( *((int*)l1) == *((int*)l2) ); 
}

/* a in integer comparator for functions that require
 * strcmp style comparators
 */
int 
compare(const void* l1, const void* l2)
{ 
	if( *((int*)l1) < *((int*)l2) )
	{
		return -1;
	}
	else if( *((int*)l1) > *((int*)l2) )
	{
		return 1;
	}
	else /* *li == *l2 */
	{
		return 0;
	}
}

/* a in integer printer for debugging the priority queue */
void
print_queue_int(int idx, void* elem)
{ 
	printf("%d = %d\n", idx, *((int*)elem));
}

void
print_int(void* elem)
{ 
	printf("%d\n", *((int*)elem));
}
