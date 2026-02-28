
/*
 * Author:
 * $Id: pack_funcs.c 4087 2005-08-02 20:34:51Z njones $
 * $Date: 2005-08-02 16:34:51 -0400 (Tue, 02 Aug 2005) $
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <netinet/in.h>
#include "uck_assert.h"
#include "string.h"
#include "linklist.h"
#include "pack_funcs.h"

static int out_of_bounds(char *s, char *d, long len, long more) {
	if (s == NULL) {
		return 0;
	}

	assert(d != NULL);
	assert(len  >  0);
	assert(more >= 0);
	if ((d - s) < 0) {
		assert((d - s) < 0);
		return -1;
	}
	if ((d - s) > len) {
		return 1;
	}
	if ((d - s + more) > len) {
		return 2;
	}
	return 0;
}

/* Start  is the beginning of the buffer.
 * Dest   is the position to begin writing.
 * number is the value to write.
 * start_size is the length of the buffer we're writing into.
 * RETURNS NULL when we hit the end of the buffer.
 */
char *
pack_u64(char *start, char *dest, long start_size, u_int64_t number)
{
	u_int32_t low;
	u_int32_t high;

	char *ptr = dest;

	low  = number & 0xffffffff;
	high = number >> 32;

	ptr = pack_u32(start, ptr, start_size, high);
	if (ptr == NULL) {
		return ptr;
	}
	ptr = pack_u32(start, ptr, start_size, low);

	return ptr;
}

char *
unpack_u64(char *start, char *src, long start_size, u_int64_t *number)
{
	u_int32_t low;
	u_int32_t high;

	src = unpack_u32(start, src, start_size, &high);
	if (src == NULL) {
		return src;
	}
	src = unpack_u32(start, src, start_size, &low);

	*number = (((u_int64_t) high) << 32) | ((u_int64_t) low);
	return src;
}

char *
pack_u32(char *start, char *dest, long start_size, u_int32_t number)
{
	u_int32_t val;

	if (out_of_bounds(start, dest, start_size, sizeof(number))) {
		assert(0); /* Out of bounds */
		return NULL;
	}

	if (start != NULL) {
		val = htonl(number);
		memcpy(dest, &val, sizeof(val));
	}

	return (dest + sizeof(val));
}

char *
unpack_u32(char *start, char *src, long start_size, u_int32_t *number)
{
	u_int32_t val;

	if (out_of_bounds(start, src, start_size, sizeof(val))) {
		assert(0); /* Out of bounds */
		return NULL;
	}

	memcpy(&val, src, sizeof(val));
	*number = ntohl(val);

	return (src + sizeof(val));
}

char *
pack_u16(char *start, char *dest, long start_size, u_int16_t number)
{
	u_int16_t val;

	if (out_of_bounds(start, dest, start_size, sizeof(val))) {
		assert(0); /* Out of bounds */
		return NULL;
	}

	if (start != NULL) {
		val = htons(number);
		memcpy(dest, &val, sizeof(val));
	}

	return (dest + sizeof(val));
}

char *
unpack_u16(char *start, char *src, long start_size, u_int16_t *number)
{
	u_int16_t val;

	if (out_of_bounds(start, src, start_size, sizeof(val))) {
		assert(0); /* Out of bounds */
		return NULL;
	}

	memcpy(&val, src, sizeof(val));
	*number = ntohs(val);

	return (src + sizeof(val));
}

char *
pack_u8(char *start, char *dest, long start_size, u_int8_t number)
{
	u_int8_t val;

	if (out_of_bounds(start, dest, start_size, sizeof(number))) {
		assert(0); /* Out of bounds */
		return NULL;
	}

	if (start != NULL) {
		val = number;
		memcpy(dest, &val, sizeof(val));
	}

	return (dest + sizeof(val));
}

char *
unpack_u8(char *start, char *src, long start_size, u_int8_t *number)
{
	u_int8_t val;

	if (out_of_bounds(start, src, start_size, sizeof(val))) {
		assert(0); /* Out of bounds */
		return NULL;
	}

	memcpy(&val, src, sizeof(val));
	*number = val;

	return (src + sizeof(val));
}

char *
pack_binary(char *start, char *dest, long start_size, char *data, int len)
{
	u_int32_t  val;

	if (data == NULL) {
		len = 0;
	}

	if (out_of_bounds(start, dest, start_size, len + sizeof(val))) {
		assert(0); /* Out of bounds */
		return NULL;
	}

	if (data == NULL) {
		len = (u_int32_t) -1; /* SPECIAL FOR NULL */
	}

	dest = pack_u32(start, dest, start_size, len);
	if (data != NULL) {
		if (start != NULL) {
			memcpy(dest, data, len);
		}
		dest += len;
	}

	return dest;
}

/* It will allocate and set size into len.
 */
char *
unpack_binary(char *start, char *src, long start_size, char **data, int *len)
{
	u_int32_t  val;

	src = unpack_u32(start, src, start_size, &val);
	if (src == NULL) {
		assert(src != NULL);
		return NULL;
	}

	if (val == (u_int32_t) -1) {
		/* Special case for NULL */
		*data = NULL;
		*len  = -1;
		return src;
	}

	if (out_of_bounds(start, src, start_size, val)) {
		assert(0); /* Out of bounds */
		return NULL;
	}

	*data = calloc(1, val);
	assert(*data != NULL);
	*len = val;

	memcpy(*data, src, val);
	src += val;

	return src;
}

char *
pack_stringn(char *start, char *dest, long start_size, char *string, int n)
{
	int  mylen;
	char *ptr;
	char *ret;
	if(string == NULL) {
		return pack_binary(start, dest, start_size, string, 0);
	}
	mylen = strlen(string);
	if ((n > 0) && (mylen >= n)) {
		ptr = calloc(1, n);
		memcpy(ptr, string, n-1);
		ret = pack_binary(start, dest, start_size, ptr, n);
		free(ptr);
		return ret;
	}
	return pack_binary(start, dest, start_size, string, mylen+1);
}

char *
pack_string(char *start, char *dest, long start_size, char *string)
{
	return pack_stringn(start, dest, start_size, string, 0);
}

char *
unpack_string(char *start, char *src, long start_size, char **string)
{
	u_int32_t len;
	return unpack_binary(start, src, start_size, string, &len);
}

char *
pack_string_ll(char *start, char *dest, long start_size, uck_linklist_t ll)
{
	uck_linklist_iter_t  iter;
	char                *ptr;

	u_int32_t            size;
	long                 len;

	assert(ll != NULL);

	size = (u_int32_t) uck_ll_size(ll);

	len  = (size + 1) * sizeof(u_int32_t);

	UCK_LL_FOREACH_FWD(ll, iter) {
		ptr  = uck_ll_iter_data(iter);
		assert(ptr != NULL);
		len += strlen(ptr);
	}

  if (out_of_bounds(start, dest, start_size, len)) {
		assert(0);
		return NULL;
	}

  dest = pack_u32(start, dest, start_size, size);
	UCK_LL_FOREACH_FWD(ll, iter) {
		ptr = uck_ll_iter_data(iter);
		assert(ptr != NULL);
		dest = pack_string(start, dest, start_size, ptr);
	}

	return dest;
}

char *
unpack_string_ll(char *start, char *src, long start_size, uck_linklist_t ll)
{
	char                *ptr;
	u_int32_t            size;

	assert(ll != NULL);

	src = unpack_u32(start, src, start_size, &size);

	for(; size > 0; size--) {
		src = unpack_string(start, src, start_size, &ptr);
		uck_ll_add_tail(ll, ptr);
	}

	return src;
}
