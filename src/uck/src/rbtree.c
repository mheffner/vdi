/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * Reference: Introduction to Algorithms; Cormen, et. al
 */

#include <ctypes.h>
__RCSID("$Id: rbtree.c 3358 2005-06-10 16:47:57Z jruscio $");

#include <stdlib.h>
#include <uck_assert.h>

#include "rbtree.h"

/*
 * This is an implementation of a Red-Black Tree with iterator support.
 *
 * This particular implementation is based upon the algorithm in
 * "Introduction to Algorithms" by Cormen, et. al. A red-black tree is
 * a binary tree that maintains its balance, by doing rotations of the
 * tree on insertion and deletion operations, to ensure that set
 * operations take O(lg n) time. The red-black tree records a special
 * indicator (red or black) for each node which it uses to determine
 * when it should rotate parts of the tree.
 *
 * The Red-Black tree maintains the following invariants during operations:
 *
 *	1) Every node is either red or black.
 *	2) The root node is always black.
 *	3) Every leaf (NIL) node is black.
 *	4) If a node is red, then both its children are black.
 *	5) For each node, all paths from the node to descendant leaves
 *	   contain the same number of black nodes.
 */


#define UCK_RBTREE_RED		0
#define UCK_RBTREE_BLACK	1

struct uck_rbtree_node {
	char			 color;
	struct uck_rbtree_node	*left, *right;
	void			*data;

	struct uck_rbtree_node	*p;
};

struct uck_rbtree {
	uck_rbtree_node_t	 root;
	uck_rbtree_node_t	 nil;
	int			 nelems;
	int			 mut_count;	/* mutable count */
	uck_rbtree_cmp		 cmp;
	uck_rbtree_update	 up;
};

struct uck_rbtree_iter {
	uck_rbtree_node_t	 n;
	uck_rbtree_trav_t	 order;
	uck_rbtree_t		 tree;

	enum { UCK_RBTREE_DOWN, UCK_RBTREE_UPLEFT, UCK_RBTREE_UPRIGHT }
				 lastop;
	int			 mut_count;
};

#define RBTREE_UPDATE(up, root, nil)				\
	up((root)->data,				        \
	    (root)->left == nil ? NULL : (root)->left->data,	\
	    (root)->right == nil ? NULL : (root)->right->data)

#define RBTREE_SEARCH_CMP(rbtree, cmp, root, data)			\
	cmp((root)->data,						\
	    (root)->left == rbtree->nil ? NULL : (root)->left->data,	\
	    (root)->right == rbtree->nil ? NULL : (root)->right->data,	\
	    data)


/*
 * Prototypes.
 */
static void			uck_rbtree_insert_fixup(uck_rbtree_t rbtree,
				    uck_rbtree_node_t n);
static void			uck_rbtree_delete_fixup(uck_rbtree_t rbtree,
				    uck_rbtree_node_t x);
static void			uck_rbtree_lrotate(uck_rbtree_t rbtree,
				    uck_rbtree_node_t x);
static void			uck_rbtree_rrotate(uck_rbtree_t rbtree,
				    uck_rbtree_node_t x);
static uck_rbtree_node_t	uck_rbtree_successor(uck_rbtree_t rbtree,
				    uck_rbtree_node_t x);
static uck_rbtree_node_t	uck_rbtree_findnode(uck_rbtree_t rbtree,
				    uck_rbtree_searchcmp cmp,
				    const void *data);
static void			uck_rbtree_apply_rec(uck_rbtree_t rbtree, 
				    uck_rbtree_node_t n, void (*action)(void *),
				    uck_rbtree_trav_t order);
static void			uck_rbtree_clear_rec(uck_rbtree_t rbtree,
				    uck_rbtree_node_t node);

/*
 * Definitions.
 */

