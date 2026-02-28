/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id");

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <check.h>

#include "uck_assert.h"
#include "uck_ioutils.h"
#include "uck_cfg.h"

#define MAX_CFG_SIZE	1024

START_TEST(cfg_check)
{
	uck_cfg_t cfg, cfg2;
	uck_cfg_keys_t keyi;
	int i;
	const char *strs[] = {
		"FOO",
		"BAR",
		"FOOBAR",
		"BARFOO",
		NULL,
	};

	const char *file =
	    "#\n"
	    "# This is a config file example	\n"
	    "#			                \n"
	    "\n"
	    "  OPTION1		456		\n"
	    "OPTION2 foobar\n"
	    "\n"
	    "#OPTION3 3\n"
	    "\n"
	    "	OPTION4	0x123";
	const char *file_cfgs[] =
	   {  "OPTION1", "456", "OPTION2", "foobar", "OPTION4", "0x123", NULL };
	char tmpfname[64] = "/tmp/cfgchkXXXXXXXXX";
	struct uck_cfg_errinfo errinfo;
	int fd;
	long envtest;
	uck_bool_t booltest;

	cfg = uck_cfg_create(MAX_CFG_SIZE);

	/* Long test */
	for (i = 0; strs[i] != NULL; i++)
		cfg->set_long(cfg, strs[i], i);

	for (i = 0; strs[i] != NULL; i++) {
		long val;

		fail_unless(cfg->exists(cfg, strs[i]),
		    "%s doesn't exist", strs[i]);

		fail_unless(cfg->get_long(cfg, strs[i], &val) &&
		    (int)val == i,
		    "Incorrect value for %s (want: %d, got %d)",
		    strs[i], i, (int)val);
	}

#if 0
	/* test environment variable override */
	setenv(strs[0], "10", 1);
	fail_if(!cfg->get_long(cfg, strs[0], &envtest),
	    "Environment variable overrride var(%s) doesn't exist!", strs[0]);
	fail_if(envtest != 10,
"Environment variable override (%s) value incorrect (want: 10, got: %d)",
	    strs[0], envtest);
	unsetenv(strs[0]);
#endif

	for (i = 0; strs[i] != NULL; i++)
		cfg->remove(cfg, strs[i]);

	/* Int test */
	for (i = 0; strs[i] != NULL; i++)
		cfg->set_int(cfg, strs[i], i);

	for (i = 0; strs[i] != NULL; i++) {
		int val;

		fail_unless(cfg->exists(cfg, strs[i]),
		    "%s doesn't exist", strs[i]);

		fail_unless(cfg->get_int(cfg, strs[i], &val) &&
		    val == i,
		    "Incorrect value for %s (want: %d, got %d)",
		    strs[i], i, val);
	}

	for (i = 0; strs[i] != NULL; i++)
		cfg->remove(cfg, strs[i]);

	/* String test */
	for (i = 0; strs[i] != NULL; i++)
		cfg->set_str(cfg, strs[i], strs[i]);

	for (i = 0; strs[i] != NULL; i++) {
		char *val;

		fail_unless(cfg->exists(cfg, strs[i]),
		    "%s doesn't exist", strs[i]);

		fail_unless(cfg->get_str(cfg, strs[i], &val) &&
		    strcmp(val, strs[i]) == 0,
		    "Incorrect value for %s (want: %s, got %s)",
		    strs[i], strs[i], val);
	}

	for (i = 0; strs[i] != NULL; i++)
		cfg->remove(cfg, strs[i]);

	cfg->clear(cfg);

	/* Boolean tests */
	cfg->set_str(cfg, "BOOLTEST", "Off");
	fail_if(!cfg->get_bool(cfg, "BOOLTEST", &booltest) || booltest,
	    "Can't read correct boolean");
	cfg->set_str(cfg, "BOOLTEST", "True");
	fail_if(!cfg->get_bool(cfg, "BOOLTEST", &booltest) || !booltest,
	    "Can't read true boolean value.");
	cfg->set_str(cfg, "BOOLTEST", "Onn");
	fail_if(cfg->get_bool(cfg, "BOOLTEST", &booltest),
	    "Read invalid boolean value");

	cfg->clear(cfg);

	/*
	 * File save/load tests.
	 */

	fd = mkstemp(tmpfname);
	fail_unless(fd != -1, "Failed to create tmp file.");

	SYS_ASSERT(uck_writen(fd, file, strlen(file)));

	close(fd);

	cfg2 = uck_cfg_create(512);
	fail_unless(cfg2 != NULL, "Failed to create config");

	fail_unless(cfg2->load(cfg2, tmpfname, &errinfo),
	    "Failed to load config file");
	uck_cfg_errinfo_free(&errinfo);

	/* create config similar to file */
	for (i = 0; file_cfgs[i] != NULL; i += 2)
		cfg->set_str(cfg, file_cfgs[i], file_cfgs[i + 1]);

	/* check size */
	fail_unless(cfg2->length(cfg2) == cfg->length(cfg),
	    "Sizes different (%d != %d)", cfg2->length(cfg2),
	    cfg->length(cfg));

	for (i = 0; file_cfgs[i] != NULL; i += 2) {
		char *str;

		fail_unless(cfg2->get_str(cfg2, file_cfgs[i], &str),
		    "Failed to read string");
		fail_unless(strcmp(file_cfgs[i + 1], str) == 0,
		    "Strings don't match for %s (%s != %s)",
		    file_cfgs[i], file_cfgs[i + 1], str);
	}

	/* save to file! */
	fail_unless(cfg->save(cfg, tmpfname, &errinfo),
	    "Failed to save to file");

	uck_cfg_errinfo_free(&errinfo);

	cfg->clear(cfg);

	fail_unless(cfg->length(cfg) == 0,
	    "Length not zero after clear");

	/* now reload... */
	fail_unless(cfg->load(cfg, tmpfname, &errinfo),
	    "Failed to reload saved file");

	uck_cfg_errinfo_free(&errinfo);

	/* iterate through the keys of the original loaded file
	 * and compare them with the saved-then-reloaded version
	 */

	for (keyi = cfg->key_iter(cfg);
	     keyi != NULL;
	     keyi = keyi->next(keyi)) {
		char *str1, *str2;

		fail_unless(cfg2->get_str(cfg2, keyi->key(keyi), &str1),
		    "Failed to retrieve key value");
		fail_unless(cfg->get_str(cfg, keyi->key(keyi), &str2),
		    "Failed to retrieve key value (2)");
		fail_unless(strcmp(str1, str2) == 0,
		    "Key values don't match for %s (%s != %s)",
		    keyi->key(keyi), str1, str2);
	}

	/* test failure */
	fail_unless(
		!cfg->load(cfg, "/tmp/hope-this-file-does-not-exist",
		    &errinfo), "Should have failed to load non-existent file.");
	fail_unless(errinfo.err_type == UCK_CFGERR_FILE,
	    "Failure condition not FILE (%d)", errinfo.err_type);
	uck_cfg_errinfo_free(&errinfo);

	/* cleanup... */
	unlink(tmpfname);
	uck_cfg_destroy(cfg);
	uck_cfg_destroy(cfg2);
}
END_TEST

Suite *
cfg_suite(void)
{
	Suite *s = suite_create("Configure");

	TCase *tc = tcase_create("cfg check");

	tcase_add_test(tc, cfg_check);

	suite_add_tcase(s, tc);

	return s;
}
