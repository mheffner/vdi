/******************************************************************************
 * File Name: uck_str.c
 *
 * $Id: uck_range.c 4109 2005-08-03 16:19:35Z mheffner $
 ******************************************************************************
 */

#include "uck_assert.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "uck_range.h"
#include "inttree.h"

#include <ctype.h>
#include <ctypes.h>
__RCSID("$Id: uck_range.c 4109 2005-08-03 16:19:35Z mheffner $");

#ifdef SUPER_UR_DEBUG
#define uck_range_debug(...) printf(__VA_ARGS__)
#else
#define uck_range_debug(...)
#endif

static void
insert_num(uck_inttree_t tree, long width, long l)
{
	assert(tree != NULL);
	uck_inttree_insert(tree, l, 1, (void *) width);
}

static void
insert_range(uck_inttree_t tree, long width, long l, long r)
{
	assert(tree != NULL);
	assert(l <= r);
	uck_inttree_insert(tree, l, (r - l + 1), (void *) width);
}

static int
get_min_width(uck_inttree_t tree, int width)
{
	int m_width;
	m_width = (int) (long) uck_inttree_min(tree);
	if (m_width == 0) {
		return width;
	}
	return m_width;
}

enum uck_range_result
uck_range_expand(char *range_string, uck_inttree_t tree,
                 enum uck_range_errors *errors)
{
	enum uck_range_errors errors_holder;

	char   *str;
	char   *ptr;

	int range_conv;
	
	int left;
	int left_len;
	int right;
	int right_len;
	int width;
	
	long offset;
	
	if (errors == NULL) {
		errors = &errors_holder;
	}
	
	*errors = UCK_RANGE_ERR_NONE;

	/* NULL strings are errors. */
	if ((range_string == NULL) || (tree == NULL)) {
		*errors = UCK_RANGE_ERR_NULL;
		return UCK_RANGE_FAILURE;
	}
	
	/* Empty strings aren't useful. */
	if (range_string[0] == '\0') {
		*errors = UCK_RANGE_ERR_EMPTY_STR;
		return UCK_RANGE_FAILURE;
	}

	/* Must start with a digit. */
	if (!isdigit(range_string[0])) {
		*errors = UCK_RANGE_ERR_SYNTAX;
		return UCK_RANGE_FAILURE;
	}

	/* Must end with a digit. */
	if (!isdigit(range_string[strlen(range_string) - 1])) {
		*errors = UCK_RANGE_ERR_SYNTAX;
		return UCK_RANGE_FAILURE;
	}
	
	/* String Span -- Match characters in a set, returns length. */
	if (strspn(range_string, "0123456789,-") != strlen(range_string)) {
		*errors = UCK_RANGE_ERR_SYNTAX;
		return UCK_RANGE_FAILURE;
	}

	str = range_string;
	do {
		left   = 0;
		right  = 0;
		offset = 0;

		/* Track the next piece. */
		ptr = strchr(str, ',');
		/* %n doesn't count as a conversion. */
		range_conv = sscanf(str, "%d%n-%d%n",
		  &left,  &left_len,
		  &right, &right_len);
		
		if (range_conv == 0) {
			offset = 0;
			if ((str[0] == ',') || (str[0] == '\0')) {
				/* XXX: Syntax error? ',,' -- We could error here. */
				*errors = UCK_RANGE_ERR_EMPTY_FIELD;
			} else {
				*errors = UCK_RANGE_ERR_SYNTAX;
				return UCK_RANGE_FAILURE;
			}
		} else if (range_conv == 1) {
			/* Single Digit. */
			offset = left_len;

			/* XXX: (S) Interval tree merges break width determinations. */
			/* XXX: (S) Try to cope by using the absolute min available. */
			if (left_len > get_min_width(tree, left_len)) {
				left_len = get_min_width(tree, left_len);
			}

			insert_num(tree, left_len, left);
		} else if (range_conv == 2) {
			/* Range given. */
			/* Adjust the consumed size. */
			right_len = right_len - 1 - left_len;

			offset = left_len + 1 + right_len;

			/* Handle Zero Padding */
			width = 0;
			if (left_len == right_len) {
				/* They are the same length, so we set width for 0-pad. */
				width = left_len;
			}

			/* XXX: (R) Interval tree merges break width determinations. */
			/* XXX: (R) Try to cope by using the absolute min available. */
			if (width > get_min_width(tree, width)) {
				width = get_min_width(tree, width);
			}

			if (right < left) {
				/* Someone's trying to be funny or is confused. */
				/* Require: left < right. */
				*errors = UCK_RANGE_ERR_REVERSE;
				return UCK_RANGE_FAILURE;
			}

			insert_range(tree, width, left, right);
		}	else {
			*errors = UCK_RANGE_ERR_SYNTAX;
			return UCK_RANGE_FAILURE;
		}

		/* Ensure we have what we expect. */		
		if (((ptr != NULL) && ((str+offset) != ptr)) || 
		    ((ptr == NULL) && (str[offset] != '\0'))) {
			*errors = UCK_RANGE_ERR_SYNTAX;
			return UCK_RANGE_FAILURE;
		}

		/* Skip the comma. */
		if (ptr != NULL) {
			ptr++;
		}

		str = ptr;
	} while ((ptr != NULL) && (*ptr != '\0'));
	
	return UCK_RANGE_SUCCESS;
}
