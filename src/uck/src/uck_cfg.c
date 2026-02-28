/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * Configuration settings container using key/value pairs.
 */

#include <ctypes.h>
__RCSID("$Id: uck_cfg.c 3872 2005-07-18 19:38:18Z njones $");

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#include "uck_assert.h"
#include "uck_cfg.h"
#include "uck_ioutils.h"
#include "uck_string.h"
#include "hash_table.h"

#define CONFIG_FILE_DELIMS	" \t\n"

struct uck_cfg_data {
	uck_htbl_t	htbl;
};

#define INIT_CFG_ERRINFO(errinfo)			\
do {							\
	if (errinfo != NULL) {				\
		errinfo->err_loc = -1;			\
		errinfo->err_key = NULL;		\
	}						\
} while (0)

#define SET_CFG_ERRINFO_TYPE(errinfo, type)		\
do {							\
	if (errinfo != NULL)				\
		(errinfo)->err_type = type;		\
} while (0)

static void	uck_cfg_set_long(uck_cfg_t cfg, const char *key, long val);
static void	uck_cfg_set_int(uck_cfg_t cfg, const char *key, int val);
static void	uck_cfg_set_str(uck_cfg_t cfg, const char *key,
		    const char *val);
static void	uck_cfg_set_bool(uck_cfg_t cfg, const char *key,
		    uck_bool_t val);

static char		*uck_cfg_getinenv(const char *key);

static uck_bool_t	uck_cfg_get_long(const uck_cfg_t cfg, const char *key,
			    long *val);
static uck_bool_t	uck_cfg_get_int(const uck_cfg_t cfg, const char *key,
			    int *val);
static uck_bool_t	uck_cfg_get_str(const uck_cfg_t cfg, const char *key,
			    char **val);
static uck_bool_t	uck_cfg_get_bool(const uck_cfg_t cfg, const char *key,
			    uck_bool_t *val);

static uck_bool_t	uck_cfg_exists(const uck_cfg_t cfg, const char *key);

static void		uck_cfg_clear(uck_cfg_t cfg);
static void		uck_cfg_remove(uck_cfg_t cfg, const char *key);

static uck_bool_t	uck_cfg_savefd(const uck_cfg_t cfg, int fd,
			    struct uck_cfg_errinfo *errinfo);
static uck_bool_t	uck_cfg_save(const uck_cfg_t cfg, const char *file,
			    struct uck_cfg_errinfo *errinfo);

static uck_bool_t	uck_cfg_loadfd(uck_cfg_t cfg, int fd,
			    struct uck_cfg_errinfo *errinfo);
static uck_bool_t	uck_cfg_load(uck_cfg_t cfg, const char *file,
			    struct uck_cfg_errinfo *errinfo);

static int		uck_cfg_length(const uck_cfg_t cfg);

static uck_cfg_keys_t	uck_cfg_key_iter(uck_cfg_t cfg);
static const char	*uck_cfg_key_key(const uck_cfg_keys_t key);
static uck_cfg_keys_t	uck_cfg_key_next(uck_cfg_keys_t key);
static void		uck_cfg_key_finish(uck_cfg_keys_t key);

uck_cfg_t
uck_cfg_create(int maxsize)
{
	uck_cfg_t cfg;

	/* Make sure big enough and power of 2. */
	assert(maxsize > 0 &&
	    ((maxsize - 1) | maxsize) + 1 == (maxsize << 1));

	cfg = (uck_cfg_t)malloc(sizeof(*cfg));
	if (cfg == NULL)
		return NULL;

	cfg->data = (uck_cfg_data_t)malloc(sizeof(*cfg->data));
	if (cfg->data == NULL) {
		free(cfg);
		return NULL;
	}

	cfg->data->htbl = uck_htbl_create(maxsize);
	if (cfg->data->htbl == NULL) {
		free(cfg->data);
		free(cfg);

		return NULL;
	}

	/* set func handles */
	cfg->set_long = uck_cfg_set_long;
	cfg->set_int = uck_cfg_set_int;
	cfg->set_str = uck_cfg_set_str;
	cfg->set_bool = uck_cfg_set_bool;

	cfg->get_long = uck_cfg_get_long;
	cfg->get_int = uck_cfg_get_int;
	cfg->get_str = uck_cfg_get_str;
	cfg->get_bool = uck_cfg_get_bool;

	cfg->exists = uck_cfg_exists;
	cfg->clear = uck_cfg_clear;
	cfg->remove = uck_cfg_remove;

	cfg->save = uck_cfg_save;
	cfg->savefd = uck_cfg_savefd;

	cfg->load = uck_cfg_load;
	cfg->loadfd = uck_cfg_loadfd;

	cfg->length = uck_cfg_length;

	cfg->key_iter = uck_cfg_key_iter;

	return cfg;
}

