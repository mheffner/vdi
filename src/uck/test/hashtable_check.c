/*
 * $Id: hashtable_check.c 3567 2005-06-24 19:48:18Z mheffner $
 */
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <unistd.h>

#include <time.h>

#include <check.h>

#include <uck_check.h>
#include <hash_table.h>

/* Defines number of entries to test */
#define TEST_SIZE 8192

/* we'll perform all tests on two hashtables, one with 
 * 0 collisions and one with lots of collisions
 */
#define SMALL_TABLE_SIZE (TEST_SIZE >> 3)
#define BIG_TABLE_SIZE   (TEST_SIZE << 2)


uck_htbl_t small_ht;
uck_htbl_t big_ht;

static void
setup_ht(void)
{
	big_ht = uck_htbl_create(BIG_TABLE_SIZE);
	small_ht = uck_htbl_create(SMALL_TABLE_SIZE);
}

static void
teardown_ht(void)
{
	uck_htbl_destroy(big_ht);
	uck_htbl_destroy(small_ht);
}

static void
ht_insert(char *key, size_t keylen, void *data, int expected)
{
	fail_unless(uck_htbl_insert(big_ht, key, keylen, data) == expected,
				"Big insert failed");
	fail_unless(uck_htbl_insert(small_ht, key, keylen, data) == expected,
				"Small insert failed");
}

static void
ht_set(char *key, size_t keylen, void *data, int autoinsert, int expected)
{
	fail_unless(uck_htbl_set(big_ht, key, keylen, data, autoinsert)
			== expected, "Big set failed");
	fail_unless(uck_htbl_set(small_ht, key, keylen, data, autoinsert)
			== expected, "Big set failed");
}

static void
ht_check_keyval(char *key, size_t keylen, void *data)
{
	void *ret;

	fail_unless(uck_htbl_find(big_ht, key, keylen, &ret) &&
	    ret == data,
			"Big Lookup failed");
	fail_unless(uck_htbl_find(small_ht, key, keylen, &ret) &&
	    ret == data,
			"Small Lookup failed");
}

/* store the key/val pair i/i for all i from 1 --> TEST_SIZE inclusive */
static void
ht_fill_unique(void)
{
	unsigned long i;

	for(i = 1; i<=TEST_SIZE; i++) {
		ht_insert((char*)&i, sizeof(i), (void *)i, 1);
	}
}

static void
ht_check_dup(uck_htbl_t src, uck_htbl_t dest)
{
	uck_htbl_iter_t ti;
	unsigned long key, val, dup_val;
	int key_len;
	void *ptr;

	/* make sure the new tables match */
	key_len = sizeof(key);
	UCK_HTBL_FOREACH(src, ti){

		/* get the key and the data */
		fail_unless(uck_htbl_iter_key(ti, &key, &key_len),
				"Failed to retrieve iter key\n");
		fail_unless(sizeof(key) == key_len, "Wrong key_len\n");

		val = (intptr_t) uck_htbl_iter_data(ti);

		/* get the val for this key from the duped table */
		fail_unless(uck_htbl_find(dest, (void *)&key, key_len, &ptr),
				"Failed to locate duplicate key\n");
		dup_val = (intptr_t) ptr;

		/* make sure they match */
		fail_unless(dup_val == val, "Values don't match\n");
	}
}

static void
ht_dup_tables(int resize)
{
	unsigned long small_size, big_size;
	uck_htbl_t small_dup, big_dup;

	/* set the table sizes */
	if(resize)
		small_size = big_size = 0;
	else{
		small_size = SMALL_TABLE_SIZE;
		big_size = BIG_TABLE_SIZE;
	}

	/* dup 'em */
	fail_if(NULL == (small_dup = uck_htbl_dup(small_ht, small_size)),
			"Failed to dup small table, resize=%d\n", resize);
	fail_if(NULL == (big_dup = uck_htbl_dup(big_ht, big_size)),
			"Failed to dup big table, resize=%d\n", resize);

	/* make sure they match */
	ht_check_dup(small_ht, small_dup);
	ht_check_dup(big_ht, big_dup);

	/* free the mem */
	uck_htbl_destroy(big_dup);
	uck_htbl_destroy(small_dup);

}

