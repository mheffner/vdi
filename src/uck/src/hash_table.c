#include <ctypes.h>
__RCSID("$Id: hash_table.c 3567 2005-06-24 19:48:18Z mheffner $");

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <uck_config.h>
#include <uck_assert.h>
#include <uck_ioutils.h>
#include "hash_table.h"
#include "hash_function.h"

/* 

   Hash Table functions 
   Created on 6.23.1996
   Originally By Srinidhi Varadarajan
   Virginia Tech

   Modified for VDI by Mike Heffner	[8/16/2004]

*/

#define HASH_LEVEL	7

#define HT_KEYS_MATCH(ent, key, len)				\
((ent)->key_len == (len) &&					\
    ((len) <= (int)sizeof((ent)->key) ?				\
	memcmp(&(ent)->key, (key), (len)) == 0 :		\
	memcmp((ent)->key, (key), (len)) == 0))

static uck_bool_t	uck_htbl_internal_find(uck_htbl_t ht, const void *key,
			    int key_len, uck_htbl_entry_t *ret_ptr);

static inline hash_w_t
uck_htbl_hash(uck_htbl_t ht, const void *key, int key_len)
{
	hash_w_t hash_key;

	hash_key  = uck_hash( (uint8_t *)key, (hash_w_t)key_len, HASH_LEVEL);
	hash_key &= (ht->size - 1);

	return hash_key;
}

static inline void*
uck_htbl_elem_key(uck_htbl_elem_t elem)
{
	return (elem->key_len <= (int)sizeof(elem->key))
		? (&elem->key) : (elem->key);
}

/* finds the first entry when scanning the hash_table linearly */
static inline uck_htbl_elem_t
uck_htbl_first_entry(uck_htbl_t ht)
{
	unsigned long i;

	/* find the first entry */
	for (i = 0; i < ht->size; i++){
		if (ht->ht[i] != NULL){
			return ht->ht[i];
		}
	}

	return NULL;
}
/*

Creates a hash table and returns a pointer to it

   Parameters:
   hash_table_size : size of the hash table to create

   Returns: Pointer to created hash table or NULL

   NOTE: Hash table size must be a power of 2!

*/

uck_htbl_t uck_htbl_create(unsigned long hash_table_size)
{
	unsigned long t;
	uck_htbl_t ht;

	if (hash_table_size == 0 ||
	    /* Is this sufficient for testing power of 2? */
	    ((hash_table_size - 1) | hash_table_size) + 1 !=
	    (hash_table_size << 1))
		return NULL;

	ht = (uck_htbl_t)malloc(sizeof(struct uck_htbl));
	if (ht == NULL)
		return NULL;

	ht->size = hash_table_size;
	ht->len = 0;

	ht->ht = (uck_htbl_entry_t *)
	    malloc(sizeof(uck_htbl_entry_t) * (ht->size + 2));
	if (ht->ht == NULL) {
		free(ht);
		return NULL;
	}
  
	for (t=0; t<=ht->size; t++)
		ht->ht[t] = NULL;

	return (ht);
}

/*
 * Finds the requested element. If found, returns TRUE and sets ret_ptr to
 * the found element, otherwise returns FALSE and ret_ptr is NULL.
 *
 * If ret_ptr is NULL, returns only TRUE/FALSE of whether element is in table.
 */
static uck_bool_t
uck_htbl_internal_find(const uck_htbl_t ht, const void *key, int key_len,
    uck_htbl_entry_t *ret_ptr)
{
	uck_htbl_entry_t ptr;
	hash_w_t hash_key;

	hash_key = uck_htbl_hash(ht, key, key_len);

	ptr = ht->ht[hash_key];
	while (ptr != NULL) {
		if (HT_KEYS_MATCH(ptr, key, key_len)) {
			if (ret_ptr != NULL)
				*ret_ptr = ptr;
			return TRUE;
		}
		ptr = ptr->next;
	}

	/* this entry not found */
	if (ret_ptr != NULL)
		*ret_ptr = NULL;
	return FALSE;
}

