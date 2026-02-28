/******************************************************************************
 * File Name: uck_str.c
 *
 * $Id: uck_str.h 4109 2005-08-03 16:19:35Z mheffner $
 ******************************************************************************
 */

#ifndef __UCK_STR_H__
#define __UCK_STR_H__

#include "linklist.h"

typedef struct uck_str_range_set      * rset_t;

/* Takes a list of names and condenses the list down into range-list
 * format foo1,foo2,foo3,foo5 -> foo[1-3,5]. 'condensed_list' is a list
 * where the resuling names will be added to the tail.
 */
int
uck_str_range_condense(uck_linklist_t name_list, uck_linklist_t condensed_list)
	__attribute__ ((nonnull));

/* Takes a list of names and reduces it into a single string buffer. */
int
uck_str_range_condense_buf(uck_linklist_t name_list, char *buf, int buf_len)
	__attribute__ ((nonnull));

/* Creates an rset. */
rset_t
uck_str_range_new(void);

/* Frees an rset. */
void
uck_str_range_free(rset_t *rset);

/* Takes a string and creates a minimal structure that can be walked
 * expanded-entry per expanded-entry using the get_next function.
 */
int
uck_str_range_expand(char *string, rset_t rset)
	__attribute__ ((nonnull));

/* Walks the given range set, filling in 'buf' with the string
 * result of the parsed fields from range_expand.
 * Start and pasnum_in must be zero.
 * forced_pad of zero uses parsed/assumed pad sizes.
 * Returns 0 on no-more-entries, and non-zero otherwise.
 */
int
uck_str_range_get_next(rset_t rset, int start, int passnum_in,
                       char *buf, int buf_len, int forced_pad)
	__attribute__ ((nonnull));

/* Creates the rset for the given string, and expands it to a linklist.
 * Joe likes to break this one, so be careful. :-p
 */
int
uck_str_range_expand_to_ll(char *string, uck_linklist_t ll, int forced_pad)
	__attribute__ ((nonnull));

int uck_str_is_included(rset_t rset, int val);

#endif
