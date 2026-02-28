/* serial_keyval.c -- A key/value-list that serializes into a single string.
 *
 * $Id: serial_keyval.h 678 2004-12-03 22:33:26Z njones $
 *
 * Byte breakdown of serialized data:
 *   -sh-FFFFLLLLBBCCD...DE...E
 *
 * -sh-: Header/identifier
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

#ifndef __SERIAL_KEYVAL_H__
#define __SERIAL_KEYVAL_H__

#define SKV_HEADER_MARKER  "-skv-" 

#include <sys/types.h>
#include "linklist.h"

struct serial_keyval_s {
	u_int8_t *keyname;
	u_int16_t d_len;
	u_int8_t *data;
};

typedef struct serial_keyval_s serial_keyval_t;
				

void free_skv_t(serial_keyval_t **ptr);

void free_skv_ll(uck_linklist_t *llp);

void remove_ll_skv_entry(uck_linklist_t ll, u_int8_t *keyname);

void remove_n_ll_skv_entry(uck_linklist_t ll, u_int8_t *keyname, int index);

u_int32_t get_uint32_skv_ll(uck_linklist_t ll, u_int8_t *keyname);

u_int8_t *get_value_skv_ll(uck_linklist_t ll, u_int8_t *keyname, u_int16_t *size);

u_int8_t *get_n_value_skv_ll(uck_linklist_t ll, u_int8_t *keyname, u_int16_t *size, int index);

uck_linklist_iter_t find_n_key_skv_ll(uck_linklist_t ll, u_int8_t *keyname, int index);

int find_value_skv_ll(uck_linklist_t ll, u_int8_t *keyname, u_int8_t *value, u_int16_t vsize);

int has_key_skv_ll(uck_linklist_t ll, u_int8_t *keyname);

int has_keyval_skv_ll(uck_linklist_t ll, u_int8_t *keyname, u_int8_t *value, int size);

void add_ll_skv_entry_uint32(uck_linklist_t ll, u_int8_t *keyname, u_int32_t data);
void add_ll_skv_entry_string(uck_linklist_t ll, u_int8_t *keyname, u_int8_t *data);
void add_ll_skv_entry(uck_linklist_t ll, u_int8_t *keyname, u_int8_t *data, u_int16_t d_len);

u_int8_t *serialize_ll_skv(uck_linklist_t ll, u_int32_t *final_size);

uck_linklist_t tokenize_ll_skv(u_int8_t *str_sh);


#endif /* __SERIAL_KEYVAL_H__ */
