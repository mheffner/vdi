/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * Reference: Introduction to Algorithms; Cormen, et. al
 */

#include <ctypes.h>
__RCSID("$Id: inttree.c 3642 2005-06-30 19:13:48Z jruscio $");

#include <uck_assert.h>
#include <stdlib.h>
#include <stdint.h>
#include <uck_assert.h>
#include <uck_config.h>
#include <logger.h>

#include "inttree.h"

typedef enum{ NONE, PARTIAL_LT, COVERS, PARTIAL_GT, ENCLOSED}
uck_inttree_ovrlp_type_t;

struct uck_inttree {
	uck_rbtree_t rbtree;
	int merge_overlap; /* Does this tree merge overlapping intervals */
	uck_inttree_merge merge;
	buword_t total_len; /* combined length of all intervals in the tree */
};

struct uck_inttree_node {
	buword_t low, len, max;
	void *data;
};

#define DATA_HIGH(data) ((data)->low + (data)->len)

/*
 * Prototypes.
 */
static int		 uck_inttree_cmp(const void *a, const void *b);
static int		 uck_inttree_search_cmp(const void *root,
			    const void *left, const void *right,
			    const void *data);
static int		 uck_inttree_update(void *root, void *left,
			    void *right);
static void		 uck_inttree_freenode(void *n);
static uck_inttree_node_t	uck_inttree_create_node(buword_t low,
				    buword_t len, void *data);
static void		*uck_inttree_insert_with_overlap(uck_inttree_t inttree,
			    uck_inttree_node_t n);
static void		*uck_inttree_insert_merge_overlap(
			    uck_inttree_t inttree, uck_inttree_node_t n);
static void* uck_inttree_internal_insert(uck_inttree_t inttree,
		uck_inttree_node_t n);


uck_inttree_t
uck_inttree_create(int do_merge, uck_inttree_merge merge)
{
	uck_inttree_t inttree;

	inttree = calloc(1, sizeof(*inttree));

	/* is this a merging tree */
	inttree->merge_overlap = do_merge;

	/* is there a hook for merging void *'s */
	inttree->merge = merge;

	inttree->rbtree = uck_rbtree_create_withupdate(uck_inttree_cmp,
	    uck_inttree_update);

	inttree->total_len = 0;

	return inttree;
}

static void
uck_inttree_freenode(void *n)
{

	free((uck_inttree_node_t)n);
}

void
uck_inttree_destroy(uck_inttree_t inttree)
{

	uck_rbtree_apply(inttree->rbtree, uck_inttree_freenode,
			UCK_RBTREE_INORDER);
	uck_rbtree_destroy(inttree->rbtree);
	free(inttree);
}

buword_t
uck_inttree_total_length(uck_inttree_t inttree)
{
	return (inttree->total_len);
}



static int
uck_inttree_cmp(const void *a, const void *b)
{
	uck_inttree_node_t _a = (uck_inttree_node_t)a;
	uck_inttree_node_t _b = (uck_inttree_node_t)b;

	/* We can't simply do _a->low - _b->low because of type size diffs.
	 * Additionally, we differentiate two intervals with the same
	 * low by also comparing the "len" field. Therefore, two intervals
	 * are exact if both _a->low == _b->low and _a->len == _b->len.
	 */
	return (_a->low < _b->low ? -1 :
	    (_a->low > _b->low ? 1 :
		(_a->len < _b->len ? -1 : (_a->len > _b->len ? 1 : 0))));
}

/* comparator for detecting partially overlapping intervals when inserting 
 * On an insert, two abutting intervals "overlap" since they will be merged
 */
static int
uck_inttree_search_cmp_partial_insert(const void *root, const void *left,
		const void *right __argunused, const void *data)
{
	uck_inttree_node_t _root = (uck_inttree_node_t)root;
	uck_inttree_node_t _left = (uck_inttree_node_t)left;
	uck_inttree_node_t _data = (uck_inttree_node_t)data;

	/* Test for any overlap, partial or complete. */
	if ((DATA_HIGH(_data) >= _root->low
				&& DATA_HIGH(_data) <= DATA_HIGH(_root))
			|| ( DATA_HIGH(_root) >= _data->low
				&& DATA_HIGH(_root) <= DATA_HIGH(_data))
			|| ( DATA_HIGH(_root) >= DATA_HIGH(_data)
				&& _root->low <= _data->low)
			|| ( DATA_HIGH(_data) >= DATA_HIGH(_root)
				&& _data->low <= _root->low)

			){
		return 0;
	}

	/* Test on right and left. */
	if (_left != NULL && _left->max >= _data->low)
		return -1;
	else
		return 1;
}

