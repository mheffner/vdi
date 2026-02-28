/******************************************************************************
 * File Name: uck_lib.c
 *
 * $Id: uck_lib.c 3675 2005-07-05 23:04:02Z njones $
 ******************************************************************************
 */

#include "uck_assert.h"

#include <stdlib.h>
#include <unistd.h>
#include <dlfcn.h>

#include <ctypes.h>
__RCSID("$Id: uck_lib.c 3675 2005-07-05 23:04:02Z njones $");

#define __UCK_LIB_INTERNALS__
typedef struct uck_lib_data * uck_lib_t;

#include "uck_lib.h"


struct uck_lib_data {
	void *handle;
	char *errmsg;
};

char *
uck_lib_error(uck_lib_t uck_lib)
{
	char *errormsg;

	assert(uck_lib         != NULL);
	assert(uck_lib->handle != NULL);

	errormsg = uck_lib->errmsg;
	uck_lib->errmsg = NULL;

	return uck_lib->errmsg;
}

enum uck_lib_result
uck_lib_open(uck_lib_t *uck_lib, char *path, const char **errmsg)
{
	void *handle;

	assert(uck_lib != NULL);
	
	if (errmsg != NULL) {
		*errmsg = NULL;
	}

	if (path != NULL) {
		if (access(path, F_OK | R_OK) == -1) {
			return UCK_LIB_RESULT_ACCESS;
		}
	}

	handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);

	if (handle == NULL) {
		if (errmsg != NULL) {
			*errmsg = dlerror();
		}
		return UCK_LIB_RESULT_FAIL;
	}

	*uck_lib = calloc(1, sizeof(struct uck_lib_data));

	(*uck_lib)->handle = handle;
	(*uck_lib)->errmsg = NULL;

	return UCK_LIB_RESULT_SUCCESS;
}

enum uck_lib_result
uck_lib_symbol(uck_lib_t uck_lib, char *symbol, void **ptr)
{
	assert(uck_lib         != NULL);
	assert(symbol          != NULL);

	dlerror(); /* Drain the error message out. */
	uck_lib->errmsg = NULL;

	*ptr = dlsym(uck_lib->handle, symbol);

	uck_lib->errmsg = dlerror();
	if (uck_lib->errmsg != NULL) {
		*ptr = NULL;
		return UCK_LIB_RESULT_FAIL;
	}

	return UCK_LIB_RESULT_SUCCESS;
}

enum uck_lib_result
uck_lib_close(uck_lib_t *uck_lib, const char **errmsg)
{
	int result;

	if (errmsg != NULL) {
		*errmsg = NULL;
	}

	result = dlclose((*uck_lib)->handle);

	(*uck_lib)->handle = NULL;
	(*uck_lib)->errmsg = NULL;
	free(*uck_lib);

	if (result != 0) {
		if (errmsg != NULL) {
			*errmsg = dlerror();
		}
		return UCK_LIB_RESULT_FAIL;
	}

	return UCK_LIB_RESULT_SUCCESS;
}

