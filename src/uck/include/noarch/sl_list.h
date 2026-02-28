/******************************************************************************
 * File Name: sl_list.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   10/31/2004
 * Modified:  $Id: sl_list.h 976 2005-01-24 17:25:29Z mheffner $
 *
 * Description: 
 *
 ******************************************************************************
 */
#ifndef SL_LIST_H
#define SL_LIST_H
/*
 * Generic "Add Tail" method for a singly linked list. Requires
 * an element "next" which holds the pointer to the next element.
 */
#define SLIST_ADD_TAIL(elem, head, tail)		\
do {							\
	if ((tail) != NULL)				\
		(tail)->next = elem;			\
	tail = elem;					\
	if ((head) == NULL)				\
		head = elem;				\
	(elem)->next = NULL;				\
} while (0)

#define SLIST_ADD_HEAD(elem, head, tail)		\
do {							\
	(elem)->next = head;				\
	head = elem;					\
	if ((tail) == NULL)				\
		tail = elem;				\
} while (0)

#define SLIST_POP_HEAD(elem, head, tail)		\
do {							\
	elem = head;					\
	if ((elem) != NULL) {				\
		head = (elem)->next;			\
		(elem)->next = NULL;			\
		if ((tail) == (elem))			\
			tail = NULL;			\
	}						\
} while (0)

#endif /* SL_LIST_H */
