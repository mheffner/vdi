/*
 * Author(s): Mike Heffner <mheffner@californiadigital.com>,
 * 		Joseph Ruscio <jruscio@californiadigital.com>
 * Reference: Introduction to Algorithms; Cormen, et. al
 *
 * $Id: inttree.h 3416 2005-06-14 20:56:05Z jruscio $
 */

#ifndef __INTTREE_H__
#define __INTTREE_H__

#include <stdint.h>

#include <ctypes.h>

#include "rbtree.h"


/*
 * Typedefs
 */

typedef struct uck_inttree      *uck_inttree_t;
typedef struct uck_inttree_node	*uck_inttree_node_t;
typedef uck_rbtree_iter_t	 uck_inttree_iter_t;
typedef struct uck_inttree_interval* uck_intrvl_t;
typedef void (*uck_inttree_merge)(const void *ins, uck_inttree_t merge_tree);

struct uck_inttree_interval{
	buword_t low;
	buword_t len;
	void *data;
};

/* Traversal orders. */
typedef enum {
	UCK_INTTREE_PREORDER,
	UCK_INTTREE_POSTORDER,
	UCK_INTTREE_INORDER,
} uck_inttree_trav_t;	

/*
 * Prototypes
 */
uck_inttree_t	 uck_inttree_create(int do_merge, uck_inttree_merge);
void		 uck_inttree_destroy(uck_inttree_t inttree);
void		*uck_inttree_insert(uck_inttree_t inttree, buword_t low,
		    buword_t len, void *data);
void		*uck_inttree_delete(uck_inttree_t inttree, buword_t low,
		    buword_t len);
buword_t         uck_inttree_total_length(uck_inttree_t inttree);
void		*uck_inttree_find(uck_inttree_t inttree, buword_t low,
		    buword_t len);
void		*uck_inttree_find_exact(uck_inttree_t inttree, buword_t low,
		    buword_t len);
uck_bool_t	 uck_inttree_find_interval(uck_inttree_t inttree, buword_t low,
		buword_t len, uck_intrvl_t intrvl);
void		 uck_inttree_clear(uck_inttree_t inttree);
int		 uck_inttree_nelems(uck_inttree_t inttree);
void		*uck_inttree_min(uck_inttree_t inttree);
void		*uck_inttree_max(uck_inttree_t inttree);
void		*uck_inttree_root(uck_inttree_t inttree);

/* The iterator interface */
uck_inttree_iter_t	 uck_inttree_iter_start(uck_inttree_t inttree,
			    uck_inttree_trav_t order);
uck_inttree_iter_t	 uck_inttree_iter_next(uck_inttree_iter_t iter);
void			*uck_inttree_iter_data(uck_inttree_iter_t iter);
void			 uck_inttree_iter_finish(uck_inttree_iter_t iter);
void			 uck_inttree_iter_interval(uck_inttree_iter_t iter,
			    buword_t *low, buword_t *len);

/* NOTE: This can seriously hose a tree...only use for merge case? */
void			 uck_inttree_iter_set_data(uck_inttree_iter_t iter,
			    void *data);

#endif /* !__INTTREE_H__ */