void
uck_cfg_destroy(uck_cfg_t cfg)
{

	uck_cfg_clear(cfg);
	uck_htbl_destroy(cfg->data->htbl);

	free(cfg->data);
	free(cfg);
}


static void
uck_cfg_set_long(uck_cfg_t cfg, const char *key, long val)
{
	char buf[256];
	void *old;

	snprintf(buf, sizeof(buf), "%ld", val);

	if (uck_htbl_find(cfg->data->htbl, key, strlen(key), &old))
		free(old);

	uck_htbl_set(cfg->data->htbl, key, strlen(key), strdup(buf), TRUE);
}

static void
uck_cfg_set_int(uck_cfg_t cfg, const char *key, int val)
{

	uck_cfg_set_long(cfg, key, (long)val);
}

static void
uck_cfg_set_str(uck_cfg_t cfg, const char *key, const char *val)
{
	void *old;

	if (uck_htbl_find(cfg->data->htbl, key, strlen(key), &old))
		free(old);

	uck_htbl_set(cfg->data->htbl, key, strlen(key), strdup(val), TRUE);
}

static void
uck_cfg_set_bool(uck_cfg_t cfg, const char *key, uck_bool_t val)
{
	char buf[16];
	void *old;

	snprintf(buf, sizeof(buf), "%s", val ? "Yes" : "No");

	if (uck_htbl_find(cfg->data->htbl, key, strlen(key), &old))
		free(old);

	uck_htbl_set(cfg->data->htbl, key, strlen(key), strdup(buf), TRUE);
}

static char *
uck_cfg_getinenv(const char *key __argunused)
{

#if 0
	return getenv(key);
#else
	return NULL;
#endif
}

static uck_bool_t
uck_cfg_get_long(const uck_cfg_t cfg, const char *key, long *val)
{
	long tmp;
	char *str, *cp;

	str = uck_cfg_getinenv(key);
	if (str == NULL) {
		void *ret;
		if (!uck_htbl_find(cfg->data->htbl, key, strlen(key), &ret)) {
			*val = 0;
			return FALSE;
		}

		str = (char *)ret;
	}

	tmp = strtol(str, &cp, 0);
	if (*cp != '\0') {
		*val = 0;
		return FALSE;
	}

	*val = tmp;
	return TRUE;
}

static uck_bool_t
uck_cfg_get_int(const uck_cfg_t cfg, const char *key, int *val)
{
	long tmp;

	if (!uck_cfg_get_long(cfg, key, &tmp)) {
		*val = 0;
		return FALSE;
	}

	*val = (int)tmp;
	return TRUE;
}

static uck_bool_t
uck_cfg_get_str(const uck_cfg_t cfg, const char *key, char **val)
{

	*val = uck_cfg_getinenv(key);
	if (*val == NULL) {
		void *ret;

		if (!uck_htbl_find(cfg->data->htbl, key, strlen(key), &ret))
			*val = NULL;
		else
			*val = (char *)ret;
	}

	return *val != NULL;
}

static uck_bool_t
uck_cfg_get_bool(const uck_cfg_t cfg, const char *key, uck_bool_t *val)
{
	char *str;
	unsigned int i;
	const char *strings_true[] =
	    {
		    "Yes",
		    "On",
		    "True",
		    "Y",
		    "1",
	    };
	const char *strings_false[] =
	    {
		    "No",
		    "Off",
		    "False",
		    "N",
		    "0",
	    };

	if (!cfg->get_str(cfg, key, &str)) {
		*val = FALSE;
		return FALSE;
	}

	for (i = 0; i < sizeof(strings_true)/sizeof(strings_true[0]); i++)
		if (strcasecmp(str, strings_true[i]) == 0) {
			*val = TRUE;
			return TRUE;
		}

	for (i = 0; i < sizeof(strings_false)/sizeof(strings_false[0]); i++)
		if (strcasecmp(str, strings_false[i]) == 0) {
			*val = FALSE;
			return TRUE;
		}

	/* bogus value */
	*val = FALSE;
	return FALSE;
}

static uck_bool_t
uck_cfg_exists(const uck_cfg_t cfg, const char *key)
{

	return uck_cfg_getinenv(key) != NULL ||
	    uck_htbl_find(cfg->data->htbl, key, strlen(key), NULL);
}

