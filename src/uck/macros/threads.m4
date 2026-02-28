dnl UCK_MACRO_ENABLE_THREADS
dnl Enable thread support.
dnl
AC_DEFUN([UCK_MACRO_ENABLE_THREADS],
[

	THREADS_CFLAGS="-DWITH_THREADS"

	if test "$DEJAVU"; then
		THREADS_CFLAGS="$THREADS_CFLAGS -DUSE_MALLOC_LOCK"
		USE_THREADS=yes
	fi

	AC_SUBST(THREADS_CFLAGS)
])


dnl UCK_MACRO_THREADS
dnl Check for threads supports.
dnl

AC_DEFUN([UCK_MACRO_THREADS],
[
	AC_ARG_WITH(
		[threads],
		AC_HELP_STRING( [--with-threads],
			[Compile with locking support required for threads]),
		UCK_MACRO_ENABLE_THREADS()
		)

	AM_CONDITIONAL(HAVE_THREADS, test "$USE_THREADS" = "yes")
])
