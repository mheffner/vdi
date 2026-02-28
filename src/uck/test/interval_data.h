/******************************************************************************
 * File Name: interval_data.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   6/14/2005
 *
 * Description: 
 *
 ******************************************************************************
 */
#ifndef INTERVAL_DATA_H
#define INTERVAL_DATA_H

#include <ctypes.h>
#include <uck_utils.h>

typedef enum {NONE, SINGLE, DUAL, ENCLOSED, NUM_OVERLAP } overlap_enum_t;

struct intrvl {
	buword_t low, len;
	void *magic;
};

static inline buword_t 
interval_high(struct intrvl i)
{
	return ((i).low + (i).len);
}

static inline int
intrvl_comp_count(const int ord_count)
{
	assert(ord_count >= 16);
	return (ord_count >> 4);
}

static inline int
intrvl_gapsize(int count, int range_high)
{
	/* we divide the range by the count of intervals and then 
	 * divide by two again, figuring that half the range will be
	 * intervals and half will be gaps
	 */
	return (uck_flp2(range_high)/uck_flp2(count)) >> 1;
}

int
create_interval_data(struct intrvl * intervals, struct intrvl *ord_intervals,
		int count, int range_high);


int
create_complete_overlaps(struct intrvl *ord_intervals, int ord_count,
		struct intrvl *comp_intervals);

#endif /* INTERVAL_DATA_H */