/* comparator for detecting partially overlapping intervals when deleting*/
static int
uck_inttree_search_cmp_partial_delete(const void *root, const void *left,
		const void *right __argunused, const void *data)
{
	uck_inttree_node_t _root = (uck_inttree_node_t)root;
	uck_inttree_node_t _left = (uck_inttree_node_t)left;
	uck_inttree_node_t _data = (uck_inttree_node_t)data;

	/* Test for any partial overlap. */
	if ((DATA_HIGH(_data) > _root->low
				&& DATA_HIGH(_data) <= DATA_HIGH(_root))
			|| ( DATA_HIGH(_root) > _data->low
				&& DATA_HIGH(_root) <= DATA_HIGH(_data))
			){
		return 0;
	}

	/* Test on right and left. */
	if (_left != NULL && _left->max >= _data->low)
		return -1;
	else
		return 1;
}

/* comparator for detecting completely enclosing intervals */
static int
uck_inttree_search_cmp(const void *root, const void *left,
		const void *right __argunused, const void *data)
{
	uck_inttree_node_t _root = (uck_inttree_node_t)root;
	uck_inttree_node_t _left = (uck_inttree_node_t)left;
	uck_inttree_node_t _data = (uck_inttree_node_t)data;

	/* Test overlap. */
	if (_data->low >= _root->low &&
	    (_data->low + _data->len) <= (_root->low + _root->len))
		return 0;

	/* Test on right and left. */
	if (_left != NULL && _left->max >= _data->low)
		return -1;
	else
		return 1;
}

static int
uck_inttree_update(void *root, void *left, void *right)
{
	uck_inttree_node_t _root = (uck_inttree_node_t)root;
	uck_inttree_node_t _left = (uck_inttree_node_t)left;
	uck_inttree_node_t _right = (uck_inttree_node_t)right;
	buword_t max;

	max = _root->low + _root->len;
	if (_left != NULL && _left->max > max)
		max = _left->max;
	if (_right != NULL && _right->max > max)
		max = _right->max;

	_root->max = max;

	return TRUE;
}

#if 0
static int
uck_inttree_fix_max(void *root, void *left, void *right)
{
	uck_inttree_node_t _root = (uck_inttree_node_t)root;
	uck_inttree_node_t _left = (uck_inttree_node_t)left;
	uck_inttree_node_t _right = (uck_inttree_node_t)right;

	if(_left != NULL && _root->max < _left->max){
		_root->max = _left->max;
		return  TRUE;
	} else if(_right != NULL && _root->max < _right->max){
		_root->max = _right->max;
		return TRUE;
	} else {
		return FALSE;
	}
}
#endif

static uck_inttree_node_t
uck_inttree_create_node(buword_t low, buword_t len, void *data)
{
	uck_inttree_node_t n;

	n = malloc(sizeof(*n));

	if (n == NULL)
		return NULL;

	/* create a new node */
	n->low = low;
	n->len = len;
	n->max = n->low + n->len;
	n->data = data;

	return n;
}

static void
uck_inttree_free_node(uck_inttree_node_t n)
{
	assert(NULL != n);
	free(n);
}

static void *
uck_inttree_insert_with_overlap(uck_inttree_t inttree, uck_inttree_node_t n)
{
	uck_inttree_node_t n2;

	inttree->total_len += n->len;
	assert(uck_rbtree_find(inttree->rbtree, n) == NULL);

	n2 = uck_rbtree_insert(inttree->rbtree, n);
	if (n2 == NULL) {
		free(n);
		return NULL;
	}

	return n->data;
}

