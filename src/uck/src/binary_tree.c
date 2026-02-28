/******************************************************************************
 * File Name: binary_tree.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   10/24/2004
 * Modified:  $Id: binary_tree.c 956 2005-01-21 16:36:56Z mheffner $
 * 
 * Description: For a detailed module description refer to binary_tree.h
 * 
 ******************************************************************************
 */

#include <ctypes.h>
__RCSID("$Id: binary_tree.c 956 2005-01-21 16:36:56Z mheffner $");

#include <stdlib.h>
#include <binary_tree.h>
#include <uck_assert.h>

uck_bst_iter_t uck_bst_min_node(uck_bst_iter_t);
uck_bst_iter_t uck_bst_max_node(uck_bst_iter_t);
uck_bst_iter_t uck_bst_successor(uck_bst_iter_t);
uck_bst_iter_t uck_bst_search_node(uck_bst_t, uck_bst_iter_t, uck_bst_elem);

/******************************************************************************
 * Name: Lifecycle function
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/24/2004
 * Description:Functions to allocate and deallocate a binary_tree
 *
 ******************************************************************************
 */
uck_bst_t 
uck_bst_create(int (*comp_lt)(uck_bst_elem, uck_bst_elem) , 
		int(*comp_eq)(uck_bst_elem, uck_bst_elem) )
{
	uck_bst_t bst;

	bst = malloc(sizeof(*bst));

	bst->tree_size = 0;
	bst->root = NULL;
	bst->comp_lt = comp_lt;
	bst->comp_eq = comp_eq;

	return bst;
}

void 
uck_bst_free(uck_bst_t bst)
{
	/* We need to recursively walk to the bottom of the
	 * tree and then free as we come back up
	 */
	/* finally the tree itself */
	free(bst);
}


/******************************************************************************
 * Name:Insertion and Deletion 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/24/2004
 * Description:These functions allow us to insert and delete items from the
 * tree
 *
 * See Cormen03 pg 261
 *
 ******************************************************************************
 */
void
uck_bst_insert(uck_bst_t bst, uck_bst_elem elem)
{
	uck_bst_iter_t x, y, z;

	
	/* set up the node to be inserted */
	z = malloc(sizeof(*z));
	z->parent = NULL;
	z->right  = NULL;
	z->left   = NULL;
	z->data   = elem;

	/* find the proper place in the tree to insert */
	y = NULL;
	x = bst->root;
	
	while(x != NULL)
	{
		/* record the parent */
		y = x;

		/* pick the proper child */
		if(bst->comp_lt(z->data, x->data))
		{
			x = x->left;
		}
		else
		{
			x = x->right;
		}
		
	}

	/* store the parent */
	z->parent = y;

	/* depending upon whether or not the tree is empty
	 * insert accordingly
	 */
	if(z->parent == NULL)
	{
		bst->root = z;
	}
	else if(bst->comp_lt(z->data, y->data))
	{
		y->left = z;
	}
	else
	{
		y->right = z;
	}
}

uck_bst_elem
uck_bst_delete_node(uck_bst_t bst, uck_bst_iter_t z)
{
	uck_bst_iter_t x;
	uck_bst_iter_t y; 
	uck_bst_elem tmp;
	

	/* Determine which element to splice out*/
	x = NULL;
	y = NULL;
	if(z->left == NULL || z->right == NULL)
	{
		y = z;
	}
	else
	{
		y = uck_bst_successor(z);
	}

	/* determine the child to use in the splicing */
	if(z->left != NULL)
	{
		x = y->left;
	}
	else
	{
		x = y->right;
	}
	

	/* splice out y */
	if(x != NULL)
	{
		x->parent = y->parent;
	}

	if(y->parent == NULL)
	{
		bst->root = x;
	}
	else if(y == y->parent->left)
	{
		y->parent->left = x;
	}
	else
	{
		y->parent->right = x;
	}
	
	tmp = z->data;

	/* if we spliced out z's successor,
	 * need to move it where z is 
	 */
	if(y != z)
	{
		z->data	= tmp;
		free(y);
	}
	else
	{
		free(z);
	}

	return tmp;
}

uck_bst_elem
uck_bst_delete(uck_bst_t bst, uck_bst_elem elem)
{
	uck_bst_iter_t z;
	
	/* first we need to get the node containing elem */
	z = uck_bst_search_node(bst, bst->root, elem);

	/* if its not in here we can't delete it */
	if(z == NULL)
		return NULL;

	return uck_bst_delete_node(bst, z);
}

void 
uck_bst_walk(uck_bst_iter_t x, void(*action)(uck_bst_elem))
{
	if(x != NULL)
	{
		uck_bst_walk(x->left, action);
		action(x->data);
		uck_bst_walk(x->right, action);
	}
}

#ifdef DEBUG
void 
uck_bst_dump_tree(uck_bst_t bst,  void(*print_elem)(uck_bst_elem))
{
	uck_bst_walk(bst->root, print_elem);
}
#endif

/******************************************************************************
 * Name: Search functions 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/24/2004
 * Description:These are functions to locate a node in the tree based on
 * *data. search_node returns a pointer to the node and is used internally.
 * search is a wrapper around this for external calls. successor returns
 * the node that would replace the specified node.
 ******************************************************************************
 */
uck_bst_iter_t
uck_bst_search_node(uck_bst_t bst, uck_bst_iter_t x, uck_bst_elem k)
{
	/* check for the termination condition */
	if(x == NULL || bst->comp_eq(x->data, k))
	{
		return x;
	}

	/* recursively search subtrees */
	if(bst->comp_lt(k, x->data))
	{
		return uck_bst_search_node(bst, x->left, k);
	}
	else
	{
		return uck_bst_search_node(bst, x->right, k);
	}
}

uck_bst_elem
uck_bst_search(uck_bst_t bst, uck_bst_elem k)
{
	uck_bst_iter_t node;

	node = uck_bst_search_node(bst, bst->root, k);

	if(node != NULL)
	{
		return node->data;
	}
	else
	{
		return NULL;
	}
}

uck_bst_iter_t
uck_bst_min_node(uck_bst_iter_t x)
{
	while(x->left != NULL)
	{
		x = x->left;
	}

	return x;
}
	
uck_bst_iter_t
uck_bst_max_node(uck_bst_iter_t x)
{
	while(x->right != NULL)
	{
		x = x->right;
	}

	return x;
}

uck_bst_iter_t
uck_bst_successor(uck_bst_iter_t x)
{
	uck_bst_iter_t y;

	if(x->right != NULL)
	{
		return uck_bst_min_node(x);
	}

	y = x->parent;

	while(y != NULL && x == y->right)
	{
		x = y;
		y = y->parent;
	}

	return y;
}

uck_bst_elem
uck_bst_extract_min(uck_bst_t bst)
{
	uck_bst_elem min;
	
	if(bst->root == NULL)
	{
		return NULL;
	}
	
	min = uck_bst_delete_node(bst, uck_bst_min_node(bst->root));

	assert(min != NULL);

	return min;
}

/******************************************************************************
 * Name: 
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 10/24/2004
 * Description:
 *
 ******************************************************************************
 */