/* Create Red-Black Tree with associative binary update operator. */
uck_rbtree_t
uck_rbtree_create_withupdate(uck_rbtree_cmp cmp, uck_rbtree_update up)
{
	uck_rbtree_t t;

	t = (uck_rbtree_t)malloc(sizeof(struct uck_rbtree));
	if (t == NULL)
		return NULL;

	t->nil = (uck_rbtree_node_t)malloc(sizeof(struct uck_rbtree_node));
	if (t->nil == NULL) {
		free(t);
		return NULL;
	}

	t->nil->p = t->nil->left = t->nil->right = t->nil;
	t->nil->data = NULL;
	t->nil->color = UCK_RBTREE_BLACK;

	t->cmp = cmp;
	t->up = up;
	t->root = t->nil;
	t->nelems = 0;
	t->mut_count = 0;

	return t;
}

/* Create basic Red-Black Tree with comparator only. */
uck_rbtree_t
uck_rbtree_create(uck_rbtree_cmp cmp)
{

	return uck_rbtree_create_withupdate(cmp, NULL);
}

/* Clear and free all elements in the tree...also free the tree itself. */
void
uck_rbtree_destroy(uck_rbtree_t rbtree)
{

	uck_rbtree_clear(rbtree);
	free(rbtree->nil);
	free(rbtree);
}

/* Recursive clear function. Much faster than repeated delete operations. */
static void
uck_rbtree_clear_rec(uck_rbtree_t rbtree, uck_rbtree_node_t node)
{

	if (node == rbtree->nil)
		return;

	uck_rbtree_clear_rec(rbtree, node->left);
	uck_rbtree_clear_rec(rbtree, node->right);

	rbtree->nelems--;
	free(node);
}

/* Clear all nodes in the tree and memory associated with them. */
void
uck_rbtree_clear(uck_rbtree_t rbtree)
{

	uck_rbtree_clear_rec(rbtree, rbtree->root);
	rbtree->root = rbtree->nil;
	rbtree->mut_count++;
}

/*
 * Insert an element into the tree. This searches for the correct
 * location to insert an element based upon the binary tree property
 * maintined by the comparator function. After insertion, any red-black
 * tree properties that have been violated are corrected. This uses
 * at most two rotations of the tree nodes to correct.
 */
void *
uck_rbtree_insert(uck_rbtree_t rbtree, void *data)
{
	int r;
	uck_rbtree_node_t node, x, y;

	node = (uck_rbtree_node_t)malloc(sizeof(struct uck_rbtree_node));
	if (node == NULL)
		return NULL;

	node->left = rbtree->nil;
	node->right = rbtree->nil;
	node->p = rbtree->nil;
	node->data = data;
	node->color = UCK_RBTREE_RED;

	y = rbtree->nil;
	x = rbtree->root;
	while (x != rbtree->nil) {
		y = x;
		r = rbtree->cmp(data, x->data);
		if (r <= 0)
			x = x->left;
		else
			x = x->right;
	}

	node->p = y;
	if (y == rbtree->nil)
		rbtree->root = node;
	else if (rbtree->cmp(data, y->data) <= 0)
		y->left = node;
	else
		y->right = node;

	/* Walk back up the tree to the root updating branches along the way. */
	if (rbtree->up != NULL) {
		x = y;
		while (x != rbtree->nil) {
			RBTREE_UPDATE(rbtree->up, x, rbtree->nil);
			x = x->p;
		}
	}

	rbtree->nelems++;
	rbtree->mut_count++;

	/* Correct Red-Black tree violations. */
	uck_rbtree_insert_fixup(rbtree, node);

	assert(rbtree->nil->color == UCK_RBTREE_BLACK);

	return data;
}

