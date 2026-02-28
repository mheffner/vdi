/* serial_keyval.c -- A key/value-list that serializes into a single string.
 *
 * $Id: serial_keyval.c 956 2005-01-21 16:36:56Z mheffner $
 *
 * Byte breakdown of serialized data:
 *   HFFFFLLLLBBCCD...DE...E
 *
 * H: Header/identifier
 * F: 4-byte Features bitvector.
 * L: 4-byte total length
 *
 * B: 2-byte data length of D
 * C: 2-byte data length of E
 * D: Key Name
 * E: Key Value
 * Repeats B-E
 *
 */

#include <ctypes.h>
__RCSID("$Id: serial_keyval.c 956 2005-01-21 16:36:56Z mheffner $");

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <netinet/in.h>

#include <uck_assert.h>
#include "serial_keyval.h"

void free_skv_t(serial_keyval_t **ptr) {
	if((*ptr)->keyname != NULL) {
		free((*ptr)->keyname);
		(*ptr)->keyname = NULL;
	}
	if((*ptr)->data != NULL) {
		free((*ptr)->data);
		(*ptr)->data = NULL;
	}
	free((*ptr));
	*ptr = NULL;
}

void free_skv_ll(uck_linklist_t *llp)
{
	serial_keyval_t *ptr;
	
	while((ptr = uck_ll_pop_head(*llp)) != NULL) {
		free_skv_t(&ptr);
	}

	uck_ll_free(*llp);
	*llp = NULL;
}

int count_key_skv_ll(uck_linklist_t ll, u_int8_t *keyname)
{
	uck_linklist_iter_t  iter = NULL;
  serial_keyval_t     *ptr  = NULL;
	int i = 0;
	for(iter = uck_ll_iter_head(ll); iter != NULL; iter = uck_ll_iter_next(iter)) {
    ptr = (serial_keyval_t *)uck_ll_iter_data(iter);
		if(strcmp(ptr->keyname, keyname) == 0) {
			i++;
		}
	}
	return i;
}

u_int32_t get_uint32_skv_ll(uck_linklist_t ll, u_int8_t *keyname)
{
	unsigned long  v_long = 0;
	u_int8_t      *data   = NULL;
	u_int16_t      size   = 0;

	data = get_value_skv_ll(ll, keyname, &size);
	sscanf(data, "%lu", &v_long);

	free(data);
	return (u_int32_t)v_long;
}

u_int8_t *get_value_skv_ll(uck_linklist_t ll, u_int8_t *keyname, u_int16_t *size)
{
	return get_n_value_skv_ll(ll, keyname, size, 0);
}

u_int8_t *get_n_value_skv_ll(uck_linklist_t ll, u_int8_t *keyname, u_int16_t *size, int index)
{
	uck_linklist_iter_t  iter;
	serial_keyval_t     *ptr;
	u_int8_t            *str = NULL;

	iter = find_n_key_skv_ll(ll, keyname, index);
	if(iter == NULL) {
		return NULL;
	}
	
	ptr = (serial_keyval_t *)uck_ll_iter_data(iter);
	*size = ptr->d_len;
	str = (u_int8_t *)calloc(1,ptr->d_len+1);
	memcpy(str,ptr->data,ptr->d_len);
	return str;
}

int has_key_skv_ll(uck_linklist_t ll, u_int8_t *keyname)
{
	uck_linklist_iter_t iter;
	iter = find_n_key_skv_ll(ll, keyname, 0);
	return (iter == NULL)? FALSE : TRUE;
}

/* Returns the index to the key-value pair, or -1 for not-found. */
int has_keyval_skv_ll(uck_linklist_t ll, u_int8_t *keyname, u_int8_t *value, int size)
{
	uck_linklist_iter_t  iter;
	serial_keyval_t     *ptr;
	int i = 0;

	for(i = 0; (iter = find_n_key_skv_ll(ll, keyname, i)) != NULL; i++) {
		ptr = (serial_keyval_t *)uck_ll_iter_data(iter);
		if(size == ptr->d_len) {
			if(memcmp(ptr->data, value, size) == 0) {
				return i;
			}
		}
	}
	return -1;
}

