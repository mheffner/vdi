/******************************************************************************
 * File Name: uck_str.c
 *
 * $Id: uck_str.c 4109 2005-08-03 16:19:35Z mheffner $
 ******************************************************************************
 */

#include "uck_assert.h"
#include "linklist.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "uck_range.h"
#include "uck_str.h"
#include "inttree.h"

#include <ctypes.h>
__RCSID("$Id: uck_str.c 4109 2005-08-03 16:19:35Z mheffner $");

#ifdef SUPER_US_DEBUG
#define uck_str_debug(...) printf(__VA_ARGS__)
#else
#define uck_str_debug(...)
#endif

enum range_identity {
	RI_STRING,
	RI_NUMBER,
	RI_TREE
};

struct uck_str_range_position {
	enum range_identity  ident;
	union {
		char          *string;
		long           number;
		uck_inttree_t  tree;
	};

	long               passnum_in;  /* What we got.  */
	long               passnum_out; /* What we give. */

	long               used;
	long               tree_iter_last_left_at;
	uck_inttree_iter_t tree_iter;
};

typedef struct uck_str_range_position * rpos_t;

struct uck_str_range_set {
	struct uck_str_range_position **pos;
	long count;
};

rset_t
uck_str_range_new(void)
{
	return (rset_t) calloc(1, sizeof(struct uck_str_range_set));
}

void
uck_str_range_free(rset_t *rset)
{
	int i;
	rpos_t rpos;
	for (i = 0; i < (*rset)->count; i++) {
		rpos = (*rset)->pos[i];
		switch(rpos->ident) {
			case RI_STRING:
				free(rpos->string);
				rpos->string = NULL;
				break;
			case RI_NUMBER:
				rpos->number = 0;
				break;
			case RI_TREE:
				uck_inttree_destroy(rpos->tree);
				rpos->tree = NULL;
				break;
		}
		rpos->ident = 999;
		free(rpos);
	}
	free((*rset)->pos);
	(*rset)->pos = NULL;
	free(*rset);
	*rset = NULL;
}

static void
add_set(rset_t rset, enum range_identity ident)
{
	int size;
	assert(rset != NULL);

	size = (rset->count+1) * sizeof(struct uck_str_range_position *);

	rset->pos = (struct uck_str_range_position **)
	            realloc(rset->pos, size);
	rset->pos[rset->count] = (struct uck_str_range_position *)
	            calloc(1, sizeof(struct uck_str_range_position));
	
	rset->pos[rset->count]->ident   = ident;
	rset->pos[rset->count]->passnum_in  = 0;
	rset->pos[rset->count]->passnum_out = 0;
	rset->count++;
}

static void
add_string(rset_t rset, char *string)
{
	assert(rset != NULL);
	add_set(rset, RI_STRING);
	rset->pos[rset->count - 1]->string = string;
}

static void
add_tree(rset_t rset)
{
	assert(rset != NULL);
	add_set(rset, RI_TREE);
	rset->pos[rset->count - 1]->tree = uck_inttree_create(TRUE, NULL);
}

static enum uck_range_result
insert_range(rset_t rset, char *range_string, enum uck_range_errors *errors, long *len)
{
	enum uck_range_result r;
	uck_inttree_t tree;
	assert(rset != NULL);
	assert(rset->pos[rset->count - 1]->ident == RI_TREE);
	tree = rset->pos[rset->count - 1]->tree;

	r = uck_range_expand(range_string, tree, errors);
	*len = uck_inttree_total_length(tree);
	return r;
}

struct rangecmp_element {
	char *orig;
	char *str;
	int   num;
	int   pad_width;
	int   num_width;
	int   has_num;
};