/* Corrects Red-Black tree violations caused from insertion. */
static void
uck_rbtree_insert_fixup(uck_rbtree_t rbtree, uck_rbtree_node_t n)
{

	while (n->p->color == UCK_RBTREE_RED) {
		if (n->p == n->p->p->left) {
			if (n->p->p->right->color == UCK_RBTREE_RED) {
				n->p->color = UCK_RBTREE_BLACK;
				n->p->p->right->color = UCK_RBTREE_BLACK;
				n->p->p->color = UCK_RBTREE_RED;
				n = n->p->p;
			} else {
				if (n == n->p->right) {
					n = n->p;
					uck_rbtree_lrotate(rbtree, n);
				}
				n->p->color = UCK_RBTREE_BLACK;
				n->p->p->color = UCK_RBTREE_RED;
				uck_rbtree_rrotate(rbtree, n->p->p);
			}
		} else if (n->p == n->p->p->right) {
			if (n->p->p->left->color == UCK_RBTREE_RED) {
				n->p->color = UCK_RBTREE_BLACK;
				n->p->p->left->color = UCK_RBTREE_BLACK;
				n->p->p->color = UCK_RBTREE_RED;
				n = n->p->p;
			} else {
				if (n == n->p->left) {
					n = n->p;
					uck_rbtree_rrotate(rbtree, n);
				}
				n->p->color = UCK_RBTREE_BLACK;
				n->p->p->color = UCK_RBTREE_RED;
				uck_rbtree_lrotate(rbtree, n->p->p);
			}
		}
	}
	rbtree->root->color = UCK_RBTREE_BLACK;
}

/*
 * Delete a node from the Red-Black tree. This function finds the correct
 * node to delete from the tree (might not be the node containing the data
 * as it searches for the successor node in the tree). After deletion,
 * it fixes any Red-Black tree violations by performing at most three
 * rotations of nodes.
 */
void *
uck_rbtree_delete(uck_rbtree_t rbtree, void *data)
{
	uck_rbtree_node_t x, y, z;
	void *ret;

	z = uck_rbtree_findnode(rbtree, NULL, data);
	if (z == rbtree->nil)
		return NULL;

	ret = z->data;

	if (z->left == rbtree->nil || z->right == rbtree->nil)
		y = z;
	else
		y = uck_rbtree_successor(rbtree, z);

	if (y->left != rbtree->nil)
		x = y->left;
	else
		x = y->right;

	x->p = y->p;

	if (y->p == rbtree->nil)
		rbtree->root = x;
	else if (y == y->p->left)
		y->p->left = x;
	else
		y->p->right = x;

	if (y != z)
		z->data = y->data;

	/* Walk up from y's parent to the root updating nodes along the way...
	 * (this will always pass through the new z)
	 */
	if (rbtree->up != NULL) {
		z = y->p;
		while (z != rbtree->nil) {
			RBTREE_UPDATE(rbtree->up, z, rbtree->nil);
			z = z->p;
		}
	}

	/* Correct any Red-Black tree violations. */
	if (y->color == UCK_RBTREE_BLACK)
		uck_rbtree_delete_fixup(rbtree, x);

	rbtree->nelems--;
	rbtree->mut_count++;
	free(y);

	assert(rbtree->nil->color == UCK_RBTREE_BLACK);

	return ret;
}

