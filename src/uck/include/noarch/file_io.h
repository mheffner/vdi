/* file_io.h -- Generic file reader. Implements per-line reading with 
 *              optional filter functions defined that can be used to 
 *              translate or remove individual lines. 
 * 
 * $Id: file_io.h 426 2004-10-12 02:06:21Z njones $ 
 *
 * -- NEEDS WORK STILL --
 */
#ifndef __FILE_IO_H__
#define __FILE_IO_H__
			
#include "linklist.h"

typedef char *(*FILTER_PROTOTYPE)(char*);    /* char *func(char *str) */

struct file_reader_s {
	int              fd;
	char            *filename;
	uck_linklist_t  filters;
};

typedef struct file_reader_s file_reader_t;

void           file_reader_destroy(file_reader_t **fr_data);
file_reader_t *file_reader_create(char *filename);
int            file_reader_is_valid(file_reader_t *fr_data);
void           file_reader_add_filter(file_reader_t *fr_data, FILTER_PROTOTYPE);
char          *file_reader_getline(file_reader_t *fr_data);
char          *file_reader_apply_filters(file_reader_t *fr_data, char *str);

#endif /* !__FILE_IO_H__ */