/* Returns the index to an exact match. */
int find_value_skv_ll(uck_linklist_t ll, u_int8_t *keyname, u_int8_t *value, u_int16_t vsize)
{
	int i = 0;
	u_int16_t  size = 0;
	u_int8_t  *data = NULL;

	do {
		data = get_n_value_skv_ll(ll, keyname, &size, i);
		if(vsize == size) {
			if(memcmp(data,value,size) == 0) {
				return i;
			}
		}
		i++;
	} while(data != NULL);
	
	return -1; /* Not Found */
}

/* index=-1 means last. */
uck_linklist_iter_t find_n_key_skv_ll(uck_linklist_t ll, u_int8_t *keyname, int index)
{
	uck_linklist_iter_t iter       = NULL;
	uck_linklist_iter_t last_found = NULL;
	serial_keyval_t *ptr           = NULL;
	int count                      =   -1;
	
	assert(ll != NULL);
	assert(keyname != NULL);
	assert(index >= 0);
	
	iter = uck_ll_iter_head(ll);
	while(iter != NULL) {
		ptr = (serial_keyval_t *)uck_ll_iter_data(iter);
		if(strcmp(keyname, ptr->keyname) == 0) {
			last_found = iter;
			count++;
			if(count == index) {
				return iter;
			}
			else if((index != -1) && (count > index)) {
				break;
			}
		}
		iter = uck_ll_iter_next(iter);
	}
	if(count == -1) {
		return last_found;
	}
	return NULL;
}

void add_ll_skv_entry_string(uck_linklist_t ll, u_int8_t *keyname, u_int8_t *data)
{
	add_ll_skv_entry(ll, keyname, data, strlen(data) + 1);
}

void add_ll_skv_entry_uint32(uck_linklist_t ll, u_int8_t *keyname, u_int32_t data) {
	char buf[255];
	sprintf(buf, "%lu", (unsigned long)(data));
	add_ll_skv_entry_string(ll, keyname, buf);
}

void add_ll_skv_entry(uck_linklist_t ll, u_int8_t *keyname, u_int8_t *data, u_int16_t d_len)
{
	serial_keyval_t *new_sh = NULL;
	
	new_sh = (serial_keyval_t *)calloc(1, sizeof(serial_keyval_t));
	new_sh->keyname = (u_int8_t *)calloc(1, strlen(keyname)+1);
	memcpy(new_sh->keyname, keyname, strlen(keyname));

	new_sh->d_len   = d_len;
	new_sh->data    = (u_int8_t *)calloc(1, d_len);
	memcpy(new_sh->data, data, d_len);
	
	uck_ll_add_tail(ll, new_sh);
}

void remove_n_ll_skv_entry(uck_linklist_t ll, u_int8_t *keyname, int index)
{
	uck_linklist_iter_t iter;
	serial_keyval_t *ptr;

	iter = find_n_key_skv_ll(ll, keyname, index);

	if(iter != NULL) {
		ptr = (serial_keyval_t *)uck_ll_iter_data(iter);
		free_skv_t(&ptr);
		uck_ll_remove_iter(ll, iter);
	}
}

void remove_ll_skv_entry(uck_linklist_t ll, u_int8_t *keyname)
{
	uck_linklist_iter_t iter;
	serial_keyval_t *ptr;
	
	for(iter = uck_ll_iter_head(ll); iter != NULL; ) {
		ptr = (serial_keyval_t *)uck_ll_iter_data(iter);
		if(strcmp(ptr->keyname, keyname) == 0) {
			/* This is a matching key... Free it. */
			free_skv_t(&ptr);
			iter = uck_ll_remove_iter(ll, iter);
		}
		else {
			iter = uck_ll_iter_next(iter);
		}
	}
}

