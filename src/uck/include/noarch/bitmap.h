/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: bitmap.h 4454 2005-09-19 19:33:37Z mheffner $
 */

#ifndef __BITMAP_H__
#define __BITMAP_H__

#include <string.h>
#include "uck_assert.h"
#include "uck_config.h"
#include "ctypes.h"

#define WORDBITS	(sizeof(buword_t) * 8)

#if LONG_BIT_LENGTH == 64
#define WORDSHIFT	6
#else
#define WORDSHIFT	5
#endif

/* Get word from bit */
#define BIT2WORD(bit)	((bit) >> WORDSHIFT)
/* Get bit from bit */
#define BIT2BIT(bit)	((bit) & (LONG_BIT_LENGTH - 1))
/* Get bits from word */
#define WORD2BIT(word)	((word) << WORDSHIFT)

typedef struct bitmap {
	buword_t	**map;
	buword_t	 bits;
	buword_t	*nset;
	buword_t	 stride;
} *bitmap_t;

#ifndef DIVROUNDUP
#define DIVROUNDUP(a, b)	((a) % (b) == 0 ? (a) / (b) : ((a) / (b)) + 1)
#endif

/*
 * Prototypes
 */
static inline bitmap_t	bitmap_create(buword_t bits, int stride);
static inline buword_t	bitmap_length(bitmap_t bmap);
static inline int	bitmap_calc_sizeof(buword_t bits, int stride);
static inline void	bitmap_init_inplace(bitmap_t bmap, buword_t bits,
			    int stride);
static inline void	bitmap_destroy(bitmap_t bmap);
static inline bitmap_t	bitmap_realloc(bitmap_t bmap, buword_t bits);
static inline buword_t	bitmap_get_nset(bitmap_t bmap, buword_t pos);
static inline void	bitmap_set(bitmap_t bmap, buword_t bit, buword_t pos);
static inline void	bitmap_setall(bitmap_t bmap, buword_t pos);
static inline void	bitmap_setrange(bitmap_t bmap, buword_t start,
			    buword_t len, buword_t pos);
static inline int	bitmap_isset(bitmap_t bmap, buword_t bit,
			    buword_t pos);
static inline int	bitmap_isnotset(bitmap_t bmap, buword_t bit,
			    buword_t pos);
static inline void	bitmap_clear(bitmap_t bmap, buword_t bit,
			    buword_t pos);
static inline void	bitmap_clearall(bitmap_t bmap, buword_t pos);
static inline void	bitmap_clearrange(bitmap_t bmap, buword_t start,
			    buword_t len, buword_t pos);
static inline void	bitmap_copy(bitmap_t src, bitmap_t dest, buword_t pos);
static inline void	bitmap_copyall(bitmap_t src, bitmap_t dest);
static inline bword_t	bitmap_find_first_notset(bitmap_t bmap, buword_t pos,
			    buword_t *save);
static inline bword_t	bitmap_find_first_isset(bitmap_t bmap, buword_t pos,
			    buword_t *save);
static inline void	bitmap_xor_mask(bitmap_t result, const bitmap_t bmap,
			    const bitmap_t mask, buword_t pos);
static inline void	bitmap_or_mask(bitmap_t result, const bitmap_t bmap,
			    const bitmap_t mask, buword_t pos);
static inline void	bitmap_and_mask(bitmap_t result, const bitmap_t bmap,
			    const bitmap_t mask, buword_t pos);

#if 0
static inline void	bitmap_save(bitmap_t bmap, int fd);
static inline bitmap_t	bitmap_restore(int fd);
#endif

#define BITMAP_FOREACH_ISSET(bmap, bit, pos, savebit)			\
	for (savebit = 0, bit = bitmap_find_first_isset(bmap, pos, &savebit);\
	     bit != -1;							\
	     bit = bitmap_find_first_isset(bmap, pos, &savebit))

#define BITMAP_FOREACH_NOTSET(bmap, bit, pos, savebit)			\
	for (savebit = 0, bit = bitmap_find_first_notset(bmap, pos, &savebit);\
	     bit != -1;							\
	     bit = bitmap_find_first_notset(bmap, pos, &savebit))



/*
 * Definitions
 */
