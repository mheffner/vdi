/******************************************************************************
 * File Name: interval_data.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   6/14/2005
 * Modified:  $Id: interval_data.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: For a detailed module description refer to interval_data.h
 * 
 ******************************************************************************
 */
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <ctypes.h>
__RCSID("$Id: interval_data.c 4087 2005-08-02 20:34:51Z njones $");

#include <uck_check.h>
#include <uck_assert.h>

#include <interval_data.h>

static void
reorder_intervals(struct intrvl *intervals, const int count)
{
	int i, r;

#ifndef CHECK_DEBUG
	srandom(time(NULL));
#endif

	/* randomize order */
	for (i = 0 ; i < count; i++) {
		struct intrvl save;

		r = random() % count;
		save = intervals[r];
		intervals[r] = intervals[i];
		intervals[i] = save;
	}
}

/* gen_comp_intervals()
 * Generate a set of intervals each of which completely overlaps
 * 1-n intervals in the ordered set.
 *
 * Parameters:
 * 	intervals: an ordered set of non-overlapping intervals
 * 	count: the number of intervals in the ordered set
 * 	comp_intervals: empty array that will be filled with a set of intervals
 * 		each of which completely overlaps a set of intervals in the
 * 		ordered set.
 *
 * While generating the set of complete_overlaps, intervals is mutated to
 * contain the original ordered set with all complete overlaps merged in.
 * 
 * Returns:
 * 	The number of intervals in the ordered set after merging in the
 * 	complete overlaps.
 * 
 */
static int
gen_comp_intervals(struct intrvl * intervals, const long count,
		struct intrvl * comp_intervals)
{
	int i, lo, hi, ovr_count;
	int m = count;
	int comp_count, ovr_max;

	comp_count = intrvl_comp_count(count);
	ovr_max    = (m / (2*comp_count) );

	CD("Generating %d complete overlaps, a max of %d each\n", comp_count,
			ovr_max);

	/* now we need to add a few completely overlapping intervals */
	for(i = 0; i < comp_count; i++){
		/* figure out how many we want to overlap */
		ovr_count = (rand()%(ovr_max));

		/* make sure we don't overflow merged list */
		lo = rand() % (m - ovr_count);
		hi = lo + ovr_count;

		CD("Inserting a COMPLETE that starts at %d and is %d items\n",
				lo, ovr_count);

		CD("Overlap: %ld->%ld --> %ld->%ld\n", intervals[lo].low,
				interval_high(intervals[lo]),
				intervals[hi].low,
				interval_high(intervals[hi]));

		/* special case
		 * If its a single overlap, i.e. ovr_count == 0, just skip this
		 * */
		if(0 != ovr_count){
			/* Approx. 1/2 the time, partially overlap the edges */
			if(rand()%2 || intervals[lo].low == 0){
				intervals[lo].low = intervals[lo].low;
				intervals[lo].len = interval_high(intervals[hi])
					- intervals[lo].low;
			} else {
				intervals[lo].low--;
				intervals[lo].len = (interval_high(intervals[hi])
						- intervals[lo].low)+2;
			}
		}

		/* meta tests */
		if(lo > 0){
			assert(intervals[lo].low
					> interval_high(intervals[lo-1]));
		}

		assert(interval_high(intervals[lo])
				>= interval_high(intervals[hi]));

		/* record the entry */
		memcpy(comp_intervals+i, intervals+lo, sizeof(*comp_intervals));
		assert((int)(comp_intervals[i].low) >= 0);

		/* collapse the overlapped entries */
		if(0 != ovr_count){
			memmove(intervals + lo + 1, intervals + hi + 1,
					(m - hi) * sizeof(*intervals));
			m -= hi - lo;
		}
	}

	return m;
}

