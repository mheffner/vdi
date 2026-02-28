dnl UCK_MACRO_DEBUUG
dnl Setup debug and profile flags.
dnl

AC_DEFUN([UCK_MACRO_DEBUG],
[
	AM_CONDITIONAL(DEBUG, test "$enable_debug" = "yes")

	if test "$enable_debug" = "yes"; then
		DEBUG_WARNFLAGS="-W -Wall -Wstrict-prototypes -Wmissing-prototypes -Wpointer-arith -Wsign-compare"

		DEBUG_LEVEL="-DDEBUG=1"
		DEBUG_CFLAGS="-g3 -ggdb -fno-inline $DEBUG_WARNFLAGS $DEBUG_LEVEL"
	else
		DEBUG_CFLAGS="-DNDEBUG"
	fi

	AC_ARG_WITH(
		[profile],
		AC_HELP_STRING(	[--with-profile],
			[Compile with library level profiling support]),
		DEBUG_CFLAGS="$DEBUG_CFLAGS -DWITH_PROFILE"
		)

	AC_ARG_WITH(
		[verbose],
		AC_HELP_STRING(	[--with-verbose],
			[Enable more verbose logging]),
		DEBUG_CFLAGS="$DEBUG_CFLAGS -DVERBOSE"
		)

	AC_ARG_WITH(
		[static_assert],
		AC_HELP_STRING(	[--with-static_assert],
			[Compile with assert that doesn't use dynamic memory]),
		DEBUG_CFLAGS="$DEBUG_CFLAGS -DSTATIC_ASSERT"
		)

	AC_SUBST(DEBUG_CFLAGS)
])