static void
uck_cfg_clear(uck_cfg_t cfg)
{
	uck_htbl_iter_t hti;

	UCK_HTBL_FOREACH(cfg->data->htbl, hti)
		free(uck_htbl_iter_data(hti));

	uck_htbl_clear(cfg->data->htbl);
}

static void
uck_cfg_remove(uck_cfg_t cfg, const char *key)
{
	void *ret;

	if (uck_htbl_find(cfg->data->htbl, key, strlen(key), &ret))
		free(ret);

	uck_htbl_delete(cfg->data->htbl, key, strlen(key));
}

static uck_bool_t
uck_cfg_savefd(const uck_cfg_t cfg, int fd, struct uck_cfg_errinfo *errinfo)
{
	uck_htbl_iter_t hti;
	char *val;
	char buf[1024], *buf2;
	int key_len;
	const char ch_tab = '\t', ch_nl = '\n';
	uck_bool_t ret;
	ssize_t r;

	INIT_CFG_ERRINFO(errinfo);

	ret = TRUE;
	UCK_HTBL_FOREACH(cfg->data->htbl, hti) {
		val = (char *)uck_htbl_iter_data(hti);

		key_len = 0;
		uck_htbl_iter_key(hti, NULL, &key_len);

		if (key_len < (int) sizeof(buf)) {
			if (!uck_htbl_iter_key(hti, buf, &key_len))
				goto fail;

			if ((r = uck_writen(fd, buf, key_len)) != key_len)
				goto fail;
		} else {
			/* large key value...just dynamically allocate. */
			buf2 = (char *)malloc(key_len);
			if (buf2 == NULL)
				goto fail;

			if (!uck_htbl_iter_key(hti, buf2, &key_len)) {
				free(buf2);
				goto fail;
			}

			if ((r = uck_writen(fd, buf2, key_len)) != key_len) {
				free(buf2);
				goto fail;
			}

			free(buf2);
		}

		if ((r = uck_writen(fd, &ch_tab, sizeof(ch_tab)))
		    != sizeof(ch_tab))
			goto fail;

		if ((r = uck_writen(fd, val, strlen(val))) != (ssize_t) strlen(val))
			goto fail;

		if ((r = uck_writen(fd, &ch_nl, sizeof(ch_nl)))
		    != sizeof(ch_nl))
			goto fail;
	}

	return TRUE;
fail:
	/* everything is internal */
	SET_CFG_ERRINFO_TYPE(errinfo, UCK_CFGERR_INTERNAL);

	return FALSE;
}

static uck_bool_t
uck_cfg_save(const uck_cfg_t cfg, const char *file,
    struct uck_cfg_errinfo *errinfo)
{
	int fd;
	uck_bool_t ret;

	INIT_CFG_ERRINFO(errinfo);

	fd = OPEN(file, O_WRONLY | O_CREAT | O_TRUNC);
	if (fd == -1) {
		if (errno == EACCES || errno == EPERM)
			SET_CFG_ERRINFO_TYPE(errinfo, UCK_CFGERR_PERM);
		else
			SET_CFG_ERRINFO_TYPE(errinfo, UCK_CFGERR_FILE);
		return FALSE;
	}

	ret = uck_cfg_savefd(cfg, fd, errinfo);

	close(fd);
	return ret;
}