/* Correct Red-Black tree violations after a deletion. */
static void
uck_rbtree_delete_fixup(uck_rbtree_t rbtree, uck_rbtree_node_t x)
{
	uck_rbtree_node_t w;

	while (x != rbtree->root && x->color == UCK_RBTREE_BLACK){
		if (x == x->p->left) {
			w = x->p->right;
			if (w->color == UCK_RBTREE_RED) {
				w->color = UCK_RBTREE_BLACK;
				x->p->color = UCK_RBTREE_RED;
				uck_rbtree_lrotate(rbtree, x->p);
				w = x->p->right;
			}
			if (w->left->color == UCK_RBTREE_BLACK &&
			    w->right->color == UCK_RBTREE_BLACK) {
				w->color = UCK_RBTREE_RED;
				x = x->p;
			} else {
				if (w->right->color == UCK_RBTREE_BLACK) {
					w->left->color = UCK_RBTREE_BLACK;
					w->color = UCK_RBTREE_RED;
					uck_rbtree_rrotate(rbtree, w);
					w = x->p->right;
				}
				w->color = x->p->color;
				x->p->color = UCK_RBTREE_BLACK;
				w->right->color = UCK_RBTREE_BLACK;
				uck_rbtree_lrotate(rbtree, x->p);
				x = rbtree->root;
			}
		} else {
			w = x->p->left;
			if (w->color == UCK_RBTREE_RED) {
				w->color = UCK_RBTREE_BLACK;
				x->p->color = UCK_RBTREE_RED;
				uck_rbtree_rrotate(rbtree, x->p);
				w = x->p->left;
			}
			if (w->right->color == UCK_RBTREE_BLACK &&
			    w->left->color == UCK_RBTREE_BLACK) {
				w->color = UCK_RBTREE_RED;
				x = x->p;
			} else {
				if (w->left->color == UCK_RBTREE_BLACK) {
					w->right->color = UCK_RBTREE_BLACK;
					w->color = UCK_RBTREE_RED;
					uck_rbtree_lrotate(rbtree, w);
					w = x->p->left;
				}
				w->color = x->p->color;
				x->p->color = UCK_RBTREE_BLACK;
				w->left->color = UCK_RBTREE_BLACK;
				uck_rbtree_rrotate(rbtree, x->p);
				x = rbtree->root;
			}
		}
	}
	x->color = UCK_RBTREE_BLACK;
}

/* Left-rotate. */
static void
uck_rbtree_lrotate(uck_rbtree_t rbtree, uck_rbtree_node_t x)
{
	uck_rbtree_node_t y;

	y = x->right;
	x->right = y->left;
	if (y->left != rbtree->nil)
		y->left->p = x;
	y->p = x->p;
	if (x->p == rbtree->nil)
		rbtree->root = y;
	else if (x == x->p->left)
		x->p->left = y;
	else
		x->p->right = y;
	y->left = x;
	x->p = y;

	/* Must update lower tree first. */
	if(rbtree->up != NULL){
		RBTREE_UPDATE(rbtree->up, x, rbtree->nil);
		RBTREE_UPDATE(rbtree->up, y, rbtree->nil);
	}
}

/* Right-rotate. */
static void
uck_rbtree_rrotate(uck_rbtree_t rbtree, uck_rbtree_node_t x)
{
	uck_rbtree_node_t y;

	y = x->left;
	x->left = y->right;
	if (y->right != rbtree->nil)
		y->right->p = x;
	y->p = x->p;
	if (x->p == rbtree->nil)
		rbtree->root = y;
	else if (x == x->p->left)
		x->p->left = y;
	else
		x->p->right = y;
	y->right = x;
	x->p = y;

	/* Must update lower tree first. */
	if(rbtree->up != NULL){
		RBTREE_UPDATE(rbtree->up, x, rbtree->nil);
		RBTREE_UPDATE(rbtree->up, y, rbtree->nil);
	}
}

static uck_rbtree_node_t
uck_rbtree_successor(uck_rbtree_t rbtree, uck_rbtree_node_t x)
{
	uck_rbtree_node_t y;

	if (x->right != rbtree->nil) {
		x = x->right;
		while (x->left != rbtree->nil)
			x = x->left;
		return x;
	}

	y = x->p;
	while (y != rbtree->nil && x == y->right) {
		x = y;
		y = y->p;
	}

	return y;
}

static uck_rbtree_node_t
uck_rbtree_findnode_withroot(uck_rbtree_t rbtree, uck_rbtree_searchcmp cmp,
		const void *data, uck_rbtree_node_t root)
{
	uck_rbtree_node_t tmp;
	int r;

	for (tmp = root; tmp != rbtree->nil;) {
		if (cmp == NULL)
			r = rbtree->cmp(data, tmp->data);
		else
			r = RBTREE_SEARCH_CMP(rbtree, cmp, tmp, data);
		if (r == 0)
			break;
		else if (r < 0)
			tmp = tmp->left;
		else
			tmp = tmp->right;
	}

	return tmp;
}