uck_bool_t
uck_htbl_find(uck_htbl_t ht, const void *key, int key_len, void **data)
{
	uck_htbl_entry_t ptr;

	if (uck_htbl_internal_find(ht, key, key_len, &ptr)) {
		if (data != NULL)
			*data = ptr->data;
		return TRUE;
	} else {
		if (data != NULL)
			*data = NULL;
		return FALSE;
	}
}

/* element insert, everything filled in except the prev/next,
 * key collisions pre-checked
 */
static void
uck_htbl_insert_elem(uck_htbl_t ht, uck_htbl_elem_t elem)
{
	elem->prev = elem->next = NULL;

	/* in properly sized hash table, we usually do not have
	 * collisions but if we do, shift new entry at the
	 * head of the list
	 */
	if(NULL != ht->ht[elem->idx]){
		elem->next = ht->ht[elem->idx];
		ht->ht[elem->idx]->prev = elem;
	}

	ht->ht[elem->idx] = elem;
}

/* 
   Inserts a structure into the hash table. 
   
   Parameters : 
   hash_table : Hash table to use
   hash_table_size : Size of the hash table.
   key : key to index the hash table
   key_len: length of the hash key in bytes
   data : Structure to insert
      
   Returns: 0 if key exists in the hash table  
            1 if key was inserted into the table
	   -1 if key could not be inserted into the table;
				  
*/

int
uck_htbl_insert(uck_htbl_t ht, const void *key, int key_len, void *data)
{
	uck_htbl_entry_t new_entry;
	hash_w_t hash_key;

	hash_key = uck_htbl_hash(ht, key, key_len);

	/* Search for the key and report a collision */
	if(uck_htbl_internal_find(ht, key, key_len, NULL)){
		return 0;
	}

	/* allocate the new element */
	new_entry = (uck_htbl_entry_t)
	    malloc(sizeof(struct uck_htbl_entry));
	if (new_entry == NULL)
		return -1;

	/* fill in the new element data */
	new_entry->idx = hash_key;

	if (key_len > (int)sizeof(new_entry->key)) {
		new_entry->key = malloc(key_len);
		if (new_entry->key == NULL) {
			free(new_entry);
			return -1;
		}
		memcpy(new_entry->key, key, key_len);
	} else
		memcpy(&new_entry->key, key, key_len);

	new_entry->key_len = key_len;
	new_entry->data = data;

	/* insert it in the table */
	uck_htbl_insert_elem(ht, new_entry);

	ht->len++;

	return 1;
}

int
uck_htbl_set(uck_htbl_t ht, const void *key, int key_len, void *data,
    int autoinsert)
{
	uck_htbl_entry_t ptr;

	/* if this key is already in the table, set it and return */
	if (uck_htbl_internal_find(ht, key, key_len, &ptr)) {
		ptr->data = data;
		return(0);
	}

	/* if not check the user's preference as to whether or not we
	 * autoinsert 
	 */
	if(autoinsert) {
		return uck_htbl_insert(ht, key, key_len, data);
	} else {
		return(-1);
	}
}

static inline void
uck_htbl_remove_elem(uck_htbl_t ht, uck_htbl_elem_t elem)
{

	if (ht->ht[elem->idx] == elem)
		/* first entry */
		ht->ht[elem->idx] = elem->next;
	else
		elem->prev->next = elem->next;

	if (elem->next != NULL)
		elem->next->prev = elem->prev;
}

