/******************************************************************************
 * File Name: uck_lib.h
 *
 * $Id: uck_lib.h 3680 2005-07-06 14:40:14Z njones $
 ******************************************************************************
 */

#ifndef __UCK_LIB_H__
#define __UCK_LIB_H__

#ifndef __UCK_LIB_INTERNALS__
typedef void * uck_lib_t;
#endif

enum uck_lib_result {
	UCK_LIB_RESULT_SUCCESS,
	UCK_LIB_RESULT_ACCESS,
	UCK_LIB_RESULT_FAIL
};

/* Error messages persist until the next call on the uck_lib
 * object. The strings are static constants from dlerror().
 * Non-error is indicated by a NULL return.
 */
char *              uck_lib_error(uck_lib_t uck_lib)
	__attribute__ ((nonnull));

/* Returns SUCCESS, FAIL, or ACCESS. ACCESS indicates the file is
 * missing or read permission is denied. uck_lib is not allocated
 * unless this returns with SUCCESS. Path provides an identical
 * interface as dlopen() with NULL giving the application. Any
 * loaded library is immediately resolved and opened locally which
 * only allows symbol() access to the symbols in the library. If
 * the symbols in the library/module are not resolvable when loading,
 * it will return with a failure, and will not allocate uck_lib.
 */
enum uck_lib_result uck_lib_open(uck_lib_t *uck_lib, char *path,
                                 const char **errmsg)
	__attribute__ ((nonnull (1)));

/* **ptr is the symbol reference. symbol is symbol to resolve.
 * On failure ptr will not have been set. Otherwise ptr is set
 * to the resolved value, be it NULL or otherwise. Only on return
 * of FAIL is the call a failure.
 */
enum uck_lib_result uck_lib_symbol(uck_lib_t uck_lib, char *symbol, void **ptr)
	__attribute__ ((nonnull));

/* Calls to close the library/plugin. Deallocates the structure, and
 * possibly returns an error via the final_error structure and FAIL.
 */
enum uck_lib_result uck_lib_close(uck_lib_t *uck_lib, const char **errmsg)
	__attribute__ ((nonnull));

#endif
