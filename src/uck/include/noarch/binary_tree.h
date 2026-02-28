#ifndef BINARY_TREE_H
#define BINARY_TREE_H
/******************************************************************************
 * File Name: binary_tree.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   10/24/2004
 * Modified:  $Id: binary_tree.h 700 2004-12-07 16:25:51Z mheffner $
 *
 * Description: 
 *
 ******************************************************************************
 */

typedef void* uck_bst_elem;

struct uck_binary_tree_entry 
{
	uck_bst_elem data;
	struct uck_binary_tree_entry *parent;
	struct uck_binary_tree_entry *right;
	struct uck_binary_tree_entry *left;
};

typedef struct uck_binary_tree_entry* uck_bst_iter_t;


struct uck_binary_tree
{
	long tree_size; /* number of elements in tree */
	uck_bst_iter_t root;
  	int (*comp_lt)(uck_bst_elem, uck_bst_elem);
 	int (*comp_eq)(uck_bst_elem, uck_bst_elem);
};

typedef struct uck_binary_tree* uck_bst_t;

/* Lifecycle */
uck_bst_t uck_bst_create(int (*comp_lt)(uck_bst_elem, uck_bst_elem), 
		int(*comp_eq)(uck_bst_elem, uck_bst_elem));

void uck_bst_free(uck_bst_t);

void uck_bst_insert(uck_bst_t, uck_bst_elem);
uck_bst_elem uck_bst_delete(uck_bst_t, uck_bst_elem);

uck_bst_elem uck_bst_search(uck_bst_t, uck_bst_elem);

void uck_bst_walk(uck_bst_iter_t, void(*action)(uck_bst_elem));

uck_bst_elem uck_bst_extract_min(uck_bst_t);

#ifdef DEBUG
void uck_bst_dump_tree(uck_bst_t,  void(*print_elem)(uck_bst_elem));
#endif


#endif /* BINARY_TREE_H */