START_TEST(hashtable_dup)
{
	ht_fill_unique();

	/* test duplication with curr size */
	ht_dup_tables(TRUE);

	/* test it with orig table size */
	ht_dup_tables(FALSE);
}
END_TEST

START_TEST(hashtable_insert_unique)
{
	unsigned long i;

	ht_fill_unique();

	/* ht_fill_unique stores montonically increasing values as data */
	for(i = 1; i<=TEST_SIZE; i++) {
		ht_check_keyval((char*)&i, sizeof(i), (void *) i);
	}

}
END_TEST

START_TEST(hashtable_insert_duplicate)
{
	unsigned long key, i;

	for(i = 2; i<=TEST_SIZE; i++) {
		if(i%2) {
			key = i-1;
			ht_insert((char*)&key, sizeof(key), (void *)i, 0);
		} else {
			ht_insert((char*)&i, sizeof(i), (void *)i, 1);
		}
	}

	for(i = 2; i<=TEST_SIZE; i+=2) {
		ht_check_keyval((char*)&i, sizeof(i), (void *) i);
	}

}
END_TEST

START_TEST(hashtable_set)
{
	unsigned long i;

	/* insert data */
	for(i = 1; i <= TEST_SIZE; i++) {
		ht_insert((char*)&i, sizeof(i), (void *)i, 1);
	}

	/* change values */
	for(i = 1; i <= TEST_SIZE; i++) {
		ht_check_keyval((char*)&i, sizeof(i), (void *) i);
		ht_set((char*)&i, sizeof(i), (void *)(i*2), 0, 0);
		ht_check_keyval((char*)&i, sizeof(i), (void *) (i*2));
	}

	/* set keys that are not inserted yet */
	for(i = TEST_SIZE+1; i < (TEST_SIZE << 1) ; i++) {
		ht_set((char*)&i, sizeof(i), (void *)(i), 0, -1);
		ht_set((char*)&i, sizeof(i), (void *)(i), 1, 1);
	}

	for(i = TEST_SIZE+1; i < (TEST_SIZE << 1); i++) {
		ht_check_keyval((char*)&i, sizeof(i), (void *) i);
	}
}
END_TEST

START_TEST(hashtable_delete_test)
{
	long *vals;
	long i, j, t;
	const int testsize = BIG_TABLE_SIZE << 2;

	vals = (long *)malloc(sizeof(long) * testsize);
	fail_if(vals == NULL, "malloc borked");

	srandom(time(NULL));

	for (i = 0; i < testsize; i++)
		vals[i] = i;

	for (i = 0; i < testsize; i++) {
		j = random() % testsize;

		t = vals[j];
		vals[j] = vals[i];
		vals[i] = t;
	}

	for (i = 0; i < testsize; i++) {
		fail_if(uck_htbl_insert(big_ht, &vals[i], sizeof(vals[i]),
			    vals) != 1,
		    "Failed to insert key into hash table");
	}

	for (i = 0; i < testsize; i++) {
		j = random() % testsize;

		t = vals[j];
		vals[j] = vals[i];
		vals[i] = t;
	}

#ifdef WITH_PROFILE
	uck_htbl_stats(big_ht, STDOUT_FILENO, FALSE, NULL, NULL, NULL);
#endif

	for (i = 0; i < testsize; i++) {
		fail_if(!uck_htbl_find(big_ht, &vals[i], sizeof(vals[i]), NULL),
		    "Failed to find element");
		fail_if(uck_htbl_delete(big_ht, &vals[i], sizeof(vals[i])) != 1,
		    "Failed to remove key from hash table");
	}
}
END_TEST


DECLARE_SUITE_FUNC(hashtable_suite);

Suite *hashtable_suite (void)
{
	Suite *s = suite_create ("hashtable");

	TCase *tc;

	tc = tcase_create ("main");
	suite_add_tcase (s, tc);
	tcase_add_checked_fixture(tc, setup_ht, teardown_ht);
	tcase_set_timeout(tc, 30);
	tcase_add_test (tc, hashtable_insert_unique);
	tcase_add_test (tc, hashtable_insert_duplicate);
	tcase_add_test (tc, hashtable_set);
	tcase_add_test (tc, hashtable_dup);
	tcase_add_test (tc, hashtable_delete_test);

	return s;
}