static struct rangecmp_element *
rangecmp_split(char *name)
{
	char buf[1124] __attribute__ ((unused));
	char format[80] __attribute__ ((unused));

	char  str[1024];
	char  str_num[1024];

	int   has_num;
	int   num;
	int   num_width;
	int   pad_width;

	int   conv;

	struct rangecmp_element *re;

	/* Format: abcdefg[0...0]12345 */
	conv = sscanf(name, "%[^0-9]%[0-9]", str, str_num);

	num       = 0;
	has_num   = 0;
	num_width = 0; /* decimal number */
	pad_width = 0; /* Padded decimal number */

	if (conv == 2) {
		conv = sscanf(str_num, "%d", &num);
		if (conv == 1) {
			/* We have a number! Get the width of the string. */
			pad_width = strlen(str_num);

			if(pad_width + strlen(str) != strlen(name)) {
				/* This isn't a simple StrInt set. */
				has_num = 0;
				strncpy(str, name, sizeof(str)-1);
			} else {
				has_num = 1;
				if ((str_num[0] != '0') || (pad_width == 1)) {
					num_width = pad_width; /* We might not have a pad. */
					pad_width = 0;
				}
				/* Create a format that will reproduce the name. */
#ifdef DEBUG
				sprintf(buf, "%s%0*d", str, pad_width, num);
				if (strcmp(buf, name) != 0) {
					abort();
				}
#endif
			}
		}	else {
			/* Ok... so we converted two but didn't get a number. :-/ */
			/* Copy the name, we can't alpha-num sort. */
			strncpy(str, name, sizeof(str)-1);
		}
	} else {
		/* 'str' is now the parsed name. */
		strncpy(str, name, sizeof(str)-1);
	}

	re = calloc(1, sizeof(struct rangecmp_element));
	re->orig      = strdup(name);
	uck_str_debug("re->orig = %p (%s)\n", re->orig, re->orig);
	re->str       = strdup(str);
	re->has_num   = has_num;
	re->num       = num;
	re->num_width = num_width;
	re->pad_width = pad_width;

	return re;
}

static void
rangecmp_free(struct rangecmp_element **re)
{
	free((*re)->orig);
	free((*re)->str);
	(*re)->orig = NULL;
	(*re)->str  = NULL;
	(*re)->num     = -1;
	(*re)->has_num = -1;
	free(*re);
	*re = NULL;
}

static int
rangecmp_si(char *p1, char *p2)
{
	int result;

	struct rangecmp_element *left;
	struct rangecmp_element *right;

	left  = *((struct rangecmp_element **)p1);
	right = *((struct rangecmp_element **)p2);

	result = strcmp(left->str, right->str);
	if (left->has_num && right->has_num) {
		/* Both are stringINT pairight->str. */
		if (result == 0) { /* Same string, check numberight->str now */
			if        (left->num == right->num) {
				uck_str_debug("2X: %s %s EQUAL\n", left->str, right->str);
				return 0;
			} else if (left->num > right->num) {
				uck_str_debug("2X: %s %s RIGHT\n", left->str, right->str);
				return 1;
			} else {
				uck_str_debug("2X: %s %s LEFT\n", left->str, right->str);
				return -1;
			}
		} else {
			/* Strings are different. Return based on that. */
			uck_str_debug("2X: %s %s %d\n", left->str, right->str, result);
			return result;
		}
	} else if (left->has_num) { /* Left StrNum, Right Str */
		/* amd0, marlin -- Special case: marlin marlin4 */
		uck_str_debug("Left: %s %s %d\n", left->str, right->str, result);
		if (result == 0) { /* Same base string, but L has number */
			return 1; /* Num goes second. */
		}
		return result;
	} else if (right->has_num) { /* Left Str, Right StrNum */
		/* marlin, amd0 */
		uck_str_debug("Right: %s %s %d\n", left->str, right->str, result);
		if (result == 0) { /* Same base string, but R has number */
			return -1;
		}
		return result;
	} else if (!left->has_num && !right->has_num) {
		/* marlin, bruce */
		uck_str_debug("Str: %s %s %d\n", left->str, right->str, result);
		return result;
	} else {
		/* Something broke. */
		assert(0);
	}

	abort();
	return 0;
}

static int
width_ok(struct rangecmp_element *re, int width)
{
	if (re->pad_width == width) {
		return 1;
	}

	if (re->pad_width != 0) {
		return 0;
	}

	if (re->num_width >= width) {
		return 1;
	}

	return 0;
}

static int
width_pick(struct rangecmp_element *re)
{
	if (re->pad_width) {
		return re->pad_width;
	}
	return re->num_width;
}

/* Takes a list of names and condenses the list down into range-list
 * format foo1,foo2,foo3,foo5 -> foo[1-3,5]. 'conensed_list' is a list
 * where the resuling names will be added to the tail.
 */