static inline bitmap_t
bitmap_create(buword_t bits, int stride)
{
	bitmap_t bmap;
	buword_t n, i;

	assert(bits > 0 && stride > 0);

	bmap = (bitmap_t)malloc(sizeof(struct bitmap));
	if (bmap == NULL)
		return NULL;
	bmap->map = NULL;
	bmap->nset = NULL;

	bmap->bits = bits;
	bmap->nset = 0;
	bmap->stride = (buword_t)stride;
	n = DIVROUNDUP(bits, WORDBITS);
	bmap->map = calloc(bmap->stride, sizeof(buword_t *));
	if (bmap->map == NULL) {
		bitmap_destroy(bmap);
		return NULL;
	}

	for (i = 0; i < bmap->stride; i++) {
		bmap->map[i] = calloc(n, sizeof(buword_t));
		if (bmap->map[i] == NULL) {
			bitmap_destroy(bmap);
			return NULL;
		}
	}

	bmap->nset = calloc(bmap->stride, sizeof(buword_t));
	if (bmap->nset == NULL) {
		bitmap_destroy(bmap);
		return NULL;
	}

	return bmap;
}

static inline buword_t
bitmap_length(bitmap_t bmap)
{

	return bmap->bits;
}

static inline int
bitmap_calc_sizeof(buword_t bits, int stride)
{
	buword_t n;

	n = DIVROUNDUP(bits, WORDBITS);
	return sizeof(struct bitmap) +
	    (stride * sizeof(buword_t *)) +
	    (stride * n * sizeof(buword_t)) +
	    (stride * sizeof(buword_t));
}

static inline void
bitmap_init_inplace(bitmap_t bmap, buword_t bits, int stride)
{
	off_t off;
	buword_t n, i;

	assert(stride > 0);

	n = DIVROUNDUP(bits, WORDBITS);

	off = 0;
	bmap->map = NULL;
	bmap->bits = bits;
	bmap->nset = NULL;
	bmap->stride = stride;

	off += sizeof(struct bitmap);
	bmap->map = (buword_t **)((char *)(void *)bmap + off);

	off += stride * sizeof(buword_t *);
	for (i = 0; i < (buword_t)stride; i++) {
		bmap->map[i] = (buword_t *)((char *)(void *)bmap + off);
		memset(bmap->map[i], 0, n * sizeof(buword_t));
		off += n * sizeof(buword_t);
	}

	bmap->nset = (buword_t *)((char *)(void *)bmap + off);
	memset(bmap->nset, 0, stride * sizeof(buword_t));
}

static inline void
bitmap_destroy(bitmap_t bmap)
{
	buword_t i;

	if (bmap->map != NULL)
		for (i = 0; i < bmap->stride; i++)
			free(bmap->map[i]);
	free(bmap->map);
	free(bmap->nset);
	free(bmap);
}

/*
 * Either expand or shorten the bitmap to the new 'bits' length.
 *
 * Value returned is similar to realloc(). The new bitmap is returned,
 * or if there is an error a NULL is returned. If a NULL is returned
 * the original bitmap is still valid. On valid return, the old bitmap
 * is no longer valid. The new bitmap returned may be the same as the
 * original.
 */
static inline bitmap_t
bitmap_realloc(bitmap_t bmap, buword_t bits)
{
	buword_t **map;
	buword_t newn, i, j;

	assert(bits > 0);

	/* check for stupid case */
	if (bits == bmap->bits)
		return bmap;

	newn = DIVROUNDUP(bits, WORDBITS);
	/* create new map */
	map = malloc(bmap->stride * sizeof(buword_t *));
	if (map == NULL)
		return NULL;

	for (i = 0; i < bmap->stride; i++) {
		/* don't have to be calloc() since we copy over */
		map[i] = malloc(newn * sizeof(buword_t));
		if (map[i] == NULL) {
			/* walk backwards freeing... */
			for (i = i - 1; ; i--) {
				free(map[i]);
				if (i == 0)
					break;
			}
			free(map);
			return NULL;
		}
	}

	/* Check if we must clear any bits (effectively correcting 'nset').
	 * XXX: this is sorta slow..could be faster ways, but this operation
	 * is infrequent and already pretty darn expensive.
	 */
	if (bits < bmap->bits) {
		for (i = 0; i < bmap->stride; i++)
			for (j = bits; j < bmap->bits; j++)
				bitmap_clear(bmap, j, i);
	}

	/* copy the maps */
	for (i = 0; i < bmap->stride; i++)
		memcpy(map[i], bmap->map[i], newn * sizeof(buword_t));

	/* destroy the old */
	for (i = 0; i < bmap->stride; i++)
		free(bmap->map[i]);
	free(bmap->map);

	bmap->map = map;
	bmap->bits = bits;

	return bmap;
}

static inline buword_t
bitmap_get_nset(bitmap_t bmap, buword_t pos)
{

	return bmap->nset[pos];
}