static uck_rbtree_node_t
uck_rbtree_findnode(uck_rbtree_t rbtree, uck_rbtree_searchcmp cmp,
		const void *data)
{
	return uck_rbtree_findnode_withroot(rbtree, cmp, data, rbtree->root);
}

/* Search for the element matching "data". Return value and argument aren't
 * necessarily the same -- depends on comparator function.
 */
void *
uck_rbtree_find(uck_rbtree_t rbtree, const void *data)
{
	uck_rbtree_node_t n;

	n = uck_rbtree_findnode(rbtree, NULL, data);
	return n == rbtree->nil ? NULL : n->data;
}

/* This function finds a match at the sub-tree rooted in the tree node that
 * matches the passed in node, provides for overriding the default
 * search method and for ignoring the root of the subtree
 */
void *
uck_rbtree_subtree_find(uck_rbtree_t rbtree,
		uck_rbtree_searchcmp cmp, const void *data,
		int match_root)
{
	uck_rbtree_node_t root, n;

	/* find the root first */
	root = uck_rbtree_findnode(rbtree, cmp, data);

	if(rbtree->nil == root)
		return NULL;

	if(match_root)
	{
		return uck_rbtree_findnode_withroot(rbtree, cmp, data, root);
	} else {

		/* check the left subtree first */
		n = uck_rbtree_findnode_withroot(rbtree, cmp, data, root->left);

		if(n == rbtree->nil ){
			n = uck_rbtree_findnode_withroot(rbtree, cmp, data,
					root->right);
		}

		return (n == rbtree->nil) ? NULL : n->data ;
	}
}

/* Used for overriding the default comparison method */
void *
uck_rbtree_find_withcmp(uck_rbtree_t rbtree, uck_rbtree_searchcmp cmp,
		void *data)
{
	uck_rbtree_node_t n;

	n = uck_rbtree_findnode(rbtree, cmp, data);
	return n == rbtree->nil ? NULL : n->data;
}

/* Start an iteration of the tree using the given traversal order. */
uck_rbtree_iter_t
uck_rbtree_iter_start(uck_rbtree_t rbtree, uck_rbtree_trav_t order)
{
	uck_rbtree_iter_t ti;

	if (rbtree->nelems == 0)
		return NULL;

	ti = (uck_rbtree_iter_t)malloc(sizeof(struct uck_rbtree_iter));
	if (ti == NULL)
		return NULL;

	ti->order = order;
	ti->mut_count = rbtree->mut_count;
	ti->n = rbtree->root;
	ti->tree = rbtree;
	ti->lastop = UCK_RBTREE_DOWN;

	return uck_rbtree_iter_next(ti);
}

