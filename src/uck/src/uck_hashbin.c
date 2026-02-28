#include <stdio.h>
#include <string.h>
#include <ctypes.h>
#include <pthread.h>
#include <errno.h>
__RCSID("$Id: uck_hashbin.c 4447 2005-09-16 17:48:11Z jruscio $");

#include "hash_table.h"
#include "linklist.h"

#include "uck_hashbin.h"
#include "uck_utils.h"

struct uck_hb_bin{
	/* The actual list for this instance.  */
	uck_hb_id_t       id;
	uck_linklist_t    bin;

	/* 
	 * Locking mechanisms
	 */

	/* are we locking internally */
	uck_bool_t	  do_lock;

	/* The bin lock */
	pthread_mutex_t  lock;

	/* The reference counter(s) lock */
	pthread_mutex_t  ref_lock;
	pthread_cond_t   ref_cond;

	/* reference count of open iters */
	int iter_count;

	/* reference count of open mutators (0 or 1) */
	uck_bool_t mutator_present;

	/* holder of the update_lock */
	pthread_t mutate_lock_holder;

};

struct uck_hb_elem{
	/* actual data being stored */
	uck_ll_elem_t elem;

	/* bin the data is in */
	uck_hb_bin_t  bin;
};
typedef struct uck_hb_elem * uck_hb_elem_t;

struct uck_hashbin{

	/* Actual hashtable structure. */
	uck_htbl_t          elem_table;

	/* table to support going from iterator to elem_table */
	uck_htbl_t          key_table;

	/* Lock for the element table. */
	pthread_mutex_t     elem_lock;

	/* Lock for doing a moveto . */
	pthread_mutex_t     moveto_lock;

	/* holder of the moveto_lock */
	pthread_t moveto_lock_holder;

	/* Table for the bins */
	uck_htbl_t          bin_table;

	/* Are we locking internally */
	uck_bool_t          do_lock;
};

struct uck_hb_key_entry{
	uck_hb_elem_keylen_t keylen;
	char key[];
};
typedef struct uck_hb_key_entry* uck_hb_key_entry_t;

static inline uck_hb_bin_t
uck_hb_get_bin(uck_hb_t hb, uck_hb_id_t bin_id)
{
	void *ptr;
	uck_hb_bin_t bin;

	/* get the bin */
	if(!uck_htbl_find(hb->bin_table, &bin_id, sizeof(bin_id), &ptr)
			|| NULL == ptr){
		assert(0);
	}
	bin = (uck_hb_bin_t) ptr;

	return bin;
}

/* 
 * LOCKING SUPPORT
 *
 * Important Caveats:
 *
 * 1. No operation should aquire the element table lock until all bin locks
 * have been aquired. This ensures that no circular wait can occur between 
 * bin locks and the element table lock
 *
 * 2. Likewise the bin reference count locks should never be held longer
 * than the operation to check and modify them
 *
 * 3. Bin locks for mutatation take precendence over bin locks for
 * iterators.
 */
static void
uck_hb_lock(uck_hb_t hb)
{
	int status;

	if(!(hb->do_lock))
		return;

	status = pthread_mutex_lock(&(hb->elem_lock));
	assert(!status);
}

static void
uck_hb_unlock(uck_hb_t hb)
{
	int status;

	if(!hb->do_lock)
		return;

	status = pthread_mutex_unlock(&(hb->elem_lock));
	assert(!status);
}

static void
uck_hb_moveto_lock(uck_hb_t hb)
{
	int status;

	if(!(hb->do_lock))
		return;

	status = pthread_mutex_lock(&(hb->moveto_lock));
	assert(!status);

	hb->moveto_lock_holder = pthread_self();
}

static void
uck_hb_moveto_unlock(uck_hb_t hb)
{
	int status;

	if(!hb->do_lock)
		return;

	hb->moveto_lock_holder = (pthread_t) 0;

	status = pthread_mutex_unlock(&(hb->moveto_lock));
	assert(!status);
}
/*
 * When this function returns the bin->mutex has 
 * been aquired and there are no mutators
 */
static void
uck_hb_bin_wait_for_mutator(uck_hb_bin_t bin)
{
	int status;

	/* aquire the reference count lock when there
	 * are no other mutators
	 */
	status = pthread_mutex_lock(&(bin->ref_lock));
	assert(!status);

	while(bin->mutator_present){
		status = pthread_cond_wait(&(bin->ref_cond),
				&(bin->ref_lock));
		assert(!status);

		/* double check */
		if(bin->mutator_present)
			continue;
	}
}

