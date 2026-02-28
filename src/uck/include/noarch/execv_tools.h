/* execv_tools.h -- Functions to manage execv data and attributes.
 *
 * $Id: execv_tools.h 976 2005-01-24 17:25:29Z mheffner $
 *
 * Creating argv or arge:
 *   1. Create a uck_ll with data attributes of strings.
 *   2. ARGV entries == 'string'
 *      ARGE entries == 'KEY=value'
 *   3. args = create_arg_list(ll);
 *   4. Results should be freed by you. (explicit copies)
 *   5. ll must be freed by you. (unmodified is returned)
 * 
 *
 */
#ifndef __EXECV_TOOLS_H__
#define __EXECV_TOOLS_H__


#include <stdlib.h>
#include "serial_keyval.h"

static inline char **create_char_pp(int size)
{
	return (char **)calloc(size+1, sizeof(char **));
}

static inline char **create_char_pp_from_ll(uck_linklist_t ll)
{
	uck_linklist_iter_t iter;
	int size = 0;
	
	iter = uck_ll_iter_head(ll);
	while(iter) {
		size++;
		iter = uck_ll_iter_next(iter);
	}
	
	return create_char_pp(size);
}

static inline void free_arg_list(char ***args)
{
	int i;
	for(i = 0; (*args)[i] != NULL; i++) {
		free((*args)[i]);
	}
	free(*args);
	*args = NULL;
}

static inline char **create_arg_list(uck_linklist_t ll)
{
	char **cal_argv;
	uck_linklist_iter_t iter;
	int size = 0;

	cal_argv = create_char_pp_from_ll(ll);
	
	iter = uck_ll_iter_head(ll);
	while(iter) {
		cal_argv[size] = (char *)strdup((char *)uck_ll_iter_data(iter));
		iter = uck_ll_iter_next(iter);
		size++;
	}
	
	return cal_argv;
}


static inline void create_argv_arge_from_skv(uck_linklist_t skv, char ***argv, char ***arge)
{
	uck_linklist_t        ll;
	char                 *ptr;
	char                 *str;
	int i;
	u_int16_t size;
	
	ll = uck_ll_create();
	
	for(i = 0; ((ptr = get_n_value_skv_ll(skv, "ARGV", &size, i)) != NULL); i++) {
		str = (char *)calloc(1, size+1);
		memcpy(str, ptr, size); /* ensure we are null terminated */
		uck_ll_add_tail(ll, str);
		free(ptr);
	}
	*argv = create_arg_list(ll);
	uck_ll_free_func(ll, free);

	ll = uck_ll_create();

	for(i = 0; ((ptr = get_n_value_skv_ll(skv, "ARGE", &size, i)) != NULL); i++) {
		str = (char *)calloc(1, size+1);
		memcpy(str, ptr, size); /* ensure we are null terminated */
		uck_ll_add_tail(ll, str);
		free(ptr);
	}
	*arge = create_arg_list(ll);
	uck_ll_free_func(ll, free);
}



#endif /* __EXECV_TOOLS_H__ */