/* Return the next iterator in the current traversal. (NULL at end) */
uck_rbtree_iter_t
uck_rbtree_iter_next(uck_rbtree_iter_t iter)
{
	uck_rbtree_node_t tmp;
	uck_rbtree_node_t nil;

	assert(iter->mut_count == iter->tree->mut_count);
	assert(iter->order == UCK_RBTREE_INORDER);

	nil = iter->tree->nil;
	tmp = iter->n;
	if (tmp != nil) {
		switch (iter->order) {
		case UCK_RBTREE_INORDER:
			/* If going down... */
			if (iter->lastop == UCK_RBTREE_DOWN) {
				if (tmp->left != nil) {
					while (tmp->left != nil)
						tmp = tmp->left;
					/* move down right or up */
					iter->lastop = UCK_RBTREE_UPLEFT;
				} else
					/* visit current, fake going up */
					iter->lastop = UCK_RBTREE_UPLEFT;
			} else if (iter->lastop == UCK_RBTREE_UPLEFT) {
				if (tmp->right != nil) {
					/* find smallest on right side */
					tmp = tmp->right;
					while (tmp->left != nil)
						tmp = tmp->left;
					iter->lastop = 
					    tmp->right == nil ?
					    UCK_RBTREE_UPRIGHT :
					    UCK_RBTREE_UPLEFT;
				} else if (tmp->left == nil) {
					if (tmp->p != nil) {
						iter->lastop =
						    tmp->p->left == tmp &&
						    tmp->p->right != nil?
						    UCK_RBTREE_UPLEFT :
						    UCK_RBTREE_UPRIGHT;
					}

					/* already been here ...move up */
					tmp = tmp->p;
				} else
					iter->lastop = UCK_RBTREE_UPRIGHT;
			} else if (iter->lastop == UCK_RBTREE_UPRIGHT) {
				while (tmp->p != nil && tmp->p->right == tmp)
					tmp = tmp->p;
				if (tmp->p != nil)
					iter->lastop = 
					    tmp->p->right == nil ?
					    UCK_RBTREE_UPRIGHT :
					    UCK_RBTREE_UPLEFT;
				tmp = tmp->p;
			}
			break;

		default:
			abort();
			break;

		}
	}

	iter->n = tmp;

	if (tmp == nil) {
		free(iter);
		return NULL;
	}

	return iter;
}

/* Free an iterator that has not reached the end of the traversal. */
void
uck_rbtree_iter_finish(uck_rbtree_iter_t iter)
{

	free(iter);
}

static void
uck_rbtree_apply_rec(uck_rbtree_t rbtree, uck_rbtree_node_t n,
    void (*action)(void *), uck_rbtree_trav_t order)
{

	if (n == rbtree->nil)
		return;

	if (order == UCK_RBTREE_PREORDER){
		action(n->data);
	}

	uck_rbtree_apply_rec(rbtree, n->left, action, order);

	if (order == UCK_RBTREE_INORDER){
		action(n->data);
	}

	uck_rbtree_apply_rec(rbtree, n->right, action, order);

	if (order == UCK_RBTREE_POSTORDER){
		action(n->data);
	}
}

/* Recursively apply 'action' based upon the traversal 'order'. */
void
uck_rbtree_apply(uck_rbtree_t rbtree, void (*action)(void *),
		uck_rbtree_trav_t order)
{

	uck_rbtree_apply_rec(rbtree, rbtree->root, action, order);
}

void  uck_rbtree_update_parents(uck_rbtree_t tree, void *data,
		uck_rbtree_searchcmp cmp, uck_rbtree_update up)
{
	uck_rbtree_node_t x, nil;

	nil = tree->nil;
	x = uck_rbtree_findnode(tree, cmp, data);

	do{
		x = x->p;
	}while( x != nil && RBTREE_UPDATE(up, x, nil));
}

void *
uck_rbtree_iter_data(uck_rbtree_iter_t iter)
{

	return iter->n->data;
}

int
uck_rbtree_nelems(uck_rbtree_t rbtree)
{

	return rbtree->nelems;
}

/* Find the min. */
void *
uck_rbtree_min(uck_rbtree_t rbtree)
{
	uck_rbtree_node_t n;

	if (rbtree->root == rbtree->nil)
		return NULL;

	n = rbtree->root;
	while (n->left != rbtree->nil)
		n = n->left;

	return n->data;
}

/* Find the max. */
void *
uck_rbtree_max(uck_rbtree_t rbtree)
{
	uck_rbtree_node_t n;

	if (rbtree->root == rbtree->nil)
		return NULL;

	n = rbtree->root;
	while (n->right != rbtree->nil)
		n = n->right;

	return n->data;
}

void *
uck_rbtree_root(uck_rbtree_t rbtree)
{

	return rbtree->root == rbtree->nil ? NULL : rbtree->root->data;
}
