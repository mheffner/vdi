/*
 * Author:
 * $Id: pack_funcs.h 4087 2005-08-02 20:34:51Z njones $
 * $Date: 2005-08-02 16:34:51 -0400 (Tue, 02 Aug 2005) $
 */

#ifndef __DQMSG_PACK_FUNCS__
#define __DQMSG_PACK_FUNCS__

#include <stdlib.h>
#include "linklist.h"

/* Start  is the beginning of the buffer.
 * Dest   is the position to begin writing.
 * number is the value to write.
 * start_size is the length of the full buffer we're writing into.
 * RETURNS NULL when we hit the end of the buffer.
 *
 * Pack functions do not modify and are endian-safe.
 * Unpacks only modify when they return non-null.
 *
 * Binary and string unpacks allocate memory.
 * String unpacks are '\0' terminated. (Pack must be as well)
 *
 * LL packs will not write data if they cannot write the entire LL into the buffer.
 *
 * If the packed functions are passed NULL for start and dest, it will simply
 * return the offset from NULL (a.k.a. the SIZE) required to write it out.
 * So using this you can loop 2 times, the first time getting the size of the
 * buffer, the second time allocating and writing to the buffer.
 */
char *  pack_u64       (char *start, char *dest, long start_size, u_int64_t  number);
char *unpack_u64       (char *start, char *src,  long start_size, u_int64_t *number);
char *  pack_u32       (char *start, char *dest, long start_size, u_int32_t  number);
char *unpack_u32       (char *start, char *src,  long start_size, u_int32_t *number);
char *  pack_u16       (char *start, char *dest, long start_size, u_int16_t  number);
char *unpack_u16       (char *start, char *dest, long start_size, u_int16_t *number);
char *  pack_u8        (char *start, char *dest, long start_size, u_int8_t   number);
char *unpack_u8        (char *start, char *src,  long start_size, u_int8_t  *number);
char *  pack_binary    (char *start, char *dest, long start_size, char  *data, int  len);
char *unpack_binary    (char *start, char *src,  long start_size, char **data, int *len);
char *  pack_stringn   (char *start, char *dest, long start_size, char *string, int n);
char *  pack_string    (char *start, char *dest, long start_size, char  *string);
char *unpack_string    (char *start, char *src,  long start_size, char **string);
char *  pack_string_ll (char *start, char *dest, long start_size, uck_linklist_t ll);
char *unpack_string_ll (char *start, char *src,  long start_size, uck_linklist_t ll);

#define ALLOCATE_AND_PACK_START(str, ptr, len) \
	do { \
		*str = NULL; \
		ptr  = NULL; \
		len  = 0; \
		do { \
			if (ptr != NULL) { \
				len = sizeof(char) * (ptr - *str); \
				*str = (char *) calloc(1, len); \
			} \
			ptr = *str;

#define ALLOCATE_AND_PACK_END(str, ptr, len) \
	} while(len == 0); } while(0)

#endif /*__DQMSG_PACK_FUNCS__ */

