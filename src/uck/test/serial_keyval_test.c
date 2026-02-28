/* serial_keyval_test.c -- A hash-list that serializes into a single string.
 * 
 * $Id: serial_keyval_test.c 424 2004-10-12 02:04:37Z njones $
 *
 * Test functions.
 * Exits with 0 on normal termination.
 * Exits with a signal/assert on failure.
 *
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#include <netinet/in.h>

#include "serial_keyval.h"
#include "linklist.h"

int test1(void)
{
	uck_linklist_t old_list = uck_ll_create();
	uck_linklist_t new_list = uck_ll_create();

	uck_linklist_iter_t iter1;
	uck_linklist_iter_t iter2;

	serial_keyval_t *ptr1 = NULL;
	serial_keyval_t *ptr2 = NULL;

	u_int32_t size1;
	
	int fd = -1;

	char       *str_list;
	
	add_ll_skv_entry(old_list,"key1","value1", 7);
	add_ll_skv_entry(old_list,"key2","value2", 7);
	add_ll_skv_entry(old_list,"key3","value3", 7);
	add_ll_skv_entry(old_list,"key4","value4", 7);
	add_ll_skv_entry(old_list,"key5","value5", 7);
	add_ll_skv_entry(old_list,"key6","value6", 7);
	add_ll_skv_entry(old_list,"key7","value7", 7);
	add_ll_skv_entry(old_list,"key8","value8", 7);

	str_list = serialize_ll_skv(old_list, &size1);
	unlink("serialized.data1");
	fd = open("serialized.data1", O_CREAT|O_TRUNC|O_WRONLY, 0644);
	write(fd, str_list, size1);
	close(fd);
	
	new_list = tokenize_ll_skv(str_list);
	free(str_list);

	str_list = serialize_ll_skv(old_list, &size1);
	unlink("serialized.data2");
	fd = open("serialized.data2", O_CREAT|O_TRUNC|O_WRONLY, 0644);
	write(fd, str_list, size1);
	close(fd);
	
	iter1 = uck_ll_iter_head(old_list); 
	iter2 = uck_ll_iter_head(new_list); 
	do {
		assert(iter1 != NULL);
		assert(iter2 != NULL);
		
		ptr1 = uck_ll_iter_data(iter1);
		ptr2 = uck_ll_iter_data(iter2);
		
		printf("Keys: -%s- -%s-\nValues: -%s- -%s-\n\n",
		       ptr1->keyname, ptr2->keyname,
					 ptr1->data,   ptr2->data);
		assert(strcmp(ptr1->keyname,ptr2->keyname) == 0);
		assert(ptr1->d_len == ptr2->d_len);
		assert(memcmp(ptr1->data,ptr2->data,ptr1->d_len) == 0);
		
		
		iter1 = uck_ll_iter_next(iter1);
		iter2 = uck_ll_iter_next(iter2);
	} while(iter1 || iter2);

	assert(iter1 == NULL);
	assert(iter2 == NULL);

	free(str_list);
	str_list = serialize_ll_skv(new_list, &size1);

	fd = open("serialized.data2", O_CREAT|O_WRONLY);
	write(fd, str_list, size1);
	close(fd);


	return 0;
}

int main(void)
{
	test1();
	return 0;
}