/* waits for the iterator count to hit a 
 * certain amount
 */
static void
uck_hb_wait_for_iter_count(uck_hb_bin_t bin, int count)
{
	int status;

	/* wait on no open iterators */
	while(bin->iter_count > count){
		status = pthread_cond_wait(&(bin->ref_cond), &(bin->ref_lock));
		assert(!status);

		/* double check */
		if(bin->iter_count > count)
			continue;
	}

}

static void
uck_hb_bin_lock_for_mutate(uck_hb_bin_t bin)
{
	int status;

	if(!bin->do_lock)
		return;

	/*
	 * For mutating, first wait on no mutators,
	 * then modify mutator waiting to show that we
	 * are waiting.
	 */
	uck_hb_bin_wait_for_mutator(bin);

	/* mark that we wish to mutate */
	bin->mutator_present = TRUE;
	bin->mutate_lock_holder = pthread_self();

	/* wait for no open iterators */
	uck_hb_wait_for_iter_count(bin, 0);

	/* we now have mutate access with no open iterators to corrupt */
	/* release the reference count lock */
	status = pthread_mutex_unlock(&(bin->ref_lock));
	assert(!status);
}

/* when mutating on an iterator, we allow iter_count ==1 .. us! */
static void
uck_hb_bin_lock_for_iter_mutate(uck_hb_bin_t bin)
{
	int status;

	if(!bin->do_lock)
		return;

	/*
	 * For mutating, first wait on no mutators,
	 * then modify mutator waiting to show that we
	 * are waiting.
	 */
	uck_hb_bin_wait_for_mutator(bin);

	/* mark that we wish to mutate */
	bin->mutator_present = TRUE;

	/* wait for no open iterators */
	uck_hb_wait_for_iter_count(bin, 1);

	/* we now have mutate access with no open iterators to corrupt */
	/* release the reference count lock */
	status = pthread_mutex_unlock(&(bin->ref_lock));
	assert(!status);
}

static void
uck_hb_bin_unlock_after_mutate(uck_hb_bin_t bin)
{
	int status;

	if(!bin->do_lock)
		return;

	/* aquire the reference count lock */
	status = pthread_mutex_lock(&(bin->ref_lock));
	assert(!status);

	/* show that we are done mutating */
	bin->mutator_present = FALSE;
	bin->mutate_lock_holder = (pthread_t) 0;

	/* inform everyone */
	status = pthread_cond_broadcast(&(bin->ref_cond));
	assert(!status);

	/* release the reference count lock */
	status = pthread_mutex_unlock(&(bin->ref_lock));
	assert(!status);
}

static void
uck_hb_bin_increment_iter_ref(uck_hb_bin_t bin)
{
	int status;

	if(!bin->do_lock)
		return;
	/*
	 * For creating an iterator, first wait on no mutators
	 */
	uck_hb_bin_wait_for_mutator(bin);

	/* Increment the ref count */
	bin->iter_count++;

	/* release the reference count lock */
	status = pthread_mutex_unlock(&(bin->ref_lock));
	assert(!status);
}

#define ITER_COUNT_SIGNAL_THRESHOLD 2

static void
uck_hb_bin_decrement_iter_ref(uck_hb_bin_t bin)
{
	int status;

	if(!bin->do_lock)
		return;

	/* aquire ref_count_mutex */
	status = pthread_mutex_lock(&(bin->ref_lock));
	assert(!status);

	/* decrement */
	bin->iter_count--;

	/* people are interested if there are 0 or 1 */
	if( ITER_COUNT_SIGNAL_THRESHOLD > bin->iter_count){
		/* inform everyone */
		status = pthread_cond_broadcast(&(bin->ref_cond));
		assert(!status);
	}

	/* release the reference count lock */
	status = pthread_mutex_unlock(&(bin->ref_lock));
	assert(!status);
}

