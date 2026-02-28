/*
 * $Id: hash_function.h 1852 2005-03-24 04:49:43Z mheffner $
 */

#ifndef __HASH_FUNCTION_H__
#define __HASH_FUNCTION_H__

#include <ctypes.h>

#if MACHINE_WORD_LENGTH == 64
typedef unsigned long long	hash_w_t;
#else
typedef unsigned long int	hash_w_t;
#endif

/* external function definitions */
inline hash_w_t uck_hash(unsigned char *key, hash_w_t length, hash_w_t level);

#if MACHINE_WORD_LENGTH == 64
#include "../../src/hash64.c"
#else
#include "../../src/hash32.c"
#endif

#endif
