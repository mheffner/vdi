/******************************************************************************
 * File Name: uck_mysql_utils.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   3/23/2005
 * Modified:  $Id: uck_mysql_utils.c 4087 2005-08-02 20:34:51Z njones $
 * 
 * Description: For a detailed module description refer to uck_mysql_utils.h
 * 
 ******************************************************************************
 */
#include <my_global.h>
#include <my_sys.h>
#include <mysql.h>
#include <my_getopt.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctypes.h>

#include <logger.h>

__RCSID("$Id: uck_mysql_utils.c 4087 2005-08-02 20:34:51Z njones $");

#include <uck_mysql_utils.h>

/* 
 * Options defaults
 */
/* server host (default=localhost) */
static char *uck_mysql_host_name = NULL;

/* username (default=login name) */
static char *uck_mysql_user_name = NULL;

/* password (default=none) */
static char *uck_mysql_password = NULL;

/* port number (use built-in value) */
static uint16_t uck_mysql_port_num = 0;

/* socket name (use built-in value) */
static char *uck_mysql_socket_name = NULL;

/* database name (default=none) */
static char *uck_mysql_db_name = NULL;

/* connection flags (none) */
static unsigned int uck_mysql_flags = 0;

/* option information structures */
static struct my_option uck_mysql_opts[] =
{
	{"help", '?', "Display this help and exit",
	NULL, NULL, NULL,
	GET_NO_ARG, NO_ARG, 0, 0, 0, 0, 0, 0},
	{"host", 'h', "Host to connect to",
	(gptr *) &uck_mysql_host_name, NULL, NULL,
	GET_STR_ALLOC, REQUIRED_ARG, 0, 0, 0, 0, 0, 0},
	{"password", 'p', "Password",
	(gptr *) &uck_mysql_password, NULL, NULL,
	GET_STR_ALLOC, OPT_ARG, 0, 0, 0, 0, 0, 0},
	{"port", 'P', "Port number",
	(gptr *) &uck_mysql_port_num, NULL, NULL,
	GET_UINT, REQUIRED_ARG, 0, 0, 0, 0, 0, 0},
	{"socket", 'S', "Socket path",
	(gptr *) &uck_mysql_socket_name, NULL, NULL,
	GET_STR_ALLOC, REQUIRED_ARG, 0, 0, 0, 0, 0, 0},
	{"user", 'u', "User name",
	(gptr *) &uck_mysql_user_name, NULL, NULL,
	GET_STR_ALLOC, REQUIRED_ARG, 0, 0, 0, 0, 0, 0},
	{ NULL, 0, NULL, NULL, NULL, NULL, GET_NO_ARG, NO_ARG, 0, 0, 0, 0, 0, 0}
};

static int uck_mysql_ask_password;

/******************************************************************************
 * Name: Error reporting routines
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 3/23/2005
 * Description:
 *
 ******************************************************************************
 */
void
uck_mysql_error(MYSQL *conn, char *message)
{
	fprintf(stderr, "%s\n", message);

	if(NULL != conn){
#if MYSQL_VERSION_ID >= 40101
		fprintf(stderr, "Error %u (%s): %s\n", mysql_errno(conn),
				mysql_sqlstate(conn), mysql_error(conn));
#else
		fprintf(stderr, "Error %u: %s\n", mysql_errno(conn),
				mysql_error(conn));
#endif
	}
}

/******************************************************************************
 * Name: MYSQL Initialization routines
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 3/23/2005
 ******************************************************************************
 */
static MYSQL *
uck_mysql_init(MYSQL *mysql)
{
	/* pointer to connection handler */
	MYSQL *c;

	c = mysql_init(mysql);

	if(NULL == c)
		uck_mysql_error(NULL, "mysql_init() failed (probably out of "
				"memory\n");

	return c;
}

MYSQL *
uck_mysql_real_connect(MYSQL *mysql, const char *host, const char *user,
		const char *passwd, const char *db, unsigned int port,
		const char *unix_socket, unsigned long client_flag)
{
#ifdef DEJAVU
	lprintf(LCOMM, "Attempting to connect %s:%s to %s on %s : %ld "
			"sck %s flag %lu\n", user, passwd, db, host, port,
			unix_socket, client_flag);
#endif

	if(NULL == mysql_real_connect(mysql, host, user, passwd, db, port,
				unix_socket, client_flag)){
		uck_mysql_error(mysql, "mysql_real_connect() failed\n");
		mysql_close(mysql);
		return NULL;
	} else {
		return mysql;
	}
}

MYSQL *
uck_mysql_connect(void)
{
	MYSQL * mysql;

	if(NULL == (mysql = uck_mysql_init(NULL)))
		exit(1);

	if(NULL == uck_mysql_real_connect(mysql, uck_mysql_host_name, uck_mysql_user_name,
				uck_mysql_password, uck_mysql_db_name, uck_mysql_port_num,
				uck_mysql_socket_name, uck_mysql_flags))
		exit(1);

	return mysql;
}

