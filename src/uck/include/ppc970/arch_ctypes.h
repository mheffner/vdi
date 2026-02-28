/*
 * $Id: arch_ctypes.h 2355 2005-04-20 14:46:00Z mheffner $
 */
#ifndef ARCH_CTYPES_H
#define ARCH_CTYPES_H

/*
 * These macros allow us to create a mask of a certain size
 * that has only one bit set and all others clear. This is 
 * useful when we want to set a single bit in a byte/word/long
 * of a bitmap
 */
#define WORD_BIT_LENGTH 16
#define INT_BIT_LENGTH  32

#define BYTE_MASK(i) (0x80 >> (i))
#define WORD_MASK(i) (0x8000 >> (i))
#define INT_MASK(i)  (0x80000000 >> (i))

#if defined(_DARWIN) && defined(_TIGER)
/* Tiger system has 8 byte addresses */
#define LONG_MASK(i) (0x8000000000000000 >> (i))
#define LONG_BIT_LENGTH 64 
#define LONG_BYTE_LENGTH 8
#define ADDRESS_LENGTH 8
#define ADDR_SIZE_SHIFT 3
#define MACHINE_WORD_LENGTH 64
/* XXX: Is this right? 48 bits addressable,  256TB address space */
#define ADDRESS_SPACE_SIZE 0x00007FFFFFFFFFFF
#endif

#if defined(_DARWIN) && defined(_PANTHER)
/* Panther has 4 byte addresses */
#define LONG_MASK(i) (0x80000000 >> (i))
#define LONG_BIT_LENGTH 32
#define LONG_BYTE_LENGTH 4
#define ADDRESS_LENGTH 4
#define ADDR_SIZE_SHIFT 2
#define MACHINE_WORD_LENGTH 32 
/* XXX: Is this right? 32 bits addressable,  4GB address space */
#define ADDRESS_SPACE_SIZE 0xFFFFFFFF
#endif




/* OS X has 4096 byte pages */
#define DV_PAGE_SIZE_SHIFT 12
#define DV_PAGE_SIZE (0x1 << DV_PAGE_SIZE_SHIFT)
#define DV_PAGE_MASK 0xFFF


#endif
