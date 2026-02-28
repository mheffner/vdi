dnl UCK_MACRO_GCOV
dnl Check whether to use gcov
dnl
AC_DEFUN([UCK_MACRO_GCOV], [
	 AC_ARG_WITH([gcov],
		     AC_HELP_STRING([--with-gcov],
				    [Use gcov for coverage analysis]),
		     GCOV_CFLAGS="-ftest-coverage -fprofile-arcs")
	 AC_SUBST(GCOV_CFLAGS)
])