/* 
   Deletes a hash table entry. 
   
   Parameters : 
   hash_table : Hash table to use
   ht->size : Size of the hash table.
   key : Key to index the hash table
   key_len: Length of the key in bytes
   
   Returns: 1 if key was successfully deleted  
	   -1 if key could not be deleted (key was not found)
				  
*/
int uck_htbl_delete(uck_htbl_t ht, const void *key, int key_len)
{
	hash_w_t hash_key;
	uck_htbl_entry_t ptr;

	hash_key = uck_htbl_hash(ht, key, key_len);
 
	ptr = ht->ht[hash_key];

	while (ptr != NULL) {
		if (HT_KEYS_MATCH(ptr, key, key_len)) {

			/* remove the element */
			uck_htbl_remove_elem(ht, ptr);

			/* free its resources */
			if (ptr->key_len > (int)sizeof(ptr->key))
				free(ptr->key);
			free(ptr);

			ht->len--;
			return (1);
		}
		ptr = ptr->next;
	}

	return (-1);
}

void uck_htbl_foreach(uck_htbl_t ht,
    void (*foreach)(void *, void *), void *data)
{
	unsigned long t;
	uck_htbl_entry_t cur_ptr;

	for (t = 0; t < ht->size; t++) {
		if (ht->ht[t] != NULL) {
			cur_ptr = ht->ht[t];
			while (cur_ptr != NULL) {
				foreach(cur_ptr->data, data);
				cur_ptr = cur_ptr->next;
			}
		}
	}
}

/* Clear all entries from the hash table. */
void
uck_htbl_clear(uck_htbl_t ht)
{
	uck_htbl_entry_t cur_ptr, next_ptr;
	unsigned long i;

	for (i = 0; i <=  ht->size; i++)
		if (ht->ht[i] != NULL) {
			cur_ptr = ht->ht[i];
			while (cur_ptr != NULL) {
				next_ptr = cur_ptr->next;

				if (cur_ptr->key_len >
				    (int)sizeof(cur_ptr->key))
					free(cur_ptr->key);
				free(cur_ptr);

				cur_ptr = next_ptr;
			}
			ht->ht[i] = NULL;
		}

	ht->len = 0;
}

/*
  Destroy hash table and free all allocated memory

  Parameters:
  hash_table : Pointer to the hash table to use
  ht->size : Size of the hash table
  
  Returns : nothing
*/

void uck_htbl_destroy(uck_htbl_t ht)
{

	uck_htbl_clear(ht);
	free(ht->ht);
	free(ht);
}

int
uck_htbl_length(const uck_htbl_t ht)
{

	return ht->len;
}

uck_htbl_iter_t
uck_htbl_iter_head(uck_htbl_t ht)
{
	unsigned long i;

	for (i = 0; i < ht->size; i++)
		if (ht->ht[i] != NULL)
			return ht->ht[i];

	return NULL;
}

uck_htbl_iter_t 
uck_htbl_iter_next(uck_htbl_t ht, uck_htbl_iter_t he)
{
	unsigned long i;

	if (he->next != NULL)
		return he->next;

	for (i = he->idx + 1; i < ht->size; i++)
		if (ht->ht[i] != NULL)
			return ht->ht[i];
	return NULL;
}

void *
uck_htbl_iter_data(uck_htbl_iter_t ti)
{

	assert(NULL != ti);
	return ti->data;
}

uck_htbl_iter_t 
uck_htbl_remove_iter(uck_htbl_t ht, uck_htbl_iter_t he)
{ 
	uck_htbl_iter_t next;

	next = uck_htbl_iter_next(ht, he);

	if (he->next != NULL)
		he->next->prev = he->prev;
	if (he->prev != NULL)
		he->prev->next = he->next;
	if (ht->ht[he->idx] == he)
		ht->ht[he->idx] = he->next;

	ht->len--;
	if (he->key_len > (int)sizeof(he->key))
		free(he->key);
	free(he);

	return next;
}

/*
 * This is a query/response function, meaning: if key is NULL or
 * key_len is less than the required length, it will return the
 * correct key_len and the return value will be FALSE. Otherwise,
 * it will return the key in the buffer if there is enough space.
 */