int
uck_str_range_condense(uck_linklist_t name_list, uck_linklist_t condensed_list)
{
	uck_linklist_iter_t    iter;
	char                   setbuf[4096];
	char                   fullbuf[4096];
	char                  *ptrbuf;
	char                  *ptr;
	int                    i;
	int                    j;
	int                    len;

	int left;
	int right;
	int width;

	struct rangecmp_element **re;
	struct rangecmp_element  *last;

	uck_str_debug("\n");

	/* +1 so we can force the last element to fall out. */
	re = calloc(uck_ll_size(name_list)+1, sizeof(struct rangecmp_element *));

	i = 0;
	UCK_LL_FOREACH_FWD(name_list, iter) {
		ptr   = uck_ll_iter_data(iter);
		re[i] = rangecmp_split(ptr);
		i++;
	}

	qsort(re, i, sizeof(struct rangecmp_element *), (void *) rangecmp_si);

	/* Forge the last entry. Make the values fall out. */
	re[i] = rangecmp_split("z0");
	re[i]->str[0] = '\0';

	last  = NULL;
	left  = -1;
	right = -1;
	width = 0;

	if (re[0]->has_num) {
		last  = re[0];
		left  = re[0]->num;
		right = re[0]->num;
		width = width_pick(re[0]);
		j = 1;
	} else {
		uck_ll_add_tail(condensed_list, strdup(re[0]->str));
		j = 1;
	}

	setbuf[0] = '\0';
	ptrbuf    = setbuf;
	for(; j <= i; j++) {
		uck_str_debug("re[%d]: %s\n", j, re[j]->orig);
		uck_str_debug("re[%d]: %s\n", j, re[j]->str);
		uck_str_debug("re[%d]: %d\n", j, re[j]->num);
		if (last == NULL) {
			/* No open sets. */
			if (re[j]->has_num) {
				/* We can try to open a set. */
				last  = re[j];
				left  = re[j]->num;
				right = re[j]->num;
			} else {
				/* Just a string, so we copy and move on. */
				uck_ll_add_tail(condensed_list, strdup(re[j]->orig));
				last  = NULL;
				left  = -1;
				right = -1;
				setbuf[0] = '\0';
				ptrbuf    = setbuf;
			}
		} else {
			/* We are processing existing sets... */
			if (strcmp(re[j]->str, last->str) == 0) {
				/* Part of the current set. */
				if ((re[j]->num == (right+1)) && width_ok(re[j], width)) {
					/* Adding to the range. */
					right++;
				} else {
					/* Save the range. */
					if (ptrbuf != setbuf) {
						/* We're not starting a set, so add a comma. */
						*ptrbuf = ',';
						ptrbuf++;
					}
					if (left == right) {
						/* Single digit. */
						len = sprintf(ptrbuf, "%0*d", width, left);
						ptrbuf += len;
					} else {
						/* Range */
						len = sprintf(ptrbuf, "%0*d-%0*d", width, left, width, right);
						ptrbuf += len;
					}

					left  = re[j]->num;
					right = re[j]->num;
					width = width_pick(re[j]);
				}
			} else {
				/* New set. */
				if (ptrbuf == setbuf) {
					/* No set exists yet... */
					if (left == right) {
						/* Single digit, use original. */
						uck_ll_add_tail(condensed_list, strdup(last->orig));
					} else {
						/* Single range, create new. */
						sprintf(fullbuf, "%s[%0*d-%0*d]", last->str,
						        width, left, width, right);
						uck_ll_add_tail(condensed_list, strdup(fullbuf));
					}
				} else {
					/* We've been building a set. */
					if (left == right) {
						/* Single digit, append to existing set. */
						sprintf(fullbuf, "%s[%s,%0*d]", last->str, setbuf,
						        width, left);
					} else {
						/* Single range, append to existing set. */
						sprintf(fullbuf, "%s[%s,%0*d-%0*d]", last->str, setbuf,
						        width, left, width, right);
					}
					uck_ll_add_tail(condensed_list, strdup(fullbuf));
				}

				if (re[j]->has_num) {
					/* We can try to open a set. */
					last  = re[j];
					left  = re[j]->num;
					right = re[j]->num;
				} else {
					/* Just a string, so we copy and move on. */
					uck_ll_add_tail(condensed_list, strdup(re[j]->orig));
					last  = NULL;
					left  = -1;
					right = -1;
					setbuf[0] = '\0';
					ptrbuf    = setbuf;
				}
			}
		}
	}

	for(j = 0; j <= i; j++) {
		rangecmp_free(&(re[j]));
	}
	free(re);
	last = NULL;

	return 0;
}

