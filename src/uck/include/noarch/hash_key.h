/******************************************************************************
 * File Name: hash_key.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   4/27/2005
 *
 * Description: Provides a simple structure with inline accessor/mutator to 
 * encapsulate a key for the hash_table. Useful for implementing higher level
 * data structures that include a hash_table and wish to provide a key without
 * exposing the fact that a hash table is used. 
 ******************************************************************************
 */
#ifndef HASH_KEY_H
#define HASH_KEY_H

/*
 * hash key is a dynamically sized struct that contains the key and its 
 * len. Convient encapsulation when entities need to exchange hash
 * table keys
 */
struct uck_hash_key{
	size_t	len;
	uint8_t key[1];
};

typedef struct uck_hash_key* uck_htbl_key_t;

static inline size_t
uck_htbl_key_sizeof(uck_htbl_key_t key)
{
	return (sizeof(*key) + key->len - 1);
}

static inline uck_htbl_key_t
uck_htbl_key_create(size_t len)
{
	uck_htbl_key_t key;

	key = malloc(sizeof(*key) + len - 1);
	key->len = len;

	return key;
}

#endif /* HASH_KEY_H */