static uck_bool_t
uck_cfg_loadfd(uck_cfg_t cfg, int fd, struct uck_cfg_errinfo *errinfo)
{
	char c;
	size_t len, cur_len;
	ssize_t r;
	int eof, cur_line;
	char *buf, *buf2, *last;
	char *key, *val;

	INIT_CFG_ERRINFO(errinfo);

	len = 4096;	/* max line length start */
	eof = 0;
	buf = (char *)malloc(len);
	if (buf == NULL) {
		SET_CFG_ERRINFO_TYPE(errinfo, UCK_CFGERR_INTERNAL);
		return FALSE;
	}
	cur_line = 0;

	while (!eof) {
		cur_line++;
		cur_len = 0;

		do {
			r = read(fd, &c, sizeof(c));
			if (r == -1) {
				free(buf);
				SET_CFG_ERRINFO_TYPE(errinfo,
				    UCK_CFGERR_INTERNAL);
				return FALSE;
			}
			if (r > 0) {
				if (cur_len >= len - 1) {
					/* resize */
					len += len / 2;
					buf2 = realloc(buf, len);
					if (buf2 == NULL) {
						free(buf);
						SET_CFG_ERRINFO_TYPE(errinfo,
						    UCK_CFGERR_INTERNAL);
						return FALSE;
					}

					buf = buf2;
				}

				buf[cur_len++] = c;
			}
		} while (r > 0 && c != '\n');

		if (r == 0)
			eof = 1;

		/* terminate */
		buf[cur_len] = '\0';

		/* trim leading and trailing whitespace */
		uck_strtrim(buf, CONFIG_FILE_DELIMS);

		/* check for comments or empty lines */
		if (strlen(buf) == 0 || buf[0] == '#')
			continue;

		last = buf;
		key = strtok_r(buf, CONFIG_FILE_DELIMS, &last);
		if (key != NULL)
			val = strtok_r(NULL, CONFIG_FILE_DELIMS, &last);
		else
			val = NULL;	/* satisfy gcc */

		if (key == NULL || val == NULL) {
#ifdef DEBUG
			fprintf(stderr, "ERROR: Config file on line %d: %s\n",
			    cur_line,
			    key == NULL ?
			    "No key argument" : "No value argument");
#endif
			SET_CFG_ERRINFO_TYPE(errinfo, UCK_CFGERR_PARSE);
			if (errinfo != NULL) {
				errinfo->err_loc = cur_line;
				if (key != NULL)
					errinfo->err_key = strdup(key);
			}
			free(buf);
			return FALSE;
		}

		cfg->set_str(cfg, key, val);
	}

	free(buf);

	return TRUE;
}

static uck_bool_t
uck_cfg_load(uck_cfg_t cfg, const char *file, struct uck_cfg_errinfo *errinfo)
{
	int fd;
	uck_bool_t ret;

	INIT_CFG_ERRINFO(errinfo);

	fd = OPEN(file, O_RDONLY);
	if (fd == -1) {
		if (errno == EACCES || errno == EPERM)
			SET_CFG_ERRINFO_TYPE(errinfo, UCK_CFGERR_PERM);
		else
			SET_CFG_ERRINFO_TYPE(errinfo, UCK_CFGERR_FILE);
		return FALSE;
	}

	ret = uck_cfg_loadfd(cfg, fd, errinfo);

	close(fd);

	return ret;
}

static int
uck_cfg_length(const uck_cfg_t cfg)
{

	return uck_htbl_length(cfg->data->htbl);
}

static uck_cfg_keys_t
uck_cfg_key_iter(uck_cfg_t cfg)
{
	uck_cfg_keys_t keyi;
	int key_len;

	keyi = (uck_cfg_keys_t)malloc(sizeof(*keyi));
	if (keyi == NULL)
		return NULL;

	keyi->cfg = cfg;
	keyi->pos = uck_htbl_iter_head(cfg->data->htbl);
	if (keyi->pos == NULL) {
		free(keyi);
		return NULL;
	}

	uck_htbl_iter_key(keyi->pos, NULL, &key_len);

	keyi->keystr = (char *)malloc(key_len + 1);
	if (keyi->keystr == NULL) {
		free(keyi);
		return NULL;
	}

	if (!uck_htbl_iter_key(keyi->pos, keyi->keystr, &key_len)) {
		free(keyi->keystr);
		free(keyi);
		return NULL;
	}

	/* terminate */
	keyi->keystr[key_len] = '\0';

	keyi->key = uck_cfg_key_key;
	keyi->next = uck_cfg_key_next;
	keyi->finish = uck_cfg_key_finish;

	return keyi;
}

static const char *
uck_cfg_key_key(const uck_cfg_keys_t key)
{

	return key->keystr;
}

static uck_cfg_keys_t
uck_cfg_key_next(uck_cfg_keys_t key)
{
	int key_len;

	free(key->keystr);

	key->pos = uck_htbl_iter_next(key->cfg->data->htbl, key->pos);
	if (key->pos == NULL) {
		free(key);
		return NULL;
	}

	uck_htbl_iter_key(key->pos, NULL, &key_len);

	key->keystr = (char *)malloc(key_len + 1);
	if (key->keystr == NULL) {
		free(key);
		return NULL;
	}

	if (!uck_htbl_iter_key(key->pos, key->keystr, &key_len)) {
		free(key->keystr);
		free(key);
		return NULL;
	}
	key->keystr[key_len] = '\0';

	return key;
}

static void
uck_cfg_key_finish(uck_cfg_keys_t key)
{

	free(key->keystr);
	free(key);
}

void
uck_cfg_errinfo_free(struct uck_cfg_errinfo *errinfo)
{

	if (errinfo->err_key != NULL)
		free(errinfo->err_key);
}
