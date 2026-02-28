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
#ifdef __FreeBSD__
	return (0x0000800000000000);
#else
	return (0x0000007FC0000000);
#endif
}

/* This will return the address of the top of the stack referenced
 * from the current stack pointer. NOTE: On x86 and PPC architectures
 * the stack grows DOWN, so this is the lowest address.
 */
static inline void*
uck_prog_stack_top(void)
{					
	void *top;			
					
	asm("movq %%rsp, %0"		
	    :"=r"(top));		
					
	return top;				
}

#endif /* UCK_ARCH_PROG_STACK_H */