static uck_hb_bin_t
uck_hb_bin_create(uck_hb_id_t id, uck_comp_lt_t *lt, uck_bool_t do_lock)
{
	uck_hb_bin_t bin;
	int status;

	bin = calloc(1, sizeof(*bin));

	/* Initialize the mutex */
	pthread_mutex_init(&(bin->lock), NULL);

	bin->bin = uck_ll_ordered_create(lt);
	bin->id  = id;
	bin->do_lock = do_lock;

	if(bin->do_lock){
		/* Initialize the mutex */
		pthread_mutex_init(&(bin->ref_lock), NULL);

		/* init lcoking mechanisms */
		bin->mutator_present = FALSE;
		bin->iter_count = 0;
		status = pthread_cond_init(&(bin->ref_cond), NULL);
		assert(!status);
	}

	return bin;
}

void
uck_hb_bin_clear(uck_hb_t hb, uck_hb_id_t bin_id)
{
	uck_hb_bi_t hbistk, *hbi;

	for (hbi = uck_hb_bin_iter_init(&hbistk, hb, bin_id, UCK_ITER_FWD);
	     !UCK_ITER_ISDONE(hbi);
	     hbi = UCK_ITER_REMOVE(hbi, NULL));
}

static void
uck_hb_bin_free(uck_hb_bin_t bin)
{
	int status;

#ifdef DEBUG
	if(uck_ll_size(bin->bin)){
		/* memory leak most likely */
		assert(0);
	}
#endif

	uck_ll_free(bin->bin);

	if(bin->do_lock){
		pthread_mutex_destroy( &(bin->ref_lock) );

		/* destroy locking mechanisms */
		bin->mutator_present = FALSE;
		bin->iter_count = 0;
		status = pthread_cond_destroy(&(bin->ref_cond));
		assert(!status);
	}

	free(bin);
}

int
uck_hb_bin_length(uck_hb_t hb, uck_hb_id_t bin_id)
{
	int length;
	uck_hb_bin_t bin;

	bin = uck_hb_get_bin(hb, bin_id);

	uck_hb_bin_increment_iter_ref(bin);
	length = uck_ll_size(bin->bin);
	uck_hb_bin_decrement_iter_ref(bin);

	return length;
}

uck_hb_t
uck_hb_create(int max_elems,  uck_hb_id_t *bin_ids, uck_comp_lt_t **comp_lts,
		int bin_count, uck_bool_t do_lock)
{
	uck_hb_t hb;
	int i;

	/* set up the hashb_bin itself */
	hb = calloc(1, sizeof(*hb));

	hb->elem_table   = uck_htbl_create(max_elems);
	hb->key_table    = uck_htbl_create(max_elems);
	hb->bin_table    = uck_htbl_create(uck_clp2(bin_count));

	/* create the bins */
	for(i = 0; i < bin_count; i++){
		uck_htbl_insert(hb->bin_table, bin_ids+i, sizeof(*bin_ids),
				uck_hb_bin_create(bin_ids[i], comp_lts[i],
					do_lock));
	}

	hb->do_lock = do_lock;

	if(hb->do_lock){
		/* Initialize the mutex */
		pthread_mutex_init(&(hb->elem_lock), NULL);
		pthread_mutex_init(&(hb->moveto_lock), NULL);
	}

	return hb;
}

int
uck_hb_length(uck_hb_t hb)
{
	int length;

	uck_hb_lock(hb);
	length = uck_htbl_length(hb->elem_table);
	uck_hb_unlock(hb);

	return length;
}

void
uck_hb_clear(uck_hb_t hb)
{
	uck_htbl_iter_t hti;

	UCK_HTBL_FOREACH(hb->bin_table, hti)
		uck_hb_bin_clear(hb,
		    ((uck_hb_bin_t)uck_htbl_iter_data(hti))->id);
}

void
uck_hb_free(uck_hb_t hb)
{
	uck_htbl_iter_t	hti;
	hti = NULL;

	/* free all the bins */
	UCK_HTBL_FOREACH(hb->bin_table, hti){
		uck_hb_bin_free(uck_htbl_iter_data(hti));
	}
	uck_htbl_destroy(hb->bin_table);

	if(hb->do_lock){
		pthread_mutex_destroy( &(hb->elem_lock) );
		pthread_mutex_destroy( &(hb->moveto_lock) );
	}

	uck_htbl_destroy(hb->elem_table);
	uck_htbl_destroy(hb->key_table);

	free(hb);
}

