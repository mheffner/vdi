LIBUCK = $(top_srcdir)/src/uck

#
# Architecture specific CFLAGS
#
ARCH_CFLAGS = -I$(LIBUCK)/include/$(TARGET_ARCH) @TARGET_OS_FLAGS@

# All archs
#
ARCH_CFLAGS += -I$(LIBUCK)/include/noarch


# check for check framework
if HAVE_CHECK
TESTS = testmain
else
TESTS =
endif

check_PROGRAMS = $(TESTS)

testmain_SOURCES = main.c t_vbuf.c t_mpc.c
testmain_CFLAGS = 			\
	-DCHECK				\
	@CHECK_CFLAGS@			\
	$(ARCH_CFLAGS)			\
	-I$(top_srcdir)/src/vdi		\
	-I$(top_srcdir)/src/mpc		\
	@VAPI_CFLAGS@			\
	@DEBUG_CFLAGS@

testmain_LDADD = 			\
	$(top_srcdir)/src/vdi/libvdi.la \
	$(top_srcdir)/src/mpc/libmpc.la	\
	@VAPI_LDFLAGS@			\
	@CHECK_LIBS@

MAINTAINERCLEANFILES = Makefile.in