int
uck_str_range_condense_buf(uck_linklist_t name_list, char *buf, int buf_len)
{
	uck_linklist_t ll;
	char *str;
	char *ptr;
	int consumed;
	int len;

	assert(name_list != NULL);
	assert(buf != NULL);
	assert(buf_len > 0);

	ll = uck_ll_create();
	uck_str_range_condense(name_list, ll);
	
	consumed = 0;
	ptr = buf;
	while((consumed < buf_len) && ((str = uck_ll_pop_head(ll)) != NULL)) {
		len = strlen(str);
		memcpy(ptr, str, len);
		free(str);
		ptr[len] = ',';

		ptr      += len + 1;
		consumed += len + 1;
	}

	/* release resources */
	uck_ll_free(ll);

	if (consumed > 0) {
		if (ptr[-1] == ',') {
			ptr--; /* Back up so we kill the last comma. */
		}
	}

	*ptr = '\0';
	return consumed;
}

int
uck_str_range_expand(char *string, rset_t rset)
{
	enum uck_range_errors errors;
	char    name[1024];
	char   range[1024];
	char    tail[1024];

	char   *str;

	int str_conv;
	
	int i;
	long l;
	
	name[0]  = '\0';
	range[0] = '\0';
	tail[0]  = '\0';
	str_conv = sscanf(string, "%1000[^[][%1000[0-9,-]]%s", name, range, tail);

	if (str_conv == 1) {
		add_string(rset, strdup(name));
		return 1;
	}

	if (str_conv > 1) {
		add_string(rset, strdup(name));
		return uck_str_range_expand(string + strlen(name), rset);
	}

	if (str_conv == 0) {
		/* This could just be a range. "[1-20]" */
		name[0]  = '\0';
		range[0] = '\0';
		tail[0]  = '\0';
		str_conv = sscanf(string, "[%1000[0-9,-]]%s", range, tail);

		if (str_conv == 1) {
			/* We should have a range. It might be broken, test it. */
			if (string[1+strlen(range)] != ']') {
				/* We don't have a closing bracket! Mark failure. */
				str_conv  = 0;
			}
		}

		str_conv += 1;
	}

	/* name[range] -- Name + bracket + range + bracket */
	i = strlen(name) + 1 + strlen(range) + 1;

	if ((str_conv == 1) || (string[i-1] != ']')) {
		/* We didn't get any brackets. */
		/* Or we failed to close a bracket. */
		add_string(rset, strdup(string));
		return 1;
	}

	str = range;
	add_tree(rset);
	switch(insert_range(rset, str, &errors, &l)) {
		case UCK_RANGE_SUCCESS:
			break;
		case UCK_RANGE_ERR_REVERSE:
			return -2;
		default:
			return -1;
	}

	if (str_conv == 3) {
		return l * uck_str_range_expand(tail, rset);
	}
	return l;
}