static uck_inttree_ovrlp_type_t
uck_inttree_overlap_type(uck_inttree_node_t n_old, uck_inttree_node_t n_new)
{
	/* Overlap types:
	 * NONE: duh ...
	 * PARTIAL_LT: part of n_old is less than n_new->low
	 * COVERS: n_old is a superset of n_new
	 * PARTIAL_GT: part of n_old os greater than DATA_HIGH(n_new)
	 * ENCLOSED: n_old is a subset of n_new
	 */

	if( (n_old->low > DATA_HIGH(n_new))
			|| (DATA_HIGH(n_old) < n_new->low))
		return NONE;

	/* there is overlap */

	if( n_old->low < n_new->low ){

		if(DATA_HIGH(n_old) > DATA_HIGH(n_new))
			return COVERS;
		else /* (DATA_HIGH(n_old) <= DATA_HIGH(n_new)) */
			return PARTIAL_LT;

	} else if(n_old->low > n_new->low){

		if(DATA_HIGH(n_old) >= DATA_HIGH(n_new))
			return PARTIAL_GT;
		else /* (DATA_HIGH(n_old) < DATA_HIGH(n_new)) */
			return ENCLOSED;

	} else /* (n_old->low == n_new->low) */ {

		if(DATA_HIGH(n_old) <= DATA_HIGH(n_new))
			return ENCLOSED;
		else /* DATA_HIGH(n_old) > DATA_HIGH(n_new) */
			return COVERS;
	}

	assert(0);
	return -1;
}

static uck_inttree_t
uck_inttree_merge_enclosed(uck_inttree_t inttree, uck_inttree_node_t n_ins,
		uck_inttree_node_t *n_lt, uck_inttree_node_t *n_gt,
		uck_inttree_node_t* n_cov)
{
	uck_inttree_t del_tree;
	uck_inttree_node_t n_ovr, n_del;

	/* if we need to provide the user with a sorted list of all the 
	 * intervals that were overlapped by the new one and are being 
	 * merged. What's the easiest way to sort a list of intervals?
	 * ... wait for it ... an interval tree!
	 */
	del_tree = uck_inttree_create(FALSE, NULL);

	*n_cov = *n_lt = *n_gt = NULL;

	while( NULL != (n_ovr = uck_rbtree_find_withcmp(inttree->rbtree,
					uck_inttree_search_cmp_partial_insert,
					n_ins))){

		/* track the corner cases */
		switch(uck_inttree_overlap_type(n_ovr, n_ins)){
			case ENCLOSED:
				break;

			case COVERS:
				*n_cov = n_ovr;
				break;

			case PARTIAL_GT:
				*n_gt = n_ovr;
				break;

			case PARTIAL_LT:
				*n_lt = n_ovr;
				break;

			default:
				assert(0);
				exit(1);
				break;
		}

		/* remove it from this tree */
		n_del = uck_rbtree_delete(inttree->rbtree, n_ovr);
		assert(n_del == n_ovr);

		inttree->total_len -= n_del->len;

		/* put it in the del_tree */
		uck_inttree_internal_insert(del_tree, n_ovr);
	}

	return del_tree;
}

static void *
uck_inttree_insert_merge_overlap(uck_inttree_t inttree, uck_inttree_node_t n)
{
	uck_inttree_node_t n_gt, n_ovr, n_lt, n_cov;
	uck_inttree_t del_tree;

	n_lt = n_gt = n_ovr = NULL;

	/* see if it overlaps a node */
	n_ovr = uck_rbtree_find_withcmp(inttree->rbtree,
			uck_inttree_search_cmp_partial_insert, n);

	if(NULL == n_ovr){
		goto exit;
	}

	/* remove all overlapping nodes */
	del_tree = uck_inttree_merge_enclosed(inttree, n, &n_lt, &n_gt, &n_cov);

	/* let the user process them if he wants to */
	if(NULL != inttree->merge){
		inttree->merge(n->data, del_tree);
	}

	/* Merge the intervals at our level */
	if(NULL != n_cov){
		assert(NULL == n_lt && NULL == n_gt);
		n->len = n_cov->len;
		n->low = n_cov->low;
	} else {

		if(NULL != n_gt){
			n->len += ((n_gt->low + n_gt->len) - (n->low + n->len));
		}

		if(NULL != n_lt){
			n->len += (n->low - n_lt->low);
			n->low = n_lt->low;
		}
	}

	/* fix the max */
	n->max = n->low + n->len;

	/* free all the resources */
	uck_inttree_destroy(del_tree);

exit:
	/* insert n */
	return uck_inttree_insert_with_overlap(inttree, n);
}