static inline void
bitmap_set(bitmap_t bmap, buword_t bit, buword_t pos)
{

	assert(bit < bmap->bits);
	assert(pos < bmap->stride);

	bmap->nset[pos] += bitmap_isnotset(bmap, bit, pos);
	bmap->map[pos][BIT2WORD(bit)] |=
	    ((buword_t)1 << (WORDBITS - (BIT2BIT(bit)) - (buword_t)1));
}

static inline void
bitmap_setall(bitmap_t bmap, buword_t pos)
{
	int i, n;

	assert(pos < bmap->stride);

	n = DIVROUNDUP(bmap->bits, WORDBITS);
	for (i = 0; i < n; i++)
		bmap->map[pos][i] = ~(buword_t)0;
	bmap->nset[pos] = bmap->bits;
}

/* XXX: optimize! */
static inline void
bitmap_setrange(bitmap_t bmap, buword_t start,
    buword_t len, buword_t pos)
{
	buword_t i;

	for (i = 0; i < len; i++)
		bitmap_set(bmap, start + i, pos);
}

static inline int
bitmap_isset(bitmap_t bmap, buword_t bit, buword_t pos)
{

	assert(bit < bmap->bits);
	assert(pos < bmap->stride);

	return (bmap->map[pos][BIT2WORD(bit)] & ((buword_t)1 << (WORDBITS -
	    (BIT2BIT(bit)) - (buword_t)1))) > (buword_t)0;
}

static inline int
bitmap_isnotset(bitmap_t bmap, buword_t bit, buword_t pos)
{

	return !bitmap_isset(bmap, bit, pos);
}

static inline void
bitmap_clear(bitmap_t bmap, buword_t bit, buword_t pos)
{

	assert(bit < bmap->bits);
	assert(pos < bmap->stride);

	bmap->nset[pos] -= bitmap_isset(bmap, bit, pos);
	bmap->map[pos][BIT2WORD(bit)] &= ~((buword_t)1 << (WORDBITS -
	    (BIT2BIT(bit)) - (buword_t)1));
}

static inline void
bitmap_clearall(bitmap_t bmap, buword_t pos)
{
	int i, n;

	n = DIVROUNDUP(bmap->bits, WORDBITS);
	for (i = 0; i < n; i++)
		bmap->map[pos][i] = (buword_t)0;
	bmap->nset[pos] = 0;
}

/* XXX: optimize! */
static inline void
bitmap_clearrange(bitmap_t bmap, buword_t start,
    buword_t len, buword_t pos)
{
	buword_t i;

	for (i = 0; i < len; i++)
		bitmap_clear(bmap, start + i, pos);
}

static inline void
bitmap_copy(bitmap_t src, bitmap_t dest, buword_t pos)
{
	int n;

	assert(src->bits == dest->bits);
	assert(src->stride == dest->stride);
	assert(pos < src->stride);

	n = DIVROUNDUP(src->bits, WORDBITS);
	memcpy(dest->map[pos], src->map[pos], n * sizeof(buword_t));

	dest->nset[pos] = src->nset[pos];
}

static inline void
bitmap_copyall(bitmap_t src, bitmap_t dest)
{
	buword_t i;

	assert(src->stride == dest->stride);

	for (i = 0; i < src->stride; i++)
		bitmap_copy(src, dest, i);
}

static inline bword_t
bitmap_find_first_notset(bitmap_t bmap, buword_t pos, buword_t *save)
{
	buword_t i, j, n, span;

	assert(pos < bmap->stride);

	n = DIVROUNDUP(bmap->bits, WORDBITS);

	/* continue from this point */
	if (save != NULL) {
		i = BIT2WORD(*save);
		if (i == n)
			return -1;

		/*
		 * Need to continue checking the span of bits in the
		 * word until we continue onto the next word.
		 */
		if (BIT2BIT(*save) != 0) {
			span = i < n - 1 ? WORDBITS :
			    (bmap->bits - WORD2BIT(i));
			for (j = BIT2BIT(*save); j < span; j++)
				if (!bitmap_isset(bmap,
				    WORD2BIT(i) + j, pos))
					break;

			if (j == span)
				i++;
			else {
				*save = WORD2BIT(i) + j + 1;
				return (bword_t)(*save - 1);
			}
		}
	} else
		i = 0;


	for (; i < n; i++)
		if (bmap->map[pos][i] != ~(buword_t)0)
			break;

	if (i == n)
		return -1;

	span = i < n - 1 ? WORDBITS :
	    (bmap->bits - WORD2BIT(i));
	for (j = 0; j < span; j++)
		if (!bitmap_isset(bmap, WORD2BIT(i) + j, pos))
			break;

	if (j == span)
		return -1;

	if (save != NULL)
		*save = WORD2BIT(i) + j + 1;
	return (bword_t)(WORD2BIT(i) + j);
}

