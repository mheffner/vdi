/*
 * $Id: arch_ctypes.h 2223 2005-04-13 14:10:14Z jruscio $
 */
#ifndef ARCH_CTYPES_H
#define ARCH_CTYPES_H

#define UBYTE unsigned char      /*  8 bits            */
#define UWORD unsigned short     /* 16 bits            */
#define UINT  unsigned int       /* 32 bits            */
#define ULONG unsigned long      /* 64 bits void* size */

#define SBYTE signed char        /*  8 bits            */
#define SWORD signed short       /* 16 bits            */
#define SINT  signed int         /* 32 bits            */
#define SLONG signed long        /* 64 bits            */

/*
 * These macros allow us to create a mask of a certain size
 * that has only one bit set and all others clear. This is 
 * useful when we want to set a single bit in a byte/word/long
 * of a bitmap
 */
#define BYTE_MASK(i) (0x80 >> (i))
#define WORD_MASK(i) (0x8000 >> (i))
#define INT_MASK(i)  (0x80000000 >> (i))
#define LONG_MASK(i) (0x8000000000000000 >> (i))

#define WORD_BIT_LENGTH 16
#define INT_BIT_LENGTH  32
#define LONG_BIT_LENGTH 64 
#define LONG_BYTE_LENGTH 8

/* AMD64 system has 8 byte addresses */
#define ADDRESS_LENGTH 8
#define ADDR_SIZE_SHIFT 3
#define MACHINE_WORD_LENGTH 64

/* AMD64 currently has 4096 byte pages */
#define DV_PAGE_SIZE_SHIFT 12
#define DV_PAGE_SIZE (0x1 << DV_PAGE_SIZE_SHIFT)
#define DV_PAGE_MASK 0xFFF

/* AMD is a 64 bit system, 48 bits addressable,  256TB address space */
#define ADDRESS_SPACE_SIZE 0x00007FFFFFFFFFFF

#endif