static void*
uck_inttree_internal_insert(uck_inttree_t inttree, uck_inttree_node_t n)
{
	return (inttree->merge_overlap)
		? uck_inttree_insert_merge_overlap(inttree, n)
		: uck_inttree_insert_with_overlap(inttree, n);
}

void *
uck_inttree_insert(uck_inttree_t inttree, buword_t low, buword_t len,
		void *data)
{
	uck_inttree_node_t n;

	n = uck_inttree_create_node(low, len, data);

	return uck_inttree_internal_insert(inttree, n);
}

static void *
uck_inttree_delete_overlap(uck_inttree_t inttree, buword_t low, buword_t len)
{
	struct uck_inttree_node n;
	uck_inttree_node_t nptr;
	void *data;

	n.low = low;
	n.len = len;
	n.max = low + len;

	nptr = uck_rbtree_delete(inttree->rbtree, &n);
	if (nptr == NULL)
		return NULL;

	data = nptr->data;

	inttree->total_len -= nptr->len;
	free(nptr);

	return data;
}

static void*
uck_inttree_delete_merge(uck_inttree_t inttree, buword_t low, buword_t len)
{
	struct uck_inttree_node n;
	struct uck_inttree_node *del, *n_ovr;


	/* first find and delete the node that contains this interval */
	n.low = low;
	n.len = len;
	n.max = low + len;

	/* see if it overlaps a node */
	while( NULL != (n_ovr = uck_rbtree_find_withcmp( inttree->rbtree,
					uck_inttree_search_cmp_partial_delete,
					&n))){

		low = n.low;
		len = n.len;

		/* delete the overlapping node from the rbtree */
		del = (struct uck_inttree_node*)
			uck_rbtree_delete(inttree->rbtree, n_ovr);

		assert(del == n_ovr);

		inttree->total_len -= del->len;
		/*
		lprintf(LGENR, "Deleted interval %ld -> %ld from the tree\n",
				del->low, del->low + del->len);
		*/

		assert(del != NULL);

		if(del->low > low) {
			len -= (del->low - low);
			low = del->low;
		}
		assert(low >= del->low);

		if( (low + len) > (del->low + del->len) ) {
			len = (del->low + del->len) - low;
		}
		assert(len <= (del->len - (low - del->low)));

		/* 
	 	 * remove the deleted interval from node, and reinsert any
	 	 * remaining interval(s) below is an illustration. The top
	 	 * shows the address associated with a spot in the interval,
		 * while the bottom shows the len at a spot in the interval.
	 	 *
	 	 *						       del.low
		 *	del.low						+del.len
	 	 *	|		low		low+len		|
	 	 *	|		|		|		|
	 	 *	-------------------------------------------------
	 	 *	|		|		|		|
	 	 *	|		low-del.low	(low-del.low)	|
	 	 *	0					+len	del.len
	 	 */

		/* chunk before the deleted interval */
		if(low > del->low) {
			/*
			lprintf(LGENR, "Inserting %ld : %ld\n", del->low,
					low - del->low);
			*/
			uck_inttree_insert(inttree, del->low, low - del->low,
				del->data);
		}

		/* chunk after the deleted interval */
		if((low + len) < (del->low + del->len)) {
			/*
			lprintf(LGENR, "Inserting %ld : %ld\n", low + len,
					del->len - len - (low - del->low));
			*/
			uck_inttree_insert(inttree, low + len,
					del->len - len - (low - del->low),
					del->data);
		}

		/* free resources */
		uck_inttree_free_node(del);
	}

	return NULL;
}

void *
uck_inttree_delete(uck_inttree_t inttree, buword_t low, buword_t len)
{
	return (inttree->merge_overlap) ? uck_inttree_delete_merge(inttree, low, len)
		: uck_inttree_delete_overlap(inttree, low, len);
}

/*
 * uck_inttree_find()
 *
 * Find an enclosing interval. Ie., find an interval in the interval tree
 * that completely covers the specified interval. The interval can be the
 * exact interval or can be larger.
 */
