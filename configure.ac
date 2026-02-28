#                                               -*- Autoconf -*-
# Process this file with autoconf to produce a configure script.

AC_PREREQ(2.59)
AC_INIT(vdi, 0.2-devel, mheffner@californiadigital.com)

dnl AC_CONFIG_AUX_DIR MUST come before AM_INIT_AUTOMAKE or AM_MAINTAINER_MODE
AC_CONFIG_AUX_DIR(config)
AC_CONFIG_SRCDIR([src/vdi/vdimsg.c])
AC_CONFIG_HEADERS([src/include/config.h])
AC_CANONICAL_SYSTEM

AM_INIT_AUTOMAKE(AC_PACKAGE_NAME, AC_PACKAGE_VERSION)
AM_MAINTAINER_MODE

# Checks for programs.
AC_PROG_CC
AC_PROG_INSTALL
AC_PROG_LIBTOOL

# Checks for header files.
AC_HEADER_STDC
AC_HEADER_STDBOOL
AC_CHECK_HEADERS([fcntl.h netinet/in.h stddef.h stdlib.h string.h sys/param.h unistd.h])

# Checks for typedefs, structures, and compiler characteristics.
AC_C_CONST
AC_C_INLINE
AC_C_VOLATILE
AC_TYPE_SIZE_T
AC_CHECK_TYPES([ptrdiff_t])

# Checks for library functions.
AC_FUNC_MMAP
AC_CHECK_FUNCS([gethostname getpagesize memset munmap mprotect])

# Block any pre-defined CFLAGS
CFLAGS=""

# Check for Check ;-)
UCK_MACRO_CHECK(0.9.1, [have_check="yes"],
	AC_MSG_WARN([Check not found; cannot run unit tests!])
  	[have_check="no"])
AM_CONDITIONAL(HAVE_CHECK, test "$have_check" = "yes")

# Check for debug support
UCK_MACRO_DEBUG()

# Check for high optimization build
AC_ARG_WITH(
	[highperf],
	AC_HELP_STRING(	[--with-highperf],
			[Compile with high performance optimization]),
	[with_highperf="yes"]
	)
AM_CONDITIONAL(WITH_HIGHPERF, test "$with_highperf" = "yes")

# Check for checkpoint
AC_ARG_WITH(
	[checkpoint],
	AC_HELP_STRING(	[--with-checkpoint],
			[Compile with checkpointing support]),
	CHKPT_CFLAGS="-DWITH_CHKPT"
	)
AC_SUBST(CHKPT_CFLAGS)

# Check for memory registration caching
AC_ARG_WITH(
	[memcache],
	AC_HELP_STRING(	[--with-memcache],
			[Compile with memory registration caching]),
	MEMCACHE_CFLAGS="-DWITH_MEMCACHE"
	[with_memcache="yes"]
	)
AC_SUBST(MEMCACHE_CFLAGS)
AM_CONDITIONAL(WITH_MEMCACHE, test "$with_memcache" = "yes")

# Check for SMP support
AC_ARG_WITH(
	[smp],
	AC_HELP_STRING(	[--with-smp=module],
			[Compile with SMP support (module=dummy)]),
	if test "$withval" != "dummy"; then
		AC_MSG_ERROR("Invalid SMP module specified")
	else
		SMP_CFLAGS="-DWITH_SMP -DWITH_SMP_MOD_DUMMY"
		[with_smp="yes"]
	fi
	)
AC_SUBST(SMP_CFLAGS)
AM_CONDITIONAL(WITH_SMP, test "$with_smp" = "yes")


# Look for VAPI
UCK_MACRO_VAPI()

# Check the current target architecture
UCK_MACRO_ARCH()

# Check OS
UCK_MACRO_OS()

AC_CONFIG_FILES([Makefile
                 src/Makefile
		 src/include/Makefile
		 src/vdi/Makefile
		 src/mpc/Makefile
		 src/utils/Makefile
		 src/utils/mvarun/Makefile
		 src/test/Makefile
		 src/uck/Makefile
		 src/uck/test/Makefile
		])
AC_OUTPUT