static uck_hb_elem_t
uck_hb_get_elem(uck_hb_t hb, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen)
{
	uck_hb_elem_t elem;
	void *ptr;

	/* table lookup requires locking */
	uck_hb_lock(hb);

	/* find the element */
	if(!uck_htbl_find(hb->elem_table, key, keylen, &ptr)) {
		goto error;
	}

	elem = (uck_hb_elem_t) ptr;

	uck_hb_unlock(hb);
	return elem;

error:
	uck_hb_unlock(hb);
	return NULL;
}

static void*
uck_hb_elem_data(uck_hb_elem_t elem)
{
	return uck_ll_elem_data(elem->elem);
}

int
uck_hb_find(uck_hb_t hb, uck_hb_elem_key_t key, uck_hb_elem_keylen_t keylen,
		void **data)
{
	uck_hb_elem_t elem;

	if(NULL == (elem = uck_hb_get_elem(hb, key, keylen))){
		goto error;
	}

	if(NULL != data)
		*data = uck_hb_elem_data(elem);

	return 0;

error:
	if(NULL != data)
		*data = NULL;

	return -1;
}

static uck_hb_elem_t
uck_hb_bin_insert_elem(uck_hb_bin_t bin, uck_hb_elem_t elem)
{
	elem->bin = bin;
	elem->elem = uck_ll_insert_elem(bin->bin, elem->elem);
	return elem;
}

static uck_hb_elem_t
uck_hb_bin_insert(uck_hb_bin_t bin, void *data)
{
	uck_hb_elem_t elem;

	/* create the hashb_bin element */
	elem = calloc(1, sizeof(*elem));
	elem->bin  = bin;
	elem->elem = uck_ll_insert(bin->bin, data);

	return elem;
}

int
uck_hb_insert(uck_hb_t hb, uck_hb_id_t bin_id, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen, void *data)
{
	uck_hb_elem_t elem;
	uck_hb_key_entry_t key_entry;
	uck_hb_bin_t bin;

	/* get the bin */
	bin = uck_hb_get_bin(hb, bin_id);

	/* we need mutate access to the bin insertion */
	uck_hb_bin_lock_for_mutate(bin);

	/* next we need mutate access to the table */
	uck_hb_lock(hb);

	/* don't support duplicate inserts */
	if(uck_htbl_find(hb->elem_table, key, keylen, NULL)) {
		goto error;
	}

	/* insert it in the bin */
	elem = uck_hb_bin_insert(bin, data);

	/* save the key */
	key_entry = malloc(sizeof(*key_entry) + keylen);
	key_entry->keylen = keylen;
	memcpy(key_entry->key, key, keylen);
	uck_htbl_insert(hb->key_table, &data, sizeof(data), (void *) key_entry);

	if(NULL == elem)
		goto error;

	/* insert the elem in the lookup table */
	uck_htbl_insert(hb->elem_table, key, keylen, (void *) elem);

	/* unlock resources */
	uck_hb_unlock(hb);
	uck_hb_bin_unlock_after_mutate(bin);

	return 0;

error:
	uck_hb_unlock(hb);
	uck_hb_bin_unlock_after_mutate(bin);
	return -1;
}

static void
uck_hb_bin_delete_elem(uck_hb_elem_t elem)
{
	uck_ll_remove_and_free(elem->bin->bin, elem->elem);
	free(elem);
}

static void
uck_hb_bin_remove_elem(uck_hb_elem_t elem)
{
	uck_ll_remove(elem->bin->bin, elem->elem);
}

int
uck_hb_remove(uck_hb_t hb, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen, void **user_data)
{
	uck_hb_elem_t elem;
	uck_hb_bin_t bin;
	uck_hb_key_entry_t key_entry;
	void *ptr;
	void *data;

	elem = NULL;
	bin = NULL;

	/* need elem access to get the bin */
	elem = uck_hb_get_elem(hb, key, keylen);

	if(NULL == elem)
		goto unlocked_error;

	/* we need mutate access to the bin insertion */
	uck_hb_bin_lock_for_mutate(elem->bin);

	/* next we need mutate access to the table */
	uck_hb_lock(hb);

	/* delete the element table entry */
	if( 0 > uck_htbl_delete(hb->elem_table, key, keylen)){
		goto error;
	}

	/* save reference to user data */
	if(NULL != user_data)
		*user_data = uck_hb_elem_data(elem);

	data = uck_hb_elem_data(elem);

	/* look up and free the key info */
	if( 0 > uck_htbl_find(hb->key_table, &data, sizeof(data),
				&ptr)){
		goto error;
	}
	key_entry = (uck_hb_key_entry_t) ptr;
	free(key_entry);

	/* delete the key table entry */
	if( 0 > uck_htbl_delete(hb->key_table, &data, sizeof(data))){
		goto error;
	}

	/* remove the element from the bin */
	bin = elem->bin;
	uck_hb_bin_delete_elem(elem);

	/* unlock resources */
	uck_hb_unlock(hb);
	uck_hb_bin_unlock_after_mutate(bin);

	return 0;

error:
	/* unlock resources */
	uck_hb_unlock(hb);
	uck_hb_bin_unlock_after_mutate(elem->bin);

unlocked_error:
	if(NULL != user_data)
		*user_data = NULL;
	return -1;

}
int
uck_hb_lock_for_update(uck_hb_t hb, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen)
{
	uck_hb_elem_t elem;

	assert(hb->do_lock);

	/* need elem access to get the bin */
	elem = uck_hb_get_elem(hb, key, keylen);

	if(NULL == elem)
		goto error;

	/* we need mutate access to the bin insertion */
	uck_hb_bin_lock_for_mutate(elem->bin);

	return 0;

error:
	return -1;
}

