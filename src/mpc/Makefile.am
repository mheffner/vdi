LIBUCK = $(top_srcdir)/src/uck

# All archs
#
ARCH_CFLAGS = -I$(LIBUCK)/include/noarch

#
# Architecture specific CFLAGS
#
ARCH_CFLAGS += -I$(LIBUCK)/include/$(TARGET_ARCH) @TARGET_OS_FLAGS@

# Various high performance optimizations
#
if WITH_HIGHPERF
ARCH_CFLAGS += -O3 -falign-loops=32 -floop-optimize

# ppc flags
#
if ppc970
ARCH_CFLAGS += -mpowerpc64 -mtune=G5
endif

endif	# WITH_HIGHPERF


# Targets
#

noinst_LTLIBRARIES = libmpc.la

libmpc_la_SOURCES =	\
	mpc.c		\
	$(LIBUCK)/src/uck_sck_utils.c

EXTRA_DIST =		\
	mpc.h

# CFLAGS
#

AM_CFLAGS =				\
	$(ARCH_CFLAGS)			\
	@DEBUG_CFLAGS@

MAINTAINERCLEANFILES = Makefile.in
