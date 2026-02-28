#
# $Id: Makefile.am 4215 2005-08-09 21:29:51Z jbernard $
#

#Set the package defined preprocessor flags
AM_CPPFLAGS = -D_GNU_SOURCE -I../include/noarch -Wall

#Add the architecture specific include directory to AM_CPPFLAGS
AM_CPPFLAGS += -I../include/$(TARGET_ARCH)

if amd64 
AM_CPPFLAGS += -m64
endif

AM_CFLAGS = @DEBUG_CFLAGS@

#the unit testing stuff
if HAVE_CHECK
TESTS = check_uck
else
TESTS = 
endif

check_PROGRAMS = $(TESTS) 
check_uck_SOURCES =		\
	check_uck.c		\
	pq_check.c		\
	timer_check.c		\
	circular_buffer_check.c	\
	stack_check.c		\
	int_data.c		\
	interval_data.c		\
	bst_check.c		\
	iovec_buffer_check.c	\
	rbtree_check.c		\
	ll_check.c		\
	hashtable_check.c	\
	hashbin_check.c		\
	reclock_check.c		\
	uck_str_check.c		\
	uck_range_check.c	\
	thrpool_check.c		\
	cfg_check.c

check_uck_CFLAGS =		\
	-DCHECK			\
	$(AM_CFLAGS)		\
	@CHECK_CFLAGS@		\
	-DTARGET_@TARGET_ARCH@

check_uck_LDADD =		\
	@CHECK_LIBS@		\
	uck_timer.o		\
	circular_buffer.o	\
	logger.o		\
	file_io.o		\
	iovec_buffer.o		\
	heap.o			\
	binary_tree.o		\
	uck_list_iter.o		\
	rbtree.o		\
	inttree.o		\
	hash_table.o		\
	uck_hashbin.o		\
	reclock.o		\
	uck_cfg.o		\
	uck_ioutils.o		\
	uck_range.o		\
	uck_str.o		\
	uck_thrpool.o		\
	uck_sck_utils.o		\
	-lm			\
	-lpthread

%.o : ../src/%.c 
	        $(COMPILE) -DCHECK -c $^ 

MAINTAINERCLEANFILES = Makefile.in