static inline bword_t
bitmap_find_first_isset(bitmap_t bmap, buword_t pos, buword_t *save)
{
	buword_t i, j, n, span;

	assert(pos < bmap->stride);

	n = DIVROUNDUP(bmap->bits, WORDBITS);

	/* continue from this point */
	if (save != NULL) {
		i = BIT2WORD(*save);
		if (i == n)
			return -1;

		/*
		 * Need to continue checking the span of bits in the
		 * word until we continue onto the next word.
		 */
		if (BIT2BIT(*save) != 0) {
			span = i < n - 1 ? WORDBITS :
			    (bmap->bits - WORD2BIT(i));
			for (j = BIT2BIT(*save); j < span; j++)
				if (bitmap_isset(bmap, WORD2BIT(i) + j, pos))
					break;

			if (j == span)
				i++;
			else {
				*save = WORD2BIT(i) + j + 1;
				return (bword_t)(*save - 1);
			}
		}
	} else
		i = 0;


	for (; i < n; i++)
		if (bmap->map[pos][i] != (buword_t)0)
			break;

	if (i == n)
		return -1;

	span = i < n - 1 ? WORDBITS : (bmap->bits - WORD2BIT(i));
	for (j = 0; j < span; j++)
		if (bitmap_isset(bmap, WORD2BIT(i) + j, pos))
			break;

	if (j == span)
		return -1;

	if (save != NULL)
		*save = WORD2BIT(i) + j + 1;
	return (bword_t)(WORD2BIT(i) + j);
}

/*
 * result = bmap ^ mask
 */
static inline void
bitmap_xor_mask(bitmap_t result, const bitmap_t bmap, const bitmap_t mask,
    buword_t pos)
{
	buword_t i, n;

	assert(result->bits == bmap->bits && bmap->bits == mask->bits);
	assert(result->stride == bmap->stride && bmap->stride == mask->stride);
	assert(pos < bmap->stride);

	n = DIVROUNDUP(result->bits, WORDBITS);
	for (i = 0; i < n; i++)
		result->map[pos][i] = bmap->map[pos][i] ^ mask->map[pos][i];
}

/*
 * result = bmap | mask
 */
static inline void
bitmap_or_mask(bitmap_t result, const bitmap_t bmap, const bitmap_t mask,
    buword_t pos)
{
	buword_t i, n;

	assert(result->bits == bmap->bits && bmap->bits == mask->bits);
	assert(result->stride == bmap->stride && bmap->stride == mask->stride);
	assert(pos < bmap->stride);

	n = DIVROUNDUP(result->bits, WORDBITS);
	for (i = 0; i < n; i++)
		result->map[pos][i] = bmap->map[pos][i] | mask->map[pos][i];
}

/*
 * result = bmap & mask
 */
static inline void
bitmap_and_mask(bitmap_t result, const bitmap_t bmap, const bitmap_t mask,
    buword_t pos)
{
	buword_t i, n;

	assert(result->bits == bmap->bits && bmap->bits == mask->bits);
	assert(result->stride == bmap->stride && bmap->stride == mask->stride);
	assert(pos < bmap->stride);

	n = DIVROUNDUP(result->bits, WORDBITS);
	for (i = 0; i < n; i++)
		result->map[pos][i] = bmap->map[pos][i] & mask->map[pos][i];
}

#if 0
/*
 * Save bitmap to file descriptor.
 */
static inline void
bitmap_save(bitmap_t bmap, int fd)
{

	SYS_ASSERT(uck_writen(fd, &bmap->bits, sizeof(bmap->bits)));
	SYS_ASSERT(uck_writen(fd, &bmap->nset, sizeof(bmap->nset)));
	SYS_ASSERT(uck_writen(fd, bmap->map, sizeof(buword_t) *
	    DIVROUNDUP(bmap->bits, WORDBITS)));
}

static inline bitmap_t
bitmap_restore(int fd)
{
	bitmap_t bmap;
	int n;

	bmap = (bitmap_t)malloc(sizeof(struct bitmap));
	if (bmap == NULL)
		return NULL;

	SYS_ASSERT(uck_readn(fd, &bmap->bits, sizeof(bmap->bits)));
	SYS_ASSERT(uck_readn(fd, &bmap->nset, sizeof(bmap->nset)));

	n = DIVROUNDUP(bmap->bits, WORDBITS);
	bmap->map = calloc(n, sizeof(buword_t));
	if (bmap->map == NULL) {
		free(bmap);
		return NULL;
	}

	SYS_ASSERT(uck_readn(fd, bmap->map, n * sizeof(buword_t)));

	return bmap;
}
#endif
	
#endif /* !__BITMAP_H__ */