void *
uck_inttree_find(uck_inttree_t inttree, buword_t low, buword_t len)
{
	struct uck_inttree_node n;
	uck_inttree_node_t nptr;

	n.low = low;
	n.len = len;
	n.max = low + len;

	nptr = uck_rbtree_find_withcmp(inttree->rbtree, uck_inttree_search_cmp,
			&n);

	return nptr == NULL ? NULL : nptr->data;
}

/*
 * uck_inttree_find_interval()
 *
 * Find an enclosing interval using uck_inttree_find(). Return all the
 * information of that interval, not just the data
 */
uck_bool_t
uck_inttree_find_interval(uck_inttree_t inttree, buword_t low, buword_t len,
		uck_intrvl_t intrvl)
{
	struct uck_inttree_node n, *n_ovr;

	n.low = low;
	n.len = len;
	n.data = NULL;

	n_ovr = uck_rbtree_find_withcmp(inttree->rbtree,
			uck_inttree_search_cmp_partial_delete, &n);

	if(NULL == n_ovr)
		return FALSE;

	if(NULL != intrvl){
		intrvl->low  = n_ovr->low;
		intrvl->len  = n_ovr->len;
		intrvl->data = n_ovr->data;
	}

	return TRUE;
}

/*
 * uck_inttree_find_exact()
 *
 * Find the interval in the interval tree that matches the specified
 * interval exactly.
 */
void *
uck_inttree_find_exact(uck_inttree_t inttree, buword_t low, buword_t len)
{
	struct uck_inttree_node n;
	uck_inttree_node_t nptr;

	n.low = low;
	n.len = len;
	n.max = low + len;
	nptr = uck_rbtree_find(inttree->rbtree, &n);

	return nptr == NULL ? NULL : nptr->data;
}

/*
 * Below are just wrappers for the basic Red-Black tree functions.
 */

void
uck_inttree_clear(uck_inttree_t inttree)
{

	uck_rbtree_apply(inttree->rbtree, uck_inttree_freenode,
			UCK_RBTREE_INORDER);
	inttree->total_len = 0;
	return uck_rbtree_clear(inttree->rbtree);
}

int
uck_inttree_nelems(uck_inttree_t inttree)
{

	return uck_rbtree_nelems(inttree->rbtree);
}

void *
uck_inttree_min(uck_inttree_t inttree)
{
	uck_inttree_node_t n;

	n = uck_rbtree_min(inttree->rbtree);
	return n == NULL ? NULL : n->data;
}

void *
uck_inttree_max(uck_inttree_t inttree)
{
	uck_inttree_node_t n;

	n = uck_rbtree_max(inttree->rbtree);
	return n == NULL ? NULL : n->data;
}

void *
uck_inttree_root(uck_inttree_t inttree)
{
	uck_inttree_node_t n;

	n = uck_rbtree_root(inttree->rbtree);
	return n == NULL ? NULL : n->data;
}

uck_inttree_iter_t
uck_inttree_iter_start(uck_inttree_t inttree, uck_inttree_trav_t order)
{

	return uck_rbtree_iter_start(inttree->rbtree, (uck_rbtree_trav_t)order);
}

uck_inttree_iter_t
uck_inttree_iter_next(uck_inttree_iter_t iter)
{

	return uck_rbtree_iter_next(iter);
}

void *
uck_inttree_iter_data(uck_inttree_iter_t iter)
{
	uck_inttree_node_t n;

	n = uck_rbtree_iter_data(iter);
	return n == NULL ? NULL : n->data;
}

void
uck_inttree_iter_set_data(uck_inttree_iter_t iter, void *data)
{
	uck_inttree_node_t n;

	n = uck_rbtree_iter_data(iter);

	if(n != NULL) {
		n->data = data;
	} else {
		abort();
	}
}

void
uck_inttree_iter_interval(uck_inttree_iter_t iter, buword_t *low,
    buword_t *len)
{
	uck_inttree_node_t n;

	n = uck_rbtree_iter_data(iter);

	if(n == NULL) {
		*low = 0;
		*len = 0;
	} else {
		*low = n->low;
		*len = n->len;
	}
}

void
uck_inttree_iter_finish(uck_inttree_iter_t iter)
{

	return uck_rbtree_iter_finish(iter);
}
