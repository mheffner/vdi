LIBUCK = $(top_srcdir)/src/uck

# All archs
#
ARCH_CFLAGS = -I$(LIBUCK)/include/noarch

#
# Architecture specific CFLAGS
#
ARCH_CFLAGS += -I$(LIBUCK)/include/$(TARGET_ARCH) @TARGET_OS_FLAGS@


bin_PROGRAMS = mvarun

mvarun_SOURCES = 			\
	mvarun.c			\
	$(LIBUCK)/src/uck_ioutils.c

mvarun_CFLAGS = 			\
	$(ARCH_CFLAGS)			\
	@DEBUG_CFLAGS@