uck_bool_t
uck_htbl_iter_key(uck_htbl_iter_t ti, void *key, int *key_len)
{

	if (key == NULL || *key_len < ti->key_len) {
		/* return correct key length */
		*key_len = ti->key_len;
		return FALSE;
	}

	if (ti->key_len > (int)sizeof(ti->key))
		memcpy(key, ti->key, ti->key_len);
	else
		memcpy(key, &ti->key, ti->key_len);
	*key_len = ti->key_len;

	return TRUE;
}

/*
 * Duplicate a hash_table, a "black-box" deep copy. Meaning that
 * the new hash table will contain an identical set of key-value
 * pairs, but the internal structure of the tree may not be the same
 *
 * Keep in mind that htbl by design tracks references, so duping a hash
 * table merely duplicates the references, not the data they refer to.
 * Freeing the data a reference points to invalidates the reference in
 * both tables.
 *
 * If (0 == hash_table_size) then the dup will just use the current
 * size of the src table in creation, otherwise the specified size will
 * be used. This feature could be leveraged to resize a hash table
 */
uck_htbl_t
uck_htbl_dup(uck_htbl_t src, unsigned long hash_table_size)
{
	uck_htbl_t dest;
	uck_hti_t hti;
	uck_hti_t *hti_p;
	unsigned long size;

	/* create the new table */
	if(!hash_table_size)
		size = uck_htbl_length(src);
	else
		size = hash_table_size;

	dest = uck_htbl_create(size);

	hti_p = &hti;

	/* populate it with every key/val pair in src */
	for( hti_p = uck_htbl_iter_init(hti_p, src, UCK_ITER_FWD);
			!UCK_ITER_ISDONE(hti_p);
			hti_p = UCK_ITER_NEXT(hti_p)){
		uck_htbl_insert(dest, uck_htbl_elem_key(hti_p->index),
				hti_p->index->key_len, hti_p->index->data);
	}

	return dest;
}

/* 
 * New standard iterator implementation
 */
static uck_hti_t*   uck_hti_next(uck_hti_t*);
/* static uck_hti_t*   uck_hti_prev(uck_hti_t*); */
static void         uck_hti_finish(uck_hti_t*);
static uck_hti_t*   uck_hti_remove(uck_hti_t*, void**);
static void*        uck_hti_data(uck_hti_t*);
static uck_hti_t*   uck_hti_first(uck_hti_t*);
static uck_hti_t*   uck_hti_moveto(uck_hti_t*, uck_htbl_t);

static const struct uck_hti_ops uck_hti_iter_ops = {
	.iterop_next = uck_hti_next,
	.iterop_finish = uck_hti_finish,
	.iterop_remove = uck_hti_remove,
	.iterop_data = uck_hti_data,
	.iterop_first = uck_hti_first,
	.iterop_moveto = uck_hti_moveto,
};

static uck_hti_t*
uck_hti_next(uck_hti_t* hti)
{
	unsigned long i;

	if (hti->index->next != NULL){
		hti->index = hti->index->next;
		goto exit;
	}

	/* find the next entry in the table */
	for (i = hti->index->idx + 1; i < hti->ht->size; i++){
		if (hti->ht->ht[i] != NULL){
			hti->index = hti->ht->ht[i];
			goto exit;
		}
	}

	/* no more, finishing time */
	UCK_ITER_FINISH(hti);
	hti = NULL;

exit:
	return hti;
}

static void
uck_hti_finish(uck_hti_t *hti)
{
	/* tolerate previously finished iterators */
	if(NULL == hti || NULL == hti->ht)
		return;

	if(hti->alloc)
		free(hti);
	else
		memset(hti, 0x00, sizeof(hti));
}

static uck_hti_t*
uck_hti_remove(uck_hti_t *hti, void **data)
{
	uck_htbl_elem_t elem;

	/* get the data */
	*data = hti->index->data;

	/* move the iterator */
	elem = hti->index;
	hti = UCK_ITER_NEXT(hti);

	/* remove the element */
	SYS_ASSERT(uck_htbl_delete(hti->ht, elem->key, elem->key_len));

	return hti;
}

static void*
uck_hti_data(uck_hti_t *hti)
{
	return hti->index->data;
}



