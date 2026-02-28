dnl UCK_MACRO_VAPI
dnl Grab root to VAPI program files.
dnl

AC_DEFUN([UCK_MACRO_VAPI],
[
	SAVE_CPPFLAGS="$CPPFLAGS"

	AC_ARG_WITH(
		[vapi],
		AC_HELP_STRING( [--with-vapi=dir],
			[Set directory root for locating VAPI program files]),

		[		
		DIR="$withval"
		CPPFLAGS="$CPPFLAGS -I$DIR/include"

		dnl Look for the VAPI header file
		AC_CHECK_HEADER(
			[vapi.h],
			VAPI_DIR="$DIR",
			VAPI_DIR=""
			)
		],

		[
		dnl No directory specified, check /usr/mellanox
		DIR="/usr/mellanox"
		CPPFLAGS="$CPPFLAGS -I$DIR/include"
		AC_CHECK_HEADER(
			[vapi.h],
			VAPI_DIR="$DIR",
			[
			dnl Not there,
			dnl check /usr/mellanox/driver/infinihost/include
			DIR="/usr/mellanox/driver/infinihost"
			CPPFLAGS="$CPPFLAGS -I$DIR/include"
			AC_CHECK_HEADER(
				[vapi_common.h],
				VAPI_DIR="$DIR",
				VAPI_DIR=""
				)
			])
		])
		
	CPPFLAGS="$SAVE_CPPFLAGS"

	if test "$VAPI_DIR" = ""; then
		AC_MSG_ERROR([Can not find installation of VAPI program files.])
	else
		VAPI_CFLAGS="-I$VAPI_DIR/include"
		VAPI_LDFLAGS="-L$VAPI_DIR/lib -lmtl_common -lvapi -lmpga -lpthread"
	fi

	AC_SUBST(VAPI_CFLAGS)
	AC_SUBST(VAPI_LDFLAGS)
])