/* element stored by key has had a state change */
int
uck_hb_update(uck_hb_t hb, uck_hb_elem_key_t key, uck_hb_elem_keylen_t keylen)
{
	uck_hb_elem_t elem;

	/* need elem access to get the bin */
	elem = uck_hb_get_elem(hb, key, keylen);

	if(NULL == elem)
		goto error;

	/* check lock invariant */
	if(hb->do_lock){
		assert(pthread_equal(pthread_self(),
					elem->bin->mutate_lock_holder));
	}

	/* remove the element from the bin and re-insert it */
	uck_hb_bin_remove_elem(elem);
	uck_hb_bin_insert_elem(elem->bin, elem);

	/* unlock resources */
	uck_hb_bin_unlock_after_mutate(elem->bin);

	return 0;

error:
	assert(!hb->do_lock);

	return -1;
}

int
uck_hb_lock_for_moveto(uck_hb_t hb, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen)
{
	uck_hb_elem_t elem;

	/* need elem access to get the bin */
	elem = uck_hb_get_elem(hb, key, keylen);
	if(NULL == elem){
		goto error;
	}

	/* we are changing bins, so we need to grab the moveto access, 
	 * preventing dining philospher syndrom
	 */
	uck_hb_moveto_lock(hb);

	/* lock the current bin, so that a mutate to the element prior to
	 * the move won't fubar anyone else
	 */
	uck_hb_bin_lock_for_mutate(elem->bin);

	return 0;

error:
	return -1;
}

int
uck_hb_moveto(uck_hb_t hb, uck_hb_id_t dest, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen)
{
	uck_hb_elem_t elem;
	uck_hb_bin_t dest_bin, old_bin;

	/* need elem access to get the bin */
	elem = uck_hb_get_elem(hb, key, keylen);
	if(NULL == elem){
		goto error;
	}

	dest_bin = uck_hb_get_bin(hb, dest);
	old_bin = elem->bin;

	if(NULL == dest_bin){
		goto error;
	}

	if(hb->do_lock){
		assert(pthread_equal(pthread_self(), hb->moveto_lock_holder));
		assert(pthread_equal(pthread_self(),
					elem->bin->mutate_lock_holder));
	}

	/* we need mutate access to both bins
	 * check for moveto current location 
	 */
	if(old_bin != dest_bin)
		uck_hb_bin_lock_for_mutate(dest_bin);

	/* next we need mutate access to the table */
	uck_hb_lock(hb);

	/* remove the element from the bin and insert it in dest */
	uck_hb_bin_remove_elem(elem);
	uck_hb_bin_insert_elem(dest_bin, elem);

	/* unlock resources */
	uck_hb_unlock(hb);
	uck_hb_bin_unlock_after_mutate(old_bin);
	if(old_bin != dest_bin)
		uck_hb_bin_unlock_after_mutate(dest_bin);
	uck_hb_moveto_unlock(hb);

	return 0;

error:
	assert(NULL != elem || !hb->do_lock);

	if(hb->do_lock){
		uck_hb_moveto_unlock(hb);
		uck_hb_bin_unlock_after_mutate(elem->bin);
	}

	return -1;

}

