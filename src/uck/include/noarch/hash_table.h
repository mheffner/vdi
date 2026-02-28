/*
 * $Id: hash_table.h 3567 2005-06-24 19:48:18Z mheffner $
 */

#ifndef __HASH_TABLE_H__
#define __HASH_TABLE_H__

#include <ctypes.h>	/* for uck_bool_t */

#include <uck_iter.h>

struct uck_htbl_entry {
	void			*key;
	int			 key_len;
	void			*data;
	int		 	 idx;
	struct uck_htbl_entry	*next, *prev;
};

typedef struct uck_htbl_entry	*uck_htbl_entry_t;
typedef struct uck_htbl_entry	*uck_htbl_iter_t;
typedef struct uck_htbl_entry	*uck_htbl_elem_t;

struct uck_htbl {
	uck_htbl_entry_t	*ht;
	unsigned long		 size;	/* size of container */
	unsigned long		 len;	/* current # contained entries */
};

typedef struct uck_htbl		*uck_htbl_t;

#define UCK_HTBL_FOREACH(htbl, iter)			\
	for (iter = uck_htbl_iter_head(htbl);		\
	     iter != NULL;				\
	     iter = uck_htbl_iter_next(htbl, iter))


/*
 * Prototypes
 * (see source file for explanations)
 */

uck_htbl_t		 uck_htbl_create(unsigned long hash_table_size);
int			 uck_htbl_insert(uck_htbl_t ht, const void *key,
			    int key_len, void *data);
int			 uck_htbl_set(uck_htbl_t ht, const void *key,
			    int key_len, void *data, int autoinsert);
int			 uck_htbl_delete(uck_htbl_t ht, const void *key,
			    int key_len);
void			 uck_htbl_clear(uck_htbl_t ht);
int			 uck_htbl_length(const uck_htbl_t ht);
uck_bool_t		 uck_htbl_find(const uck_htbl_t ht, const void *key,
			    int key_len, void **ret_ptr);
void			 uck_htbl_destroy(uck_htbl_t ht);
void			 uck_htbl_foreach(uck_htbl_t ht,
			    void (*foreach)(void *, void *), void *data);
uck_htbl_iter_t		 uck_htbl_iter_head(uck_htbl_t ht);
uck_htbl_iter_t		 uck_htbl_iter_next(uck_htbl_t ht, uck_htbl_iter_t he);
uck_htbl_iter_t		 uck_htbl_remove_iter(uck_htbl_t ht,
			    uck_htbl_iter_t he);
uck_bool_t		 uck_htbl_iter_key(uck_htbl_iter_t ti, void *key,
			    int *key_len);
void			*uck_htbl_iter_data(const uck_htbl_iter_t ti);

uck_htbl_t		uck_htbl_dup(uck_htbl_t, unsigned long);

/*
 * UCK_ITER INTERFACE 
 */
typedef struct uck_hti_iter uck_hti_t;
struct uck_hti_ops {
	uck_hti_t*	 (*iterop_next)		(uck_hti_t *it);
	/* uck_hti_t*	 (*iterop_prev)		(uck_hti_t *it); */

	void		 (*iterop_finish)	(uck_hti_t *it);

	uck_hti_t*	 (*iterop_remove)	(uck_hti_t *it, void**);

	void*		 (*iterop_data)		(uck_hti_t *it);

	uck_hti_t*	 (*iterop_first)	(uck_hti_t *it);
	uck_hti_t*   	 (*iterop_moveto)	(uck_hti_t*, uck_htbl_t);
};

struct uck_hti_iter{
	uck_htbl_t ht;
	uck_htbl_elem_t index;
	uck_bool_t alloc;
	struct uck_hti_ops ops;
};



uck_hti_t* uck_htbl_iter_init(uck_hti_t *hti, uck_htbl_t ht,
		uck_iter_type_t type);
uck_hti_t* uck_htbl_iter_create(uck_htbl_t ht, uck_iter_type_t type);

#ifdef WITH_PROFILE
void			 uck_htbl_stats(uck_htbl_t ht, int fd,
			    uck_bool_t verbose, buword_t *stat_min,
			    buword_t *stat_max, double *stat_avg);
#endif


#endif /* !__HASH_TABLE_H__ */