int
uck_str_range_get_next(rset_t rset, int start, int passnum_in,
                       char *buf, int buf_len, int forced_pad)
{
	char new_buf[1024];
	char tmp[255];
	rpos_t rpos = NULL;

	int result = 0;

	long left = 0;
	long len  = 0;
	int width = 0;
	
	assert(buf_len > 0);

	if (start == 0) {
		buf[0] = '\0';
	}
	
	if (start >= rset->count) {
		if (rset->count == 0) {
			return 0;
		}
		/* At the end of the data. Return out. */
		return -1;
	}
	
	rpos = rset->pos[start];
	
	if (passnum_in == 0) {
		passnum_in = rpos->passnum_in;
		if (passnum_in == 0) {
			passnum_in = 1;
		}
	}

	if        (rpos->ident == RI_STRING) {
		if (rpos->used) {
			/* We're expired... */
			return 0;
		}
		strncat(buf, rpos->string, buf_len-1);
		uck_str_debug("New string: '%s' '%s'\n", buf, rpos->string);
		result = uck_str_range_get_next(rset, start+1, passnum_in, buf, buf_len, forced_pad);
		uck_str_debug(" -- S Result: %d\n", result);
		if ((result == -1) || (result == 1)) {
			/* We are last, or we only have one value anyway. */
			result = 1;
			if (start == 0) {
				rpos->used = 1;
			}
		}
	} else if (rpos->ident == RI_NUMBER) {
		if (rpos->used) {
			/* We're expired... */
			return 0;
		}

		width = 1;
		if (forced_pad) {
			width = forced_pad;
		}

		snprintf(tmp, sizeof(tmp), "%0*ld", width, rpos->number);
		strncat(buf, tmp, buf_len-1);
		uck_str_debug("New number: '%s' '%ld'\n", buf, rpos->number);
		result = uck_str_range_get_next(rset, start+1, passnum_in, buf, buf_len, forced_pad);
		uck_str_debug(" -- N Result: %d", result);
		if ((result == -1) || (result == 1)) {
			/* We are last, or we only have one value anyway. */
			result = 1;
			if (start == 0) {
				rpos->used = 1;
			}
		}
	} else if (rpos->ident == RI_TREE)   {
		do {
			uck_str_debug(" -- T start\n");

			/* We loop this to get through all of our elements. */
			/* It really only happens twice at most though.     */

			if ((passnum_in != rpos->passnum_in) || ((rpos->tree_iter == NULL) && ((!rpos->used)))) {
				if (passnum_in != rpos->passnum_in) {
					rpos->passnum_out++;
				}
				rpos->passnum_in = passnum_in;

				uck_str_debug("New iter (%ld)\n", rpos->passnum_out);

				rpos->tree_iter = uck_inttree_iter_start(rpos->tree, UCK_INTTREE_INORDER);
				rpos->used          = 1;
				rpos->tree_iter_last_left_at  = 0;
			}

			if (rpos->tree_iter == NULL) {
				/* Nothing left. */
				uck_str_debug("New iter empty\n");
				return 0;
			}

			uck_inttree_iter_interval(rpos->tree_iter, &left, &len);

			/* We store the width as the data. */
			width = (int) (long) uck_inttree_iter_data(rpos->tree_iter);

			uck_str_debug(" -- left %ld, len %ld\n", left, len);

			if (forced_pad) {
				width = forced_pad;
			}

			/* Make a copy of the old buffer so we can change it. */
			snprintf(new_buf, sizeof(new_buf), "%s%0*ld",
			         buf, width, left+rpos->tree_iter_last_left_at);

			result = uck_str_range_get_next(rset, start+1, rpos->passnum_out,
			              new_buf, sizeof(new_buf), forced_pad);

			uck_str_debug(" -- T Result: %d\n", result);

			if (result != 2) {
				/* We only change spots when we run out of recursion. */
				/* 2 is the only case we should keep calling in. */
				rpos->tree_iter_last_left_at++;
				rpos->passnum_out++;
				uck_str_debug(" -- Index shift\n");
			}

			if (result != 0) {
				/* We have something, so we copy it back */
				strncpy(buf, new_buf, buf_len);
				result = 2; /* We can have many... so let them call! */
				uck_str_debug(" -- T string: %s\n", buf);
			}

			assert(rpos->tree_iter_last_left_at <= len);
			if (rpos->tree_iter_last_left_at == len) {
				/* We've used the whole range. Move on. */
				rpos->tree_iter = uck_inttree_iter_next(rpos->tree_iter);
				rpos->tree_iter_last_left_at  = 0;
				uck_str_debug(" -- T shift: %ld\n", rpos->passnum_out);
			}
		} while(result == 0);
	} else {
		abort();
	}

	return result;
}

int
uck_str_range_expand_to_ll(char *string, uck_linklist_t ll, int forced_pad)
{
	rset_t rset;
	char  buf[4096];
	
	rset = uck_str_range_new();
	memset(buf, 0, sizeof(buf));
	
	uck_str_range_expand(string, rset);
	
	while(uck_str_range_get_next(rset, 0, 0, buf, sizeof(buf), forced_pad)) {
		uck_ll_add_tail(ll, strdup(buf));
	}
	
	return uck_ll_size(ll);
}

/* XXX: Help! */
int
uck_str_is_included(rset_t rset, int val)
{

	if (rset->pos[0]->ident == RI_STRING) {
		char buf[64];

		sprintf(buf, "%d", val);
		return strcmp(rset->pos[0]->string, buf) == 0;
	} else if (rset->pos[0]->ident == RI_NUMBER)
		return rset->pos[0]->number == val;
	else
		/* should return whether this value is in the interval tree */
		return uck_inttree_find_interval(rset->pos[0]->tree,
		    (buword_t)val, (buword_t)1, NULL);
}
