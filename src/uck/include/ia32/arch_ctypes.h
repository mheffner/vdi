/*
 * $Id: arch_ctypes.h 1151 2005-02-03 22:40:46Z njones $
 */
#ifndef ARCH_CTYPES_H
#define ARCH_CTYPES_H

#define UBYTE unsigned char      /* 8 bits */
#define UWORD unsigned short     /* 16 bits */
#define ULONG unsigned int       /* 32 bits also the size of a void*  */

#define SBYTE signed char        /* 8 bits  */
#define SWORD signed short       /* 16 bits */
#define SLONG signed int         /* 32 bits */

/*
 * These macros allow us to create a mask of a certain size
 * that has only one bit set and all others clear. This is 
 * useful when we want to set a single bit in a byte/word/long
 * of a bitmap
 */
#define BYTE_MASK(i) (0x80 >> (i))
#define WORD_MASK(i) (0x8000 >> (i))
#define INT_MASK(i)  (0x80000000 >> (i))
#define LONG_MASK(i) (0x80000000 >> (i))

#define WORD_BIT_LENGTH 16
#define INT_BIT_LENGTH 32
#define LONG_BIT_LENGTH 32
#define LONG_BYTE_LENGTH 4


/* i386 system has 4 byte addresses */
#define ADDRESS_LENGTH 4
#define ADDR_SIZE_SHIFT 2
#define MACHINE_WORD_LENGTH 32

/* i386 currently has 4096 byte pages */
#define PAGE_SIZE_SHIFT 12
#define PAGE_MASK 0xFFF

/* i386 is a 32 bit system, 4GB address space */
#define ADDRESS_SPACE_SIZE 0xFFFFFFFF

#endif
