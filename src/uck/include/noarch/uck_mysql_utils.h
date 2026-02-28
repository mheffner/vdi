
/******************************************************************************
 * File Name: uck_mysql_utils.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   3/23/2005
 *
 * Description: 
 *
 ******************************************************************************
 */
#ifndef UCK_MYSQL_UTILS_H
#define UCK_MYSQL_UTILS_H
#include <mysql.h>

MYSQL *uck_mysql_connect(void);

MYSQL *uck_mysql_real_connect(MYSQL *mysql, const char *host,
			      const char *user, const char *passwd,
			      const char *db, unsigned int port,
			      const char *unix_socket,
			      unsigned long client_flag);

int uck_mysql_query(MYSQL *mysql, const char *query);

MYSQL_RES *uck_mysql_store_result(MYSQL *mysql);
void uck_mysql_print_result(MYSQL *mysql, MYSQL_RES *res);

void uck_mysql_getopts(int *, char***);

void uck_mysql_error(MYSQL *conn, char *message);


#endif /* UCK_MYSQL_UTILS_H */