/******************************************************************************
 * Name: MYSQL Query routines
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 3/24/2005
 ******************************************************************************
 */
int
uck_mysql_query(MYSQL *mysql, const char *query)
{
	if(mysql_query(mysql, query)){
		uck_mysql_error(mysql, "mysql_query() failed\n");
		return -1;
	}

	return (mysql_affected_rows(mysql));
}

MYSQL_RES *
uck_mysql_store_result(MYSQL *mysql)
{
	MYSQL_RES *res;

	if(NULL == (res = mysql_store_result(mysql))){
		uck_mysql_error(mysql, "mysql_store_result() failed\n");
		return NULL;
	}

	return res;
}

/******************************************************************************
 * Name: MYSQL result set display routines
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 3/25/2005
 ******************************************************************************
 */

static void
uck_mysql_print_dashes(MYSQL_RES *res)
{
	MYSQL_FIELD *field;
	unsigned int i, j;

	mysql_field_seek(res, 0);
	fputc('+', stdout);

	for(i = 0; i < mysql_num_fields(res); i++){
		field = mysql_fetch_field(res);
		for(j = 0; j < field->max_length + 2; j++)
			fputc('-', stdout);
		fputc('+', stdout);
	}
	fputc('\n', stdout);
}

static void
uck_mysql_print_header(MYSQL_RES *res)
{
	MYSQL_FIELD *field;
	unsigned int i;

	/* top border */
	uck_mysql_print_dashes(res);

	/* column titles */
	fputc('|', stdout);
	mysql_field_seek(res, 0);
	for(i = 0; i< mysql_num_fields(res); i++){
		field = mysql_fetch_field(res);
		printf(" %-*s |", (int) field->max_length, field->name);
	}
	fputc('\n', stdout);

	/* bottom border */
	uck_mysql_print_dashes(res);
}

static void
uck_mysql_result_set_width(MYSQL_RES *res)
{
	MYSQL_FIELD *field;
	unsigned long col_len;
	unsigned int i;

	/* set the column display widths */
	mysql_field_seek(res, 0);
	for(i=0;i<mysql_num_fields(res);i++){

		/* determine the max_len */
		field = mysql_fetch_field(res);
		col_len = strlen(field->name);

		if(col_len < field->max_length)
			col_len = field->max_length;

		/* strlen("NULL") == 4 */
		if(col_len < 4 && !IS_NOT_NULL(field->flags))
			col_len = 4;

		/* reset the max length */
		field->max_length = col_len;
	}
}

void
uck_mysql_print_result(MYSQL *mysql, MYSQL_RES *res)
{
	MYSQL_ROW row;
	MYSQL_FIELD *field;
	unsigned int i;


	/* align it */
	uck_mysql_result_set_width(res);

	/* table header */
	uck_mysql_print_header(res);

	while(NULL != (row = mysql_fetch_row(res))){

		mysql_field_seek(res, 0);
		fputc('|', stdout);

		for(i = 0; i < mysql_num_fields(res); i++){
			field = mysql_fetch_field(res);

			if(NULL == row[i])
				printf(" %-*s |", (int) field->max_length,
						"NULL");
			else if(IS_NUM(field->type))
				printf(" %*s |", (int) field->max_length,
						row[i]);
			else
				printf(" %-*s |", (int) field->max_length,
						row[i]);
		}
		fputc('\n', stdout);
	}

	uck_mysql_print_dashes(res);

	if(mysql_errno(mysql))
		uck_mysql_error(mysql, "mysql_fetch_row() failed");
	else
		printf("%lu rows returned\n\n",
				(unsigned long) mysql_num_rows(res));
}

/******************************************************************************
 * Name: MYSQL option handling routines
 * Author:  Joseph Ruscio <jruscio@californiadigital.com>
 * Created: 3/25/2005
 ******************************************************************************
 */


static my_bool
uck_mysql_get_one_option (int optid, const struct my_option *opt,
		char *argument)
{
	switch (optid) {
		/* print help message */
		case '?':
			my_print_help (uck_mysql_opts);
			exit (0);

		/* password */
		case 'p':
			/* no value given; solicit it later */
			if (!argument)
				uck_mysql_ask_password = 1;
			/* copy password, wipe out original */
			else{
				uck_mysql_password = strdup (argument);
				if (uck_mysql_password == NULL) {
					uck_mysql_error (NULL, "could not allocate"
							" password buffer");
					exit (1);
				}
				while (*argument)
					*argument++ = 'x';
				uck_mysql_ask_password = 0;
			}
			break;
	}

	return (0);
}

void
uck_mysql_getopts(int *argc, char ***argv)
{
	int opt_err;

	if ((opt_err = handle_options (argc, argv, uck_mysql_opts,
					uck_mysql_get_one_option)))
		exit (opt_err);

	/* solicit password if necessary */
	if (uck_mysql_ask_password)
		uck_mysql_password = get_tty_password (NULL);

	/* get database name if present on command line */
	if (*argc > 0) {
		uck_mysql_db_name = (*argv)[0];
		--(*argc); ++(*argv);
	}
}
