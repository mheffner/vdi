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

lib_LTLIBRARIES = libvdi.la

libvdi_la_SOURCES =	\
	vdichkpt.c	\
	vdicoll.c	\
	vdicomm.c	\
	vdicq.c		\
	vdifc.c		\
	vdiinit.c	\
	vdilog.c	\
	vdimem.c	\
	vdimpmsg.c	\
	vdimsg.c	\
	vdipba.c	\
	vdismsg.c	\
	vdiutil.c	\
	vdivbuf.c	\
	$(LIBUCK)/src/hash_table.c	\
	$(LIBUCK)/src/inttree.c 	\
	$(LIBUCK)/src/rbtree.c		\
	$(LIBUCK)/src/uck_cfg.c		\
	$(LIBUCK)/src/uck_hashbin.c	\
	$(LIBUCK)/src/uck_ioutils.c	\
	$(LIBUCK)/src/uck_list_iter.c

if WITH_SMP
libvdi_la_SOURCES +=	vdismp.c
endif

if amd64
libvdi_la_SOURCES +=	vdimalloc_linux.c	\
			$(LIBUCK)/src/reclock.c
endif

libvdi_la_LIBADD = $(top_srcdir)/src/mpc/libmpc.la

EXTRA_DIST =		\
	vdicq.h		\
	vdifc.h		\
	vdilog.h	\
	vdimem.h	\
	vdimpmsg.h	\
	vdipba.h	\
	vdipriv.h	\
	vdismsg.h	\
	vdismsgpak.h	\
	vdiutil.h	\
	vdichkpt.h	\
	vdivbuf.h

# CFLAGS
#

AM_CFLAGS =				\
	@VAPI_CFLAGS@			\
	$(ARCH_CFLAGS)			\
	-I$(top_srcdir)/src/include	\
	-I$(top_srcdir)/src/mpc		\
	@DEBUG_CFLAGS@			\
	@CHKPT_CFLAGS@			\
	@MEMCACHE_CFLAGS@		\
	@SMP_CFLAGS@

MAINTAINERCLEANFILES = Makefile.in
