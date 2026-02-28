/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: uck_cfg.h 3705 2005-07-06 21:21:17Z mheffner $
 */

#ifndef __UCK_CFG_H__
#define __UCK_CFG_H__

#include <ctypes.h>
#include <hash_table.h>

typedef struct uck_cfg		*uck_cfg_t;
typedef struct uck_cfg_data	*uck_cfg_data_t;
typedef	struct uck_cfg_keys	*uck_cfg_keys_t;
typedef uck_htbl_iter_t		 uck_cfg_key_pos_t;

struct uck_cfg_errinfo {
	enum {
		UCK_CFGERR_PERM,	/* No permissions to open/create file.*/
		UCK_CFGERR_FILE,	/* Other file errors (no file, etc). */
		UCK_CFGERR_PARSE,	/* Parse error reading file. */
		UCK_CFGERR_INTERNAL,	/* Internal error -- all others. */
	}	 err_type;

	/* These are only valid when err_type == UCK_CFGERR_PARSE. */
	int	 err_loc;
	char	*err_key;
};

/* Deallocate the fields of a uck_cfg_errinfo after a uck_cfg call.
 * NOTE: Really only needed after a FAILED call, but doesn't hurt either way.
 */
void	uck_cfg_errinfo_free(struct uck_cfg_errinfo *errinfo);

struct uck_cfg {
	/*
	 * Set value of key.
	 */
	void	(*set_long)(uck_cfg_t cfg, const char *key, long val);
	void	(*set_int)(uck_cfg_t cfg, const char *key, int val);
	void	(*set_str)(uck_cfg_t cfg, const char *key, const char *val);
	void	(*set_bool)(uck_cfg_t cfg, const char *key, uck_bool_t val);
#define UCK_CFG_SET_ADT(cfg, key, data, tostr)		\
	(cfg)->set_str(cfg, key, tostr(data))

	/*
	 * Retrieve value of key. Returns whether key is valid, if so sets
	 * val. If not, sets valto NULL.
	 */
	uck_bool_t	(*get_long)(const uck_cfg_t cfg, const char *key,
			    long *val);
	uck_bool_t	(*get_int)(const uck_cfg_t cfg, const char *key,
			    int *val);
	uck_bool_t	(*get_str)(const uck_cfg_t cfg, const char *key,
			    char **val);
	uck_bool_t	(*get_bool)(const uck_cfg_t cfg, const char *key,
			    uck_bool_t *val);
#define UCK_CFG_GET_ADT(cfg, key, data, fromstr)	\
{							\
	char *_str;					\
	uck_bool_t _ret;				\
							\
	if ((_ret = (cfg)->get_str(cfg, key, &_str)))	\
		data = fromstr(_str);			\
	_ret;						\
}

	uck_bool_t	(*exists)(const uck_cfg_t cfg, const char *key);

	void		(*clear)(uck_cfg_t cfg);
	void		(*remove)(uck_cfg_t cfg, const char *key);

	uck_bool_t	(*save)(const uck_cfg_t cfg, const char *file,
			    struct uck_cfg_errinfo *errinfo);
	uck_bool_t	(*savefd)(const uck_cfg_t cfg, int fd,
			    struct uck_cfg_errinfo *errinfo);

	uck_bool_t	(*load)(uck_cfg_t cfg, const char *file,
			    struct uck_cfg_errinfo *errinfo);
	uck_bool_t	(*loadfd)(uck_cfg_t cfg, int fd,
			    struct uck_cfg_errinfo *errinfo);

	int		(*length)(const uck_cfg_t cfg);

	uck_cfg_keys_t	(*key_iter)(uck_cfg_t cfg);

	uck_cfg_data_t	data;
};

struct uck_cfg_keys {
	uck_cfg_t		 cfg;

	uck_cfg_key_pos_t	 pos;
	char			*keystr;

	const char		*(*key)(const uck_cfg_keys_t key);
	uck_cfg_keys_t	 	 (*next)(uck_cfg_keys_t key);

	void		 	 (*finish)(uck_cfg_keys_t key);
};

uck_cfg_t	 uck_cfg_create(int maxsize);
void		 uck_cfg_destroy(uck_cfg_t cfg);

#endif /* !__UCK_CFG_H__ */
