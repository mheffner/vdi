SUBDIRS= mvarun

bin_PROGRAMS = vdirun testvdi

vdirun_SOURCES = \
	vdirun.c

testvdi_SOURCES = \
	testvdi.c

testvdi_LDADD = \
	../vdi/libvdi.la \
	@VAPI_LDFLAGS@

testvdi_CFLAGS = \
	-I$(top_srcdir)/src/include
