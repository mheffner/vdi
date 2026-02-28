/******************************************************************************
 * File Name: uck_str.c
 *
 * $Id: uck_range.h 4109 2005-08-03 16:19:35Z mheffner $
 ******************************************************************************
 */

#ifndef __UCK_RANGE_H__
#define __UCK_RANGE_H__

#include "inttree.h" 

enum uck_range_result {
	UCK_RANGE_SUCCESS,
	UCK_RANGE_FAILURE
};

enum uck_range_errors {
	UCK_RANGE_ERR_NONE,
	UCK_RANGE_ERR_EMPTY_FIELD,   /* '1,,3' */
	UCK_RANGE_ERR_EMPTY_STR,     /* Passed an empty string.        */
	UCK_RANGE_ERR_REVERSE,       /* A range was listed in reverse. */
	UCK_RANGE_ERR_SYNTAX,        /* Syntax error in string.        */
	UCK_RANGE_ERR_NULL           /* Passed a null string or tree.  */
};

/* Takes a string of the form '1-3,5,7-11' with optional zero padding
 * and fills the passed interval tree with values parsed from the string.
 * Tree may be modified even if an error results. Errors are reported into
 * the errors field if it is non-null. Some minor errors may be reported
 * as success (such as an empty field).
 */
enum uck_range_result
uck_range_expand(char *range_string, uck_inttree_t tree,
                 enum uck_range_errors *errors)
	__attribute__ ((nonnull (1, 2)));

#endif /* __UCK_RANGE_H__ */