static uck_hti_t*
uck_hti_first(uck_hti_t *hti)
{
	hti->index = uck_htbl_first_entry(hti->ht);
	return hti;
}

static uck_hti_t*
uck_hti_moveto(uck_hti_t *hti, uck_htbl_t dest)
{
	uck_htbl_elem_t elem;
	void *key;
	uck_htbl_t old;

	/* move the iterator */
	elem = hti->index;
	old = hti->ht;
	hti = UCK_ITER_NEXT(hti);

	/* remove the element from its table */
	uck_htbl_remove_elem(old, elem);

	/* generate its key in the new table */
	if(elem->key_len > (int) sizeof(elem->key))
		key = elem->key;
	else
		key = &elem->key;

	elem->idx = uck_htbl_hash(dest, key, elem->key_len);

	assert(!uck_htbl_internal_find(dest, key, elem->key_len, NULL));

	/* insert it in the new one */
	uck_htbl_insert_elem(dest, elem);

	return hti;
}

uck_hti_t*
uck_htbl_iter_init(uck_hti_t *hti, uck_htbl_t ht,
		uck_iter_type_t type __argunused)
{
	if(NULL == ht || 0 == uck_htbl_length(ht))
		goto error;

	memset(hti, 0x00, sizeof(*hti));

	hti->ht = ht;
	hti->ops = uck_hti_iter_ops;

	hti->index = uck_htbl_first_entry(hti->ht);
	assert(NULL != hti->index);

	return hti;

error:
	return NULL;
}

uck_hti_t *
uck_htbl_iter_create(uck_htbl_t ht, uck_iter_type_t type)
{
	uck_hti_t *hti, *init;

	hti = malloc(sizeof(*hti));

	init = uck_htbl_iter_init(hti, ht, type);

	if(NULL == init){
		free(hti);
		goto error;
	}

	init->alloc = TRUE;
	return init;

error:
	return NULL;
}

#ifdef WITH_PROFILE
/*
 * uck_htbl_stats()
 *
 * Print some statistics of the hash table that can help in choosing a
 * correct hash table size and/or display how well the hash function is
 * performing on your keys.
 *
 * ARGS:
 *
 *	ht		Hash table
 *	fd		File descriptor to print to (or -1 for no print)
 *	verbose		Display a visual of how full each bin is (long)
 *
 *	stat_*		Return the value of the stats
 */
void
uck_htbl_stats(uck_htbl_t ht, int fd, uck_bool_t verbose, buword_t *stat_min,
    buword_t *stat_max, double *stat_avg)
{
	bword_t _max, _min, count;
	double _avg;
	unsigned long i, j;
	uck_htbl_entry_t it;


	_max = _min = -1;
	_avg = 0.0;

	if (fd != -1 && verbose)
		fdprintf(fd, "HASH TABLE stats for size %d\n", ht->size);

	for (i = 0; i < ht->size; i++) {
		count = 0;

		for (it = ht->ht[i]; it != NULL; it = it->next)
			count++;

		if (_min == -1 || count < _min)
			_min = count;
		if (_max == -1 || count > _max)
			_max = count;
		_avg += (double)count;

		if (fd != -1 && verbose) {
			fdprintf(fd, "[%4d]: (%4d) ", i, count);
			for (j = 0; j < count; j++)
				fdprintf(fd, "*");
			fdprintf(fd, "\n");
		}
	}

	_avg /= (double)ht->size;

	if (fd != -1)
		fdprintf(fd, "Length min/avg/max = %d/%4.2f/%d\n",
		    _min, _avg, _max);

	if (fd != -1 && verbose)
		fdprintf(fd, "END HASH TABLE stats for size %d\n", ht->size);

	if (stat_min != NULL)
		*stat_min = (buword_t)_min;
	if (stat_max != NULL)
		*stat_max = (buword_t)_max;
	if (stat_avg != NULL)
		*stat_avg = _avg;
}
#endif
