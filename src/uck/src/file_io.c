/* file_io.c -- Generic file reader. Implements per-line reading with
 *              optional filter functions defined that can be used to
 *              translate or remove individual lines.
 *
 */

#include <ctypes.h>
__RCSID("$Id: file_io.c 956 2005-01-21 16:36:56Z mheffner $");

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#include "file_io.h"

void file_reader_destroy(file_reader_t **fr_data)
{
	if((*fr_data)->filename != NULL) {
		free((*fr_data)->filename);
	}
	if((*fr_data)->fd != -1) {
		close((*fr_data)->fd);
	}
	
	uck_ll_clear((*fr_data)->filters);
	
	*fr_data = NULL;
}

file_reader_t *file_reader_create(char *filename)
{
	file_reader_t *fr_data;
	
	fr_data = (file_reader_t *)calloc(1,sizeof(file_reader_t));
	if(fr_data == NULL) {
		return NULL;
	}
	
	fr_data->filename = (char *)calloc(1,strlen(filename)+1);
	strcpy(fr_data->filename, filename);
	
	fr_data->filters = uck_ll_create();
	
	fr_data->fd = open(filename, O_RDONLY);

	return fr_data;
}


int file_reader_is_valid(file_reader_t *fr_data)
{
	assert(fr_data != NULL);
	return(fr_data->fd != -1);
}


void file_reader_add_filter(file_reader_t *fr_data, FILTER_PROTOTYPE func)
{
	assert(fr_data != NULL);
	uck_ll_add_tail(fr_data->filters, (void *)func);
}


char *file_reader_getline(file_reader_t *fr_data)
{
	char     buf[4096];
	char    *ptr     = NULL;
	char    *str     = NULL;
	char    *new_str = NULL;
	off_t    offset;
	int      result;
	
	if(fr_data->fd == -1) {
		return(NULL);
	}
	
	do {
		if(new_str != NULL) {
			free(new_str);
		}
		new_str = NULL;
	
		/* Let's get the current file offset. */
		offset = lseek(fr_data->fd, 0, SEEK_CUR);

		/* Clear the read buffer. */
		memset(buf,0,sizeof(buf));
		
		ptr = buf;
		str = buf;
		
		do {
			result = read(fr_data->fd, ptr, 1);
			if ((result == 0) || (*ptr == '\n')) {
				*ptr = '\0';
				break;
			}
			ptr++;
		} while(1);
		
		if(*ptr != '\0') {
			/* No null termination, create one. */
			str = (char *)calloc(1, ptr-buf+2);
			memcpy(str, buf, ptr-buf+1);
		}
	
		/* buf now contains a null-terminated string. */
		/* We apply the filters to the string. */
		new_str = file_reader_apply_filters(fr_data, str);
		if(str != buf) {
			free(str);
		}
	} while((result != 0) && ((new_str == NULL) || (*new_str == '\0'))); /* Need a valid string. */
	
	/* This is either a non-empty string, or it's NULL. Null means EOF. */
	if(result == 0) {
		return NULL;
	}
	return new_str;
}


char *file_reader_apply_filters(file_reader_t *fr_data, char *str)
{
	char *tmp;
	char *ptr;
	FILTER_PROTOTYPE func;
	uck_linklist_iter_t iter;

	tmp  = (char *)calloc(1,strlen(str)+1);
	strcpy(tmp,str);
	
	ptr = tmp;

	for(iter = uck_ll_iter_head(fr_data->filters); iter != NULL; iter = uck_ll_iter_next(iter)) {
		func = (FILTER_PROTOTYPE)uck_ll_iter_data(iter);
		ptr = func(tmp);
		free(tmp);

		if((ptr == NULL) || (*ptr == '\0')) {
			return NULL;
		}
		
		tmp = (char *)calloc(1,strlen(ptr)+1);
		strcpy(tmp,ptr);
		free(ptr);
		ptr = NULL;
	}
	
	return tmp;
}