static uck_hb_bi_t*   uck_hb_bi_next(uck_hb_bi_t*);
//static uck_hb_bi_t*   uck_hb_bi_prev(uck_hb_bi_t*);
static void           uck_hb_bi_finish(uck_hb_bi_t*);
static uck_hb_bi_t*   uck_hb_bi_remove(uck_hb_bi_t*, void**);
static void*          uck_hb_bi_data(uck_hb_bi_t*);
static uck_hb_bi_t*   uck_hb_bi_first(uck_hb_bi_t*);
static uck_hb_bi_t*   uck_hb_bi_moveto(uck_hb_bi_t*, uck_hb_id_t bin_id);

/* defaults to forward */
static const struct uck_hb_bi_ops uck_hb_bi_iter_ops = {
	.iterop_next   = uck_hb_bi_next,
	.iterop_finish = uck_hb_bi_finish,
	.iterop_remove = uck_hb_bi_remove,
	.iterop_data   = uck_hb_bi_data,
	.iterop_first  = uck_hb_bi_first,
	.iterop_moveto = uck_hb_bi_moveto,
};

static uck_hb_bi_t*
uck_hb_bi_next(uck_hb_bi_t *hb_bi)
{
	hb_bi->bin_it_p = UCK_ITER_NEXT(hb_bi->bin_it_p);

	if(NULL == hb_bi->bin_it_p){
		UCK_ITER_FINISH(hb_bi);
		hb_bi = NULL;
	}

	return hb_bi;
}

#if 0
static uck_hb_bi_t*
uck_hb_bi_prev(uck_hb_bi_t *hb_bi )
{
	hb_bi->bin_it_p = UCK_ITER_PREV(hb_bi->bin_it_p);

	if(NULL == hb_bi->bin_it_p){
		UCK_ITER_FINISH(hb_bi);
		hb_bi = NULL;
	}

	return hb_bi;
}
#endif

static void
uck_hb_bi_finish(uck_hb_bi_t *hb_bi)
{
	/* check for already finished */
	if(NULL == hb_bi || NULL == hb_bi->hb)
		return;

	uck_hb_bin_decrement_iter_ref(hb_bi->bin);

	if(NULL != hb_bi->bin_it_p){
		UCK_ITER_FINISH(hb_bi->bin_it_p);
	}

	if(hb_bi->alloc){
		free(hb_bi);
	} else {
		memset(hb_bi, 0x00, sizeof(*hb_bi));
	}
}

static uck_hb_bi_t*
uck_hb_bi_remove(uck_hb_bi_t *hb_bi, void** data)
{
	uck_hb_key_entry_t key_entry;
	uck_hb_elem_t elem;
	void *ptr, *key;

	key = NULL;

	uck_hb_bin_lock_for_iter_mutate(hb_bi->bin);
	uck_hb_lock(hb_bi->hb);

	/* remove the data from the bin */
	hb_bi->bin_it_p = UCK_ITER_REMOVE(hb_bi->bin_it_p, &key);

	if (data != NULL)
		*data = key;

	/* look up the key info */
	if( 0 > uck_htbl_find(hb_bi->hb->key_table, &key, sizeof(key), &ptr)){
		goto error;
	}
	key_entry = (uck_hb_key_entry_t) ptr;

	/* lookup the elem in the elem table */
	if(!uck_htbl_find(hb_bi->hb->elem_table, key_entry->key,
	    key_entry->keylen, &ptr)) {
		goto error;
	}
	elem = (uck_hb_elem_t) ptr;

	/* delete the table entries */
	if( 0 > uck_htbl_delete(hb_bi->hb->elem_table, key_entry->key,
				key_entry->keylen)){
		goto error;
	}

	if( 0 > uck_htbl_delete(hb_bi->hb->key_table, &key, sizeof(key))){
		goto error;
	}

	free(elem);
	free(key_entry);

	uck_hb_unlock(hb_bi->hb);
	uck_hb_bin_unlock_after_mutate(hb_bi->bin);

	/* FINISH does its own locking, so we unlock prior to this */
	if(NULL ==  hb_bi->bin_it_p){
		UCK_ITER_FINISH(hb_bi);
		hb_bi = NULL;
	}

	return hb_bi;

error:
	uck_hb_unlock(hb_bi->hb);
	uck_hb_bin_unlock_after_mutate(hb_bi->bin);
	assert(0);
	abort();
	return NULL;
}

