/*
 * $Id: uck_hashbin.h 3859 2005-07-15 20:04:25Z jruscio $
 */

#ifndef __UCK_HASHBIN_H__
#define __UCK_HASHBIN_H__

#include <sys/types.h>
#include <stdint.h>

#include <ctypes.h>
#include <uck_iter.h>
#include <uck_list_iter.h>

typedef struct uck_hashbin * uck_hb_t;
typedef uint16_t             uck_hb_id_t;
typedef void*                uck_hb_elem_key_t;
typedef uint16_t             uck_hb_elem_keylen_t;
typedef struct uck_hb_bin    *uck_hb_bin_t;

uck_hb_t uck_hb_create(int max_elems,  uck_hb_id_t *bin_ids,
		uck_comp_lt_t **comp_lts, int bin_count, uck_bool_t do_lock);

void uck_hb_free(uck_hb_t hb);

int uck_hb_insert(uck_hb_t hb, uck_hb_id_t cid, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen, void *data);

int uck_hb_find(uck_hb_t hb, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen, void **data);

int uck_hb_lookup_bin(uck_hb_t hb, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen, uck_hb_id_t *bin_id);

int uck_hb_lock_for_update(uck_hb_t hb, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen);

int uck_hb_update(uck_hb_t hb, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen);

int uck_hb_lock_for_moveto(uck_hb_t hb, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen);

int uck_hb_moveto(uck_hb_t hb, uck_hb_id_t dest, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen);

int uck_hb_remove(uck_hb_t hb, uck_hb_elem_key_t key,
		uck_hb_elem_keylen_t keylen, void **elem);

int uck_hb_length(uck_hb_t hb);

void uck_hb_clear(uck_hb_t hb);


/* New standardized iterator interface */
typedef struct uck_hb_bin_iter uck_hb_bi_t;

struct uck_hb_bi_ops {
	uck_hb_bi_t*	(*iterop_next)		(uck_hb_bi_t *it);
	//uck_hb_bi_t*	(*iterop_prev)		(uck_hb_bi_t *it);
	void		(*iterop_finish)	(uck_hb_bi_t *it);
	uck_hb_bi_t*	(*iterop_remove)	(uck_hb_bi_t *it, void**);
	void*		(*iterop_data)		(uck_hb_bi_t *it);
	uck_hb_bi_t*	(*iterop_first)		(uck_hb_bi_t *it);
	uck_hb_bi_t*   	(*iterop_moveto)	(uck_hb_bi_t*, uck_hb_id_t);
};

struct uck_hb_bin_iter{
	uck_hb_t hb;
	uck_hb_bin_t bin;
	uck_li_t bin_it;
	uck_li_t *bin_it_p;
	uck_bool_t alloc;
	struct uck_hb_bi_ops ops;
};

uck_hb_bi_t* uck_hb_bin_iter_init(uck_hb_bi_t *it, uck_hb_t hb, uck_hb_id_t id,
		uck_iter_type_t type);

uck_hb_bi_t* uck_hb_bin_iter_create(uck_hb_t hb, uck_hb_id_t id,
		uck_iter_type_t type);

void uck_hb_bin_clear(uck_hb_t hb, uck_hb_id_t bin_id);
int uck_hb_bin_length(uck_hb_t hb, uck_hb_id_t bin_id);


#endif /* !__UCK_HASHBIN_H__ */
