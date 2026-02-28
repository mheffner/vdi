/******************************************************************************
 * File Name: uck_list_iter.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   6/15/2005
 *
 * Description: Constructor for the different list iterators
 *
 ******************************************************************************
 */
#ifndef UCK_LIST_ITER_H
#define UCK_LIST_ITER_H

#include <uck_iter.h>
#include <linklist.h>

typedef struct uck_list_iter uck_li_t;

struct uck_li_ops {
	uck_li_t*	 (*iterop_next)		(uck_li_t *it);
	uck_li_t*	 (*iterop_prev)		(uck_li_t *it);

	void		 (*iterop_finish)	(uck_li_t *it);

	uck_li_t*	 (*iterop_remove)	(uck_li_t *it, void **data);

	void*		 (*iterop_data)		(uck_li_t *it);

	uck_li_t*	 (*iterop_first)	(uck_li_t *it);
	uck_li_t*   	 (*iterop_moveto)	(uck_li_t *it,
						    uck_linklist_t ll);
};

struct uck_list_iter{
	uck_linklist_t		ll;
	uck_linklist_entry_t	index;
	uck_bool_t		alloc;
	struct uck_li_ops	ops;
};

uck_li_t*	uck_list_iter_init(uck_linklist_t ll, uck_iter_type_t type,
		    uck_li_t *li);
uck_li_t*	uck_list_iter_create(uck_linklist_t ll, uck_iter_type_t type);

/* Move this into common iter API later. */
#define UCK_LI_ISDONE_STATIC(li)	((li)->index == NULL)

#define UCK_LI_FOREACH_FWD_STATIC(ll, li)				\
	for (uck_list_iter_init(ll, UCK_ITER_FWD, &li);			\
	     !UCK_LI_ISDONE_STATIC(&li);				\
	     UCK_ITER_NEXT(&li))

#define UCK_LI_FOREACH_REV_STATIC(ll, li)				\
	for (uck_list_iter_init(ll, UCK_ITER_REV, &li);			\
	     !UCK_LI_ISDONE_STATIC(&li);				\
	     UCK_ITER_NEXT(&li))

#define UCK_LI_FOREACH_FWD(ll, li)					\
	for (li = uck_list_iter_create(ll, UCK_ITER_FWD);		\
	     !UCK_ITER_ISDONE(li);					\
	     li = UCK_ITER_NEXT(li))

#define UCK_LI_FOREACH_REV(ll, li)					\
	for (li = uck_list_iter_create(ll, UCK_ITER_REV);		\
	     !UCK_ITER_ISDONE(li);					\
	     li = UCK_ITER_NEXT(li))


#endif /* UCK_LIST_ITER_H */
