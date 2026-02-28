/*
 * $Id: ctypes.h 3465 2005-06-17 00:22:09Z jruscio $
 */
#ifndef __CTYPES_H__
#define __CTYPES_H__

#include <arch_ctypes.h>
#include <stdint.h>
#include <sys/cdefs.h>

/* Declare big-word types. These should be the maximum natural word size
 * for an architecture.
 */
typedef long		bword_t;
typedef unsigned long	buword_t;

/* Boolean type.
 *
 * While we should probably make this an unsigned char so that it is
 * as small as possible, common practice typically uses an integer for
 * boolean return types. Therefore, use an integer here to remain
 * compatible for casting purposes.
 */
typedef int		uck_bool_t;

/* All collections should be standardizd to use the less-than 
 * style comparator which can be used in ordering
 */
typedef int (uck_comp_lt_t) (void*, void*);

#ifndef TRUE
#define TRUE		1
#define FALSE		(!TRUE)
#endif

/*
 * To mark a function parameter as unused, suffix the parameter with
 * the keyword " __argunused". For example if the argument "bar" was
 * unused in the following function, it should be defined as such:
 *
 *		int foo(char *bar __argunused) {
 *			...
 *		}
 *
 * Do not use __argunused in prototypes.
 */

#ifdef __argunused
#undef __argunused
#endif

#ifdef __GNUC__
#define	__argunused		__attribute__ ((unused))
#define	__attr_unused		__attribute__ ((unused))
#else
#define	__argunused
#define	__attr_unused
#endif

/* Some other attribute defines. */
#ifdef __GNUC__
#define	__attr_noreturn		__attribute__ ((noreturn))
#define __attr_printf(a, b)	__attribute__ ((format (printf, a, b)))
#else
#define	__attr_noreturn
#define __attr_printf(a, b)
#endif

/*
 * Macro for defining an empty macro. ;-)
 *
 * If there is a macro that should be conditionally "compiled out" of
 * the object according to some preprocessor flag, then it should be
 * defined to "EMPTY_MACRO" rather than "(void)0" or as simply
 * nothing. For example, the following case demonstrates its use:
 *
 *	#ifdef DEBUG
 *	   #define DEBUG_PRINT(a, args...)	printf(a , #args)
 *	#else
 *	   #define DEBUG_PRINT(a, args...)	EMPTY_MACRO
 *	#endif
 *
 * This will prevent warnings about "empty if-statement" when it is
 * defined to nothing or "void statement" warnings when defined to
 * "(void)0".
 */
#ifdef EMPTY_MACRO
#undef EMPTY_MACRO
#endif
#define	EMPTY_MACRO	do{}while(0)

/*
 * RCS ID macros.
 *
 * The proper way to insert the RCS ID into a source file is to put
 * the following two lines immediately following the copyright:
 *
 *	#include <ctypes.h>
 *	__RCSID("#Id#")
 *
 *	(change the #'s around "Id" to $'s.)
 *
 * This will insert the Id string prefixed with "CDCID: " into the
 * .ident section of the assembly file which is put into the .comment
 * section of the ELF object or executable file. If the enviornment
 * does not support ELF, then it is simply a static string
 * variable. To grab the ID's from a binary use:
 *
 *	strings -a <file> | grep ^CDCID | sort | uniq
 *
 * When the RCS IDs are put into the .comment section it is very easy
 * to strip them from the resulting binary.
 */

#ifdef __RCSID
#undef __RCSID
#endif

#define	__CONCAT1_(a, b)	a ## b
#define	__CONCAT_(a, b)	__CONCAT1_(a, b)

#ifdef __IDSTRING
#undef __IDSTRING
#endif

#if defined(__GNUC__) && defined(__ELF__)
#define	__IDSTRING(name,string) __asm__(".ident\t\"" string "\"")
#else
#define	__IDSTRING(name,string) static const char name[] __argunused = string
#endif

#define	__RCSID(string)							\
	__IDSTRING(__CONCAT_(__rcsid_,__LINE__), "CDCID: " string)

/*
 * Min and max macros and inline functions.
 *
 * NOTE: The macro versions will perform double evaluation of the expressions.
 */
#ifdef MIN
 #undef MIN
 #undef MAX
#endif

#define MIN(a, b)	((a) < (b) ? (a) : (b))
#define MAX(a, b)	((a) > (b) ? (a) : (b))

static inline int
uck_max(int a, int b) { return a > b ? a : b; }

static inline int
uck_min(int a, int b) { return a < b ? a : b; }


#endif /* !__CTYPES_H__ */