u_int8_t *serialize_ll_skv(uck_linklist_t ll, u_int32_t *final_size)
{
	serial_keyval_t *ptr          = NULL;

	u_int32_t        header_size  = 0;

	u_int32_t        features     = 0;
	u_int32_t        data_length = 0;

	u_int16_t        key_length   = 0;
	u_int8_t        *str_sh       = NULL;
	u_int8_t        *str_ptr      = NULL;
	u_int8_t        *start_ptr    = NULL;

	u_int32_t network_l;
	u_int16_t network_s;

	uck_linklist_iter_t iter;

	header_size = strlen(SKV_HEADER_MARKER); /* Account for the header */
	header_size += sizeof(features);
	header_size += sizeof(data_length);
	
	data_length = 0;

	iter = uck_ll_iter_head(ll);
	while(iter != NULL) {
		ptr = uck_ll_iter_data(iter);
		data_length += sizeof(key_length); /* Account for 2-byte fields. */
		data_length += sizeof(ptr->d_len); /* Account for 2-byte fields. */
		data_length += strlen(ptr->keyname);
		data_length += ptr->d_len;
		iter = uck_ll_iter_next(iter);
	}

	str_sh = (u_int8_t *)calloc(1,data_length + header_size);
	str_ptr = str_sh;

	/* Copy the marker */
	memcpy(str_ptr, SKV_HEADER_MARKER, strlen(SKV_HEADER_MARKER));
	str_ptr += strlen(SKV_HEADER_MARKER);

	/* Copy the features */
	network_l = htonl(features);
	memcpy(str_ptr, &network_l, sizeof(network_l));
	str_ptr += sizeof(network_l);
	
	/* Copy the Total Length */
	network_l = htonl(data_length);
	memcpy(str_ptr, &network_l, sizeof(network_l));
	str_ptr += sizeof(network_l);

	for(iter = uck_ll_iter_head(ll); iter != NULL; iter = uck_ll_iter_next(iter)) {
		start_ptr = str_ptr;

		ptr = uck_ll_iter_data(iter);

		/* Copy the key length */
		key_length = strlen(ptr->keyname);
		network_s = htons(key_length);
		memcpy(str_ptr, &network_s, sizeof(network_s));
		str_ptr += sizeof(network_s);
		
		/* Copy the data length */
		network_s = htons(ptr->d_len);
		memcpy(str_ptr, &network_s, sizeof(network_s));
		str_ptr += sizeof(network_s);
		
		/* Copy the key. */
		memcpy(str_ptr, ptr->keyname, key_length);
		str_ptr += key_length;

		/* Copy the data. */
		memcpy(str_ptr, ptr->data, ptr->d_len);
		str_ptr += ptr->d_len;
	}

	*final_size = header_size + data_length;

	/* We should be exact at this point. (No +1, as we're beyond the end) */
	assert((str_ptr - str_sh) == *final_size);
	
	return str_sh;
}

uck_linklist_t tokenize_ll_skv(u_int8_t *str_sh)
{
	uck_linklist_t   ll           = uck_ll_create();
	serial_keyval_t *ptr          = NULL;

	u_int32_t        header_size  = 0;

	u_int32_t        features     = 0;
	u_int32_t        data_length = 0;
	u_int16_t        key_length   = 0;

	u_int8_t        *str_ptr      = NULL;
	u_int8_t        *start_ptr    = NULL;

	header_size = strlen(SKV_HEADER_MARKER); /* Account for the header */
	header_size += sizeof(features);
	header_size += sizeof(data_length);

	/* Ensure we are processing a serialized ll_kv */
	assert(strncmp(str_sh, SKV_HEADER_MARKER, strlen(SKV_HEADER_MARKER)) == 0);
	
	str_ptr = str_sh + strlen(SKV_HEADER_MARKER);

	/* Copy the features */
	memcpy(&features, str_ptr, sizeof(features));
	features = ntohl(features);
	str_ptr += sizeof(features);
	
	/* Copy the Total Length */
	memcpy(&data_length, str_ptr, sizeof(data_length));
	data_length = ntohl(data_length);
	str_ptr += sizeof(data_length);

	while(str_ptr < (str_sh + header_size + data_length)) {
		start_ptr = str_ptr;
		ptr = (serial_keyval_t *)calloc(1,sizeof(serial_keyval_t));
	
		/* Copy the key length */
		memcpy(&key_length, str_ptr, sizeof(key_length));
		key_length = ntohs(key_length);
		ptr->keyname = (u_int8_t *)calloc(1,key_length+1);
		str_ptr += sizeof(key_length);
		
		/* Copy the data length */
		memcpy(&(ptr->d_len), str_ptr, sizeof(ptr->d_len));
		ptr->d_len = ntohs(ptr->d_len);
		ptr->data = (u_int8_t *)calloc(1,ptr->d_len);
		str_ptr += sizeof(ptr->d_len);
		
		/* Copy the key. */
		memcpy(ptr->keyname, str_ptr, key_length);
		str_ptr += key_length;

		/* Copy the data. */
		memcpy(ptr->data, str_ptr, ptr->d_len);
		str_ptr += ptr->d_len;
		
		uck_ll_add_tail(ll, ptr);
	}
	
	/* We should be exact at this point. */
	assert((str_ptr - str_sh) == (header_size + data_length));
	
	return ll;
}
