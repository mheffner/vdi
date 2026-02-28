dnl UCK_MACRO_ARCH
dnl Test for the current architecture and set correct flags.
dnl

AC_DEFUN([UCK_MACRO_ARCH],
[
	case "$host" in
		i[[3456]]86-*-*)
			TARGET_ARCH=ia32
			;;
		powerpc64-*-*)
			TARGET_ARCH=amd64
			;;
		x86_64-*-*)
			TARGET_ARCH=amd64
			;;
		powerpc-*-*)
			TARGET_ARCH=ppc970
			;;
	esac

	AC_SUBST(TARGET_ARCH)

	AM_CONDITIONAL(ia32, test "$TARGET_ARCH" = "ia32")
	AM_CONDITIONAL(amd64, test "$TARGET_ARCH" = "amd64")
	AM_CONDITIONAL(ppc970, test "$TARGET_ARCH" = "ppc970")
])

dnl UCK_MACRO_OS
dnl Test for the host Operating System and set flags accordingly.
dnl
AC_DEFUN([UCK_MACRO_OS],
[

	case $host_os in
		darwin7.* )
			TARGET_OS=darwin
			TARGET_OS_FLAGS="$TARGET_OS_FLAGS -D_DARWIN -D_PANTHER"
			;;
		darwin8.* )
			TARGET_OS=darwin
			TARGET_OS_FLAGS="$TARGET_OS_FLAGS -D_DARWIN -D_TIGER"
			;;
		linux* )
			TARGET_OS=linux
			TARGET_OS_FLAGS="$TARGET_OS_FLAGS -D_LINUX"
			;;
	esac

	AC_SUBST(TARGET_OS)
	AC_SUBST(TARGET_OS_FLAGS)

	AM_CONDITIONAL(linux, test "$TARGET_OS" = "linux")
	AM_CONDITIONAL(darwin, test "$TARGET_OS" = "darwin")
])
