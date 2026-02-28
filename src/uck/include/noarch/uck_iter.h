/* $Id: uck_iter.h 3579 2005-06-27 21:38:11Z mheffner $ */

#ifndef __UCK_ITER_H__
#define __UCK_ITER_H__

/* types of iterators */
typedef enum { UCK_ITER_FWD, UCK_ITER_REV } uck_iter_type_t;

/* Iterator construction:
 *
 * Each concrete class should expose two methods: *_iter_create() and
 * *_iter_init(). *_iter_init() can be called with an iterator that
 * was created on the stack, while *_iter_create() will dynamically
 * allocate memory for the iterator, initialize it and return it.
 *
 * Stack based iterators should ALWAYS be prefered to heap based ones.
 * Heap based iterators are primarily of interest when some form of persistence
 * is needed.
 */

/* Iterator operations.
 *
 * A similar structure must be defined for any iterator type and
 * assigned to the variable "ops" in the iterator structure.
 *
 * Similar definition would be arrived at with the following change:
 *
 *	typedef <your iterator type> uck_iter_t;
 *
 * but can only be used for a single iterator.
 */
#ifdef THIS_CAN_NOT_BE_USED
struct uck_iterops {
	uck_iter_t*	 (*iterop_next)		(uck_iter_t *it);
	uck_iter_t*	 (*iterop_prev)		(uck_iter_t *it);

	void		 (*iterop_finish)	(uck_iter_t *it);

	uck_iter_t*	 (*iterop_remove)	(uck_iter_t *it);

	void		*(*iterop_data)		(uck_iter_t *it);

	uck_iter_t*	 (*iterop_first)	(uck_iter_t *it);

};
#endif

/* NEXT moves the iterator to the next item in the collection
 * according to the type of traversal in use i.e. calling NEXT on
 * a reverse iterator, moves the iterator to the item previous to the
 * current item
 *
 * NEXT is a cancellation point, should it be called on an iterator
 * pointing to the last item in the traversal order, that iterator
 * will be cancelled (freeing memory if it was dynamically allocated).
 *
 * USEFUL for a loop of the type:
 *
 * for( it = init(it); !ISDONE(it); it = NEXT(it) ){
 * ...
 * }
 *
 * OR
 *
 * it = init(it);
 * while(!ISDONE(it)){
 * ...
 * 	it = NEXT(it);
 * }
 *
 * Args: it = iterator
 * 
 * Returns: iterator
 */
#define UCK_ITER_NEXT(it)	(it)->ops.iterop_next(it)

/* PREV moves the iterator to the previous item in the collection
 * according to the type of traversal in use i.e. calling PREV on
 * a reverse iterator, moves the iterator to the item which comes
 * after the current item
 *
 * XXX: Would PREV be a cancellation point?
 *
 * Args: it = iterator
 * 
 * Returns: iterator
 */
/* #define UCK_ITER_PREV(it)	(it)->ops.iterop_prev(it) */

//#define UCK_ITER_NEXT_SAVE(it)	((it) = UCK_ITER_NEXT(it))
//#define UCK_ITER_PREV_SAVE(it)	((it) = UCK_ITER_PREV(it))

/* FINISH destroys an iterator which was not iterated through a
 * cancellation point, freeing any allocated memory. FINISH can safely
 * be called on stack based iterators, it is up to the iterator
 * implementation to determine whether or not it was dynamically
 * allocated. If the iterator is already canceled -- by a previous
 * FINISH() call or by iterating to the end of the list -- calling
 * FINISH() will have no effect.
 *
 * Args: it = iterator
 * 
 * Returns: void
 */
#define UCK_ITER_FINISH(it)	\
	do{\
		if(NULL != it && NULL != it->ops.iterop_finish){\
			(it)->ops.iterop_finish(it);\
		}\
	}while(0)

/* REMOVE removes the collection element that it points to. If 'd' is
 * not NULL, a pointer to the data is placed in 'd' (a void **). After
 * removing the current element it moves the iterator to the NEXT
 * element.
 *
 * REMOVE is a cancellation point. If called on the last element
 * in the traversal it will FINISH the iterator. Some iterators
 * who are not robust enough to tolerate a REMOVE and continue
 * iteration will always FINISH on a REMOVE
 *
 * As this operation iterates, using it during a looped iteration
 * reccomends the following structure:
 *
 * it = init(it);
 *
 * while(!ISDONE(it)){
 * ...
 * 	if(some_condition(DATA(it))){
 * 		it = REMOVE(it);
 * 		continue;
 * 	}
 *
 * 	it = NEXT(it);
 * }
 *
 * Args: it = iterator, d = void**
 * 
 * Returns: iterator 
 */
#define UCK_ITER_REMOVE(it, d)	(it)->ops.iterop_remove(it, d)

/* DATA returns the data pointed to by the current element
 *
 * Args: it = iterator
 *
 * Returns: void*
 */
#define UCK_ITER_DATA(it)	(it)->ops.iterop_data(it)

/*
 * FIRST resets the iterator to the initial element in the 
 * traversal order. 
 *
 * Args: it = iterator, d = void**
 * 
 * Returns: iterator 
 */
#define UCK_ITER_FIRST(it)	(it)->ops.iterop_first(it)

/* MOVETO removes the collection element
 * that it points to and inserts it into the collection specified by dest.
 * After moving the current element it moves the iterator to the NEXT element.
 * 
 * MOVETO is useful for when one wants to change the collection an element
 * resides in without changing that element's address in memory. In composite
 * data structures where element address is held in an O(1) lookup table, this
 * removes the need to modify the entry in the table.
 *
 * MOVETO is a cancellation point. If called on the last element
 * in the traversal it will FINISH the iterator. Some iterators
 * who are not robust enough to tolerate a MOVETO and continue
 * iteration will always FINISH on a MOVETO 
 *
 * As this operation iterates, using it during a looped iteration
 * reccomends the following structure:
 *
 * it = init(it);
 *
 * while(!ISDONE(it)){
 * ...
 * 	if(some_condition(DATA(it))){
 * 		it = MOVETO(it, other_collection);
 * 		continue;
 * 	}
 *
 * 	it = NEXT(it);
 * }
 *

 * Args: it = iterator, dest = collection reference
 * 
 * Returns: iterator 
 *
 */
#define UCK_ITER_MOVETO(it, dest)	(it)->ops.iterop_moveto((it), dest)

/* ISDONE is a covienence macro that can be called on the return value of
 * a cancellation point to see if the iterator was FINISHed.
 */
#define UCK_ITER_ISDONE(it)	((it) == NULL)

/* FOREACH is a convience macro for the for loop that is used by iterators 90%
 * of the time, this macro can be called by smore specific FOREACH's to ensure 
 * initiation of the iter ... otherwise make sure you have initialized the
 * iterator before calling this generic version
 */
#define UCK_ITER_FOREACH(it) \
	for(; !UCK_ITER_ISDONE(it); it = UCK_ITER_NEXT(it))

#endif /* !__UCK_ITER_H__ */
