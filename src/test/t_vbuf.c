/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: t_vbuf.c 3773 2005-07-11 16:31:35Z mheffner $
 */

#include <stdlib.h>
#include <check.h>

#include "vdipriv.h"
#include "vdivbuf.h"

#include "suites.h"

static int
vbuf_init(vdidev_t *_dev, int ncomms)
{
	vdidev_t dev;
	struct vdi_comm_createattr *commattr;

	if (VDI_FAILED(vdi_create(&dev)))
		return 1;

	if (VDI_FAILED(vdi_init(dev)))
		return 1;

	if (VDI_FAILED(vdi_create_comms(dev, ncomms, 0, &commattr)))
		return 1;

	*_dev = dev;
	return 0;
}

static void
vbuf_teardown(vdidev_t dev)
{

	//	vdi_uninit(dev);
	vdi_destroy(dev);
}

START_TEST(vbuf_create)
{
	vdidev_t dev;
	size_t len, gotlen;
	const int testsize = sizeof(buword_t) * 8 * 2 + 7;
	const int bigtestsize = (testsize * 10) + (testsize / 2);
	void *a, *b;
	void **ptrs[testsize];
	void **bigptrs[bigtestsize];
	int i, j;
	unsigned char *cp;

	printf("testsize: %d\n", testsize);

	fail_unless(vbuf_init(&dev, 2) == 0,
	    "Can't initialize test");

	dev->vzones = vdi_vbuf_create(dev, testsize, 0);
	fail_unless(dev->vzones != NULL,
	    "Vzone was not created");

	len = 512;
	a = VDI_VBUF_GET_VBUF(dev, dev->vzones, len, &gotlen);
	fail_unless(a != NULL,
	    "Could not get buffer");

	fail_unless(gotlen > len,
	    "Vbuf didn't set size");

	memset(a, 0, gotlen);

	fail_unless(VDI_SUCCESS(vdi_vbuf_release_vbuf(dev, dev->vzones, a)),
	    "release failed");
	b = VDI_VBUF_GET_VBUF(dev, dev->vzones, len, NULL);

	fail_unless(a == b,
	    "'Alloc, release, alloc' didn't return same buffer (%p, %p)",
	    a, b);
	fail_unless(VDI_SUCCESS(vdi_vbuf_release_vbuf(dev, dev->vzones, b)),
	    "release failed2");

	for (i = 0; i < testsize; i++) {
		ptrs[i] = VDI_VBUF_GET_VBUF(dev, dev->vzones, len, &gotlen);
		if (ptrs[i] == NULL)
			printf("i: %d\n", i);
		fail_unless(ptrs[i] != NULL,
		    "Failed to get %d buffers", i);

		if (ptrs[i] != NULL)
			memset(ptrs[i], 0xd0, gotlen);
	}

	for (i = 0; i < testsize; i++)
		fail_unless(VDI_SUCCESS(vdi_vbuf_release_vbuf(dev,
		    dev->vzones, ptrs[i])), "can't release buffer");

	a = VDI_VBUF_GET_VBUF(dev, dev->vzones, len, NULL);
	fail_unless(a == b,
	    "After saturation, first buffer different");

	fail_unless(VDI_SUCCESS(vdi_vbuf_release_vbuf(dev, dev->vzones, a)),
	    "release failed3");

	for (i = 0; i < testsize; i++) {
		ptrs[i] = VDI_VBUF_GET_VBUF(dev, dev->vzones, len, &gotlen);
		fail_unless(ptrs[i] != NULL,
		    "Failed to get %d buffers", i);

		if (ptrs[i] != NULL)
			memset(ptrs[i], i, gotlen);
	}

	for (i = 0; i < testsize; i++) {
		if ((i % 2) == 0) {
			for (j = 0, cp = (unsigned char *)ptrs[i]; j < gotlen;
			     j++)
				fail_unless(cp[j] == i,
				    "buf changed! cp[%d] == %d (! %d)",
				    j, cp[j], i);

			fail_unless(VDI_SUCCESS(vdi_vbuf_release_vbuf(dev,
			    dev->vzones, ptrs[i])),
			    "can't release buf on even cycle");
		}
	}

	for (i = 0; i < testsize; i++) {
		if ((i % 2) == 0) {
			ptrs[i] = VDI_VBUF_GET_VBUF(dev, dev->vzones, len,
			    &gotlen);
			fail_unless(ptrs[i] != NULL,
			    "Failed to get buffer %d", i);
		}

		if (ptrs[i] != NULL)
			memset(ptrs[i], i, gotlen);
	}

	for (i = 0; i < testsize; i++) {
		if ((i % 2) == 1) {
			for (j = 0, cp = (unsigned char *)ptrs[i]; j < gotlen;
			     j++)
				fail_unless(cp[j] == i,
				    "buf changed! cp[%d] == %d (! %d)",
				    j, cp[j], i);

			fail_unless(VDI_SUCCESS(vdi_vbuf_release_vbuf(dev,
			    dev->vzones, ptrs[i])),
			    "can't release buf on odd cycle");
		}
	}

	for (i = 0; i < testsize; i++) {
		if ((i % 2) == 0) {
			for (j = 0, cp = (unsigned char *)ptrs[i]; j < gotlen;
			     j++)
				fail_unless(cp[j] == i,
				    "buf changed! cp[%d] == %d (! %d)",
				    j, cp[j], i);

			fail_unless(VDI_SUCCESS(vdi_vbuf_release_vbuf(dev,
			    dev->vzones, ptrs[i])),
			    "can't release buf on even cycle");
		}
	}


	a = VDI_VBUF_GET_VBUF(dev, dev->vzones, len, NULL);
	fail_unless(a == b,
	    "After even/odd saturation, first buffer different");

	fail_unless(VDI_SUCCESS(vdi_vbuf_release_vbuf(dev, dev->vzones, a)),
	    "release failed");

	fail_unless(VDI_FAILED(vdi_vbuf_release_vbuf(dev, dev->vzones, a)),
	    "release succeeded after list empty");

	/* additional tests for scalable vbuf */
	for (i = 0; i < bigtestsize; i++) {
		bigptrs[i] = VDI_VBUF_GET_VBUF(dev, dev->vzones, len, &gotlen);
		fail_unless(bigptrs[i] != NULL,
		    "Failed to get %d buffers", i);

		if (bigptrs[i] != NULL)
			memset(bigptrs[i], i, gotlen);
	}

	fail_unless(vdi_vbuf_get_inuse(dev, dev->vzones) == bigtestsize,
	    "Not all nodes added after bigtest (got %d, want: %d)",
	    vdi_vbuf_get_inuse(dev, dev->vzones), bigtestsize);

	for (i = 0; i < bigtestsize; i++)
		fail_unless(VDI_SUCCESS(vdi_vbuf_release_vbuf(dev,
		    dev->vzones, bigptrs[i])), "can't release buffer");

	fail_unless(VDI_FAILED(vdi_vbuf_release_vbuf(dev, dev->vzones, bigptrs[0])),
	    "release succeeded after list empty");


	for (i = 0; i < bigtestsize; i++) {
		bigptrs[i] = VDI_VBUF_GET_VBUF(dev, dev->vzones, len, &gotlen);
		fail_unless(bigptrs[i] != NULL,
		    "Failed to get %d buffers", i);

		if (bigptrs[i] != NULL)
			memset(bigptrs[i], i, gotlen);
	}

	for (i = 0; i < bigtestsize; i++)
		if ((i % 2) == 0)
			fail_unless(VDI_SUCCESS(vdi_vbuf_release_vbuf(dev,
			    dev->vzones, bigptrs[i])), "can't release buffer");
	for (i = 0; i < bigtestsize; i++)
		if ((i % 2) == 1)
			fail_unless(VDI_SUCCESS(vdi_vbuf_release_vbuf(dev,
			    dev->vzones, bigptrs[i])), "can't release buffer");

	fail_unless(vdi_vbuf_get_inuse(dev, dev->vzones) == 0,
	    "Inuse is not zero after bigtest2");


	vbuf_teardown(dev);
}
END_TEST


Suite *
vbuf_suite(void)
{
	Suite *s = suite_create("Vbuf");
	TCase *tc_core = tcase_create("Core");

	suite_add_tcase(s, tc_core);

	tcase_add_test(tc_core, vbuf_create);
	return s;
}
