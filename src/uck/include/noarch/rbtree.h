/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * Reference: Introduction to Algorithms; Cormen, et. al
 *
 * $Id: rbtree.h 3358 2005-06-10 16:47:57Z jruscio $
 */

#ifndef __RBTREE_H__
#define __RBTREE_H__

/* Header file for Red-Black Tree (see rbtree.c for more info) */

/* Traversal orders. */
typedef enum {
	UCK_RBTREE_PREORDER,
	UCK_RBTREE_POSTORDER,
	UCK_RBTREE_INORDER,
} uck_rbtree_trav_t;	

/*
 * Returns less than, equal to, or greater than zero if
 * 'a' is "less than", "equal to", or "greater than" 'b'.
 */
typedef int (*uck_rbtree_cmp)(const void *a, const void *b);

/*
 * Associative binary operator called when modifications are made
 * to the underlying tree structure. This can be used to update
 * associative properties maintined in the data sections of the
 * nodes.
 */
typedef int (*uck_rbtree_update)(void *root, void *left, void *right);

/*
 * Tri-element compare used as optional searching comparison operator.
 */
typedef int (*uck_rbtree_searchcmp)(const void *root, const void *left,
    const void *right, const void *data);


typedef struct uck_rbtree	*uck_rbtree_t;
typedef struct uck_rbtree_node	*uck_rbtree_node_t;
typedef struct uck_rbtree_iter	*uck_rbtree_iter_t;

uck_rbtree_t	 uck_rbtree_create(uck_rbtree_cmp cmp);
uck_rbtree_t	 uck_rbtree_create_withupdate(uck_rbtree_cmp cmp,
		    uck_rbtree_update up);
void		 uck_rbtree_destroy(uck_rbtree_t rbtree);
void		 uck_rbtree_clear(uck_rbtree_t rbtree);
void		*uck_rbtree_insert(uck_rbtree_t rbtree, void *data);
void		*uck_rbtree_delete(uck_rbtree_t rbtree, void *data);
void		*uck_rbtree_find(uck_rbtree_t rbtree, const void *data);
void		*uck_rbtree_find_withcmp(uck_rbtree_t rbtree,
		    uck_rbtree_searchcmp cmp, void *data);

void		*uck_rbtree_subtree_find(uck_rbtree_t tree,
		    uck_rbtree_searchcmp, const void *, int);

int		 uck_rbtree_nelems(uck_rbtree_t rbtree);
uck_rbtree_iter_t	 uck_rbtree_iter_start(uck_rbtree_t rbtree,
			    uck_rbtree_trav_t order);
uck_rbtree_iter_t	 uck_rbtree_iter_next(uck_rbtree_iter_t iter);
void			*uck_rbtree_iter_data(uck_rbtree_iter_t iter);
void			 uck_rbtree_iter_finish(uck_rbtree_iter_t iter);
void			 uck_rbtree_update_parents(uck_rbtree_t tree,
				void *data, uck_rbtree_searchcmp cmp, 
				uck_rbtree_update up);
void			 uck_rbtree_apply(uck_rbtree_t rbtree,
			    void (*action)(void *), uck_rbtree_trav_t order);
void		*uck_rbtree_min(uck_rbtree_t rbtree);
void		*uck_rbtree_max(uck_rbtree_t rbtree);
void		*uck_rbtree_root(uck_rbtree_t rbtree);


#endif /* !__RBTREE_H__ */