static int
merge_intervals(struct intrvl * intervals, const long count)
{
	int m, i;
	struct intrvl *merged;
	struct intrvl *ins;

	/*  go through the ordered copy and merge overlapping entries 
	 * so that its contents will mirror the correct tree contents
	 */
	merged = intervals;
	for(i=1, m=0; i < count; i++){
		ins = intervals + i;

		if(ins->low > interval_high(*merged)){
			*(++merged) = *ins;
			m++;
		}

		else if(interval_high(*ins) > interval_high(*merged)){

			/* there is overlap, merge this one */
			merged->len += interval_high(*ins)
				 - interval_high(*merged);

		} else if(ins->low < merged->low) {

			/* should be an enclosed interval from a previous
			 * one, ignore it */

#ifdef CHECK_DEBUG
			/* make sure we didn't screw up 
			 * yes this is n^2, its debug mode on a test,
			 * cry me a river */
			int j;
			buword_t j_lo, j_hi;
			for(j = 0; j <= m; j++){
				/* heh ... */
				j_lo = intervals[j].low;
				j_hi = interval_high(intervals[j]);

				/* first interval whose low is >= to curr is the
				 * first overlapped entry
				 */
				if(j_hi >= ins->low){
					assert(ins->low > j_lo);
					break;
				}
			}
#endif

		}
	}

	CD("There are %d ordered/merged intervals\n", m);

	return m;
}

/*
 * generate a set of overlapping intervals
 */
static void
generate_intervals(struct intrvl * intervals, int count, int range_high)
{
	int i, super;
	overlap_enum_t overlap;
	buword_t low;
	int gapsize;

	gapsize = intrvl_gapsize(count, range_high);

	/* 
	 * Populate an interval array with n/2 non-overlapping intervals
	 * and n/2 intervals which randomly overlap one of the three types
	 */

	CD("\n");

	for(i = 0,low=0; i < count; i+=2, low+=(gapsize<<1)){

		/* do the standard non-overlapping sized gap
		 * (this may overlap the last interval that was
		 * randomly overlapped, but we don't know here)
		 */
		intervals[i].low = low;
		intervals[i].len = gapsize;

		CD("Interval %d is %ld -> %ld\n", i, intervals[i].low,
				intervals[i].len + intervals[i].low);

		/*
	 	 * Randomly fill in the gaps with non-overlapping, 
		 * singly-overlapping,
	 	 * and dual-overlapping intervals
	 	 */

		/* Determine the type of overlap */
		overlap = rand()%NUM_OVERLAP;
#ifdef CHECK_DEBUG
		switch(overlap){
#define X(x) case x: CD("Generating an overlap of type %s\n", #x); break;
			X(NONE);
			X(SINGLE);
			X(DUAL);
			X(ENCLOSED);
			default: abort();
#undef X
		}
#endif
		switch(overlap){
			case NONE:
				//none++;
				intervals[i+1].low = low+gapsize+(gapsize>>2);
				intervals[i+1].len = gapsize>>1;
				break;

			case SINGLE:
				//single++;
				/* Pick either the high or low side of the gap 
				 * to overlap 
				 */

				/* HIGH */
				if(rand()%2){
					intervals[i+1].low = (low + gapsize)
						+ (gapsize >> 1);
				//	h++;
				} else {
					intervals[i+1].low = low + gapsize;
				//	l++;
				}

				intervals[i+1].len = (gapsize>>1);
				break;

			case DUAL:
				//dual++;
				/* overlap both sides */
				intervals[i+1].low = low+gapsize;
				intervals[i+1].len = gapsize;
				break;

			case ENCLOSED:
				if(0 == i)
					super = 0;
				else
					super = rand()%i;

				intervals[i+1].low = intervals[super].low+1;
				intervals[i+1].len = intervals[super].len-2;
				break;

			default:
				abort();
				break;
		}

		CD("Interval %d is %ld -> %ld\n", i+1, intervals[i+1].low,
				interval_high(intervals[i+1]));
	}

}

int
create_interval_data(struct intrvl * intervals, struct intrvl *ord_intervals,
		int count, int range_high)
{
	int m_count;

	/* make sure user is playing nice */
	count = uck_flp2(count);
	range_high = uck_flp2(range_high);

	/* get a set of intervals */
	generate_intervals(intervals, count, range_high);

	/* copy and then merge the copy */
	memcpy(ord_intervals, intervals, count * sizeof(struct intrvl));
	m_count = merge_intervals(ord_intervals, count);

	/* randomly arrange the unmerged intervals */
	reorder_intervals(intervals, count);

	return m_count;



}

int
create_complete_overlaps(struct intrvl *ord_intervals, int ord_count,
		struct intrvl *comp_intervals)
{
	int m_count;

	/* add the completely overlapping intervals */
	m_count = gen_comp_intervals(ord_intervals, ord_count,
			comp_intervals);

	/* randomly arrange the unmerged intervals */
	reorder_intervals(comp_intervals, intrvl_comp_count(ord_count));

	return m_count;
}
