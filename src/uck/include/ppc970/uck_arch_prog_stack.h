/******************************************************************************
 * File Name: uck_arch_prog_stack.h
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   6/21/2005
 *
 * Description: 
 *
 ******************************************************************************
 */
#ifndef UCK_ARCH_PROG_STACK_H
#define UCK_ARCH_PROG_STACK_H

static inline void* 
uck_prog_stack_bot(void)
{
#ifdef _PANTHER
	return (0xbffff900);
#else
#error "What is the stack base on Tiger??"
#endif
}

static inline void*
uck_prog_stack_top(void)
{					
	void *top;			

#if defined(_PANTHER)
	asm("stw r1,%0"		
	    : "=g" (top));	
#else /* 64-bit version */
#error "Tiger apps can be either 32 or 64 bit"
	asm("std r1,%0"	
	    : "=g" (top));	
#endif

	return top;
}

#endif /* UCK_ARCH_PROG_STACK_H */
