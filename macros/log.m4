dnl UCK_MACRO_LOGFILE
dnl Check whether to chuck logs to a file rather than stdio
dnl
AC_DEFUN([UCK_MACRO_LOGFILE],
[
	AC_ARG_WITH(
		[log_file],
		AC_HELP_STRING(	[--with-log_file],
			[Write all logging information to per-process files]),
		LOG_CFLAGS="-DLOG_FILE"
		)

	AC_SUBST(LOG_CFLAGS)
])