static void*
uck_hb_bi_data(uck_hb_bi_t *hb_bi)
{
	return UCK_ITER_DATA(hb_bi->bin_it_p);
}

static uck_hb_bi_t*
uck_hb_bi_first(uck_hb_bi_t *hb_bi)
{
	hb_bi->bin_it_p = UCK_ITER_FIRST(hb_bi->bin_it_p);

	return hb_bi;
}

static uck_hb_bi_t*
uck_hb_bi_moveto(uck_hb_bi_t *hb_bi, uck_hb_id_t bin_id)
{
	uck_hb_bin_t dest_bin;
	uck_hb_key_entry_t key_entry;
	uck_hb_elem_t elem;
	void *data, *ptr;

	if(NULL == (dest_bin = uck_hb_get_bin(hb_bi->hb, bin_id))){
		goto unlocked_error;
	}

	/* we are changing bins, so we need to grab the moveto access, 
	 * preventing dining philospher syndrom
	 */
	uck_hb_moveto_lock(hb_bi->hb);
	/* we need mutate access to both bins */
	uck_hb_bin_lock_for_iter_mutate(hb_bi->bin);
	uck_hb_bin_lock_for_mutate(dest_bin);

	/* next we need mutate access to the table */
	uck_hb_lock(hb_bi->hb);

	/* look up the element we are moving */
	data = UCK_ITER_DATA(hb_bi->bin_it_p);

	/* look up the key info */
	if( 0 > uck_htbl_find(hb_bi->hb->key_table, &data, sizeof(data),
				&ptr)){
		goto error;
	}
	key_entry = (uck_hb_key_entry_t) ptr;

	/* lookup the elem in the elem table */
	if(!uck_htbl_find(hb_bi->hb->elem_table, key_entry->key,
				key_entry->keylen, &ptr)) {
		goto error;
	}
	elem = (uck_hb_elem_t) ptr;

	elem->bin = dest_bin;
	hb_bi->bin_it_p = UCK_ITER_MOVETO(hb_bi->bin_it_p, dest_bin->bin);

	uck_hb_unlock(hb_bi->hb);
	uck_hb_bin_unlock_after_mutate(hb_bi->bin);
	uck_hb_bin_unlock_after_mutate(dest_bin);
	uck_hb_moveto_unlock(hb_bi->hb);

	if(NULL == hb_bi->bin_it_p){
		UCK_ITER_FINISH(hb_bi);
		hb_bi = NULL;
	}

	return hb_bi;

error:
	uck_hb_unlock(hb_bi->hb);
	uck_hb_bin_unlock_after_mutate(hb_bi->bin);
	uck_hb_bin_unlock_after_mutate(dest_bin);
	uck_hb_moveto_unlock(hb_bi->hb);

unlocked_error:
	assert(0);
	return (void *)-1;
}

uck_hb_bi_t*
uck_hb_bin_iter_init(uck_hb_bi_t *hb_bi, uck_hb_t hb, uck_hb_id_t bin_id,
		uck_iter_type_t type)
{
	uck_hb_bin_t bin;

	memset(hb_bi, 0x00, sizeof(*hb_bi));

	bin = uck_hb_get_bin(hb, bin_id);

	if(0 == uck_ll_size(bin->bin))
		goto error;

	hb_bi->hb  = hb;
	hb_bi->bin = bin;
	uck_list_iter_init(bin->bin, type, &hb_bi->bin_it);
	hb_bi->bin_it_p = &hb_bi->bin_it;

	hb_bi->ops = uck_hb_bi_iter_ops;

	return hb_bi;

error:
	return NULL;
}

uck_hb_bi_t*
uck_hb_bin_iter_create(uck_hb_t hb, uck_hb_id_t bin_id, uck_iter_type_t type)
{
	uck_hb_bi_t *hb_bi, *init;
	uck_hb_bin_t bin;

	/* get the bin they want to iterate */
	bin = uck_hb_get_bin(hb, bin_id);

	/* we need to increment the reference counter
	 * before creating the iterator
	 */
	uck_hb_bin_increment_iter_ref(bin);

	hb_bi = calloc(1, sizeof(*hb_bi));

	init = uck_hb_bin_iter_init(hb_bi, hb, bin_id, type);

	if(NULL == init){
		uck_hb_bin_decrement_iter_ref(bin);
		free(hb_bi);
		goto error;
	}

	init->alloc = TRUE;
	return init;

error:
	return NULL;
}
