dnl UCK_MACRO_FDIO
dnl Test for which FDIO modules to compile.
dnl

AC_DEFUN([UCK_MACRO_FDIO],
[

	# Check for tou module
	AC_ARG_WITH(
		[mod_tou],
		AC_HELP_STRING(	[--with-mod_tou],
			[Compile with generic TCP/IP socket support]),
		USE_MODTOU=yes
		)
	AM_CONDITIONAL(WITH_MODTOU, test "$USE_MODTOU" = "yes")
	
	# Check for metamori module
	AC_ARG_WITH(
		[mod_metamori],
		AC_HELP_STRING(	[--with-mod_metamori],
			[Compile with complete file I/O support]),
		USE_MODMETAMORI=yes
		)
	AM_CONDITIONAL(WITH_MODMETAMORI, test "$USE_MODMETAMORI" = "yes")

	# Check for fileio module
	AC_ARG_WITH(
		[mod_fileio],
		AC_HELP_STRING(	[--with-mod_fileio],
			[Compile with simple file I/O support]),
		USE_MODFILEIO=yes
		)
	AM_CONDITIONAL(WITH_MODFILEIO, test "$USE_MODFILEIO" = "yes")
])
