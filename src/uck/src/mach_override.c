
/*******************************************************************************
	mach_override.c
	Copyright (c) 2003-2005 Jonathan 'Wolf' Rentzsch: <http://rentzsch.com>
	Some rights reserved: <http://creativecommons.org/licenses/by/2.0/>

***************************************************************************/

#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>
#include <mach-o/dyld.h>
#include <mach/mach_host.h>
#include <mach/mach_init.h>
#include <mach/vm_map.h>
#include <sys/mman.h>

#include <ctypes.h>
__RCSID("$Id: mach_override.c 4285 2005-08-15 19:32:49Z jruscio $");

#include <uck_assert.h>

#include "mach_override.h"

/**************************
*	
*	Constants
*	
**************************/
#pragma mark	-
#pragma mark	(Constants)

#if !defined(__ppc__) && !defined(__POWERPC__)
#error "this code is currently PowerPC-only"
#endif

long kIslandTemplate[] = {
	0x9001FFFC,		//      stw             r0,-4(SP)
	0x3C00DEAD,		//      lis             r0,0xDEAD
	0x6000BEEF,		//      ori             r0,r0,0xBEEF
	0x7C0903A6,		//      mtctr   r0
	0x8001FFFC,		//      lwz             r0,-4(SP)
	0x60000000,		//      nop             ; optionally replaced
	0x4E800420		//      bctr
};

#define kAddressHi			3
#define kAddressLo			5
#define kInstructionHi		10
#define kInstructionLo		11

#define	kAllocateHigh		1
#define	kAllocateNormal		0

/**************************
*	
*	Data Types
*	
**************************/
#pragma mark	-
#pragma mark	(Data Types)

typedef struct
{
	char instructions[sizeof(kIslandTemplate)];
} BranchIsland;

/**************************
*	
*	Funky Protos
*	
**************************/
#pragma mark	-
#pragma mark	(Funky Protos)

mach_error_t allocateBranchIsland(BranchIsland ** island);

mach_error_t
setBranchIslandTarget(BranchIsland * island,
		      const void *branchTo, long instruction);

#ifdef DEBUG
static void
handle_SIGILL(int sig, siginfo_t *info, void *context)
{
	lprintf(LGENR, "Caught SIGILL\n");
	assert(0);
}

static void
setup_SIGILL_handler(void)
{
	struct sigaction act;
	sigset_t block_mask;

	/* setup the signal handler for SIGSEGV */
	sigfillset(&block_mask);
	act.sa_mask = block_mask;

	act.sa_sigaction = handle_SIGILL;
	act.sa_flags = SA_RESTART|SA_SIGINFO;

	/* interpose the segv handler */
	SYS_ASSERT(sigaction(SIGILL, &act, NULL));
}
#endif

/*******************************************************************************
*	
*	Interface
*	
*******************************************************************************/
#pragma mark	-
#pragma mark	(Interface)

mach_error_t
mach_override(char *originalFunctionSymbolName,
	      const char *originalFunctionLibraryNameHint,
	      const void *overrideFunctionAddress,
	      void **originalFunctionReentryIsland)
{
	assert(originalFunctionSymbolName);
	assert(strlen(originalFunctionSymbolName));
	assert(overrideFunctionAddress);

	mach_error_t err = err_none;

	/* Lookup the original function's code pointer. */
	long *originalFunctionPtr;

	if (originalFunctionLibraryNameHint)
		_dyld_lookup_and_bind_with_hint(originalFunctionSymbolName,
						originalFunctionLibraryNameHint,
						(void *) &originalFunctionPtr,
						NULL);
	else
		_dyld_lookup_and_bind(originalFunctionSymbolName,
				      (void *) &originalFunctionPtr, NULL);

	/* Ensure first instruction isn't 'mfctr'. */
#define	kMFCTRMask          0xfc1fffff
#define	kMFCTRInstruction   0x7c0903a6

	long originalInstruction = *originalFunctionPtr;

	if (((originalInstruction & kMFCTRMask) == kMFCTRInstruction)){
		err = err_cannot_override;
		goto error;
	}

	/* Make the original function implementation writable. */
	/* First we try VM_PROT_ALL, if that fails we try VM_PROT_DEFAULT
	 * VM_PROT_DEFAULT = (READ|WRITE)
	 * VM_PROT_ALL     = (READ|WRITE|EXEC)
	 */
	err = vm_protect(mach_task_self(), (vm_address_t) originalFunctionPtr,
			sizeof(long), FALSE, (VM_PROT_ALL | VM_PROT_COPY));

	if(err && (err = vm_protect(mach_task_self(),
					(vm_address_t) originalFunctionPtr,
					sizeof(long), FALSE,
					(VM_PROT_DEFAULT | VM_PROT_COPY)))){
		goto error;
	}

	/* Allocate and target the escape island to the overriding function. */
	BranchIsland *escapeIsland = NULL;

	if((err = allocateBranchIsland(&escapeIsland))){
		goto error;
	}

	if ((err = setBranchIslandTarget(escapeIsland, overrideFunctionAddress,
				0))){
		goto error;
	}

	/* Build the branch absolute instruction to the escape island.
	 * Set to 0 just to silence warning.
	 */
	long branchAbsoluteInstruction = 0;
	long escapeIslandAddress = ((long) escapeIsland) & 0x3FFFFFF;
	branchAbsoluteInstruction = 0x48000002 | escapeIslandAddress;

	/* Optionally allocate & return the reentry island. */
	BranchIsland *reentryIsland = NULL;

	if (originalFunctionReentryIsland) {
		if( (err = allocateBranchIsland(&reentryIsland))){
			goto error;
		}

		*originalFunctionReentryIsland = reentryIsland;
	}

	/* Atomically:
	 * o If the reentry island was allocated:
	 * o Insert the original instruction into the reentry island.
	 * o Target the reentry island at the 2nd instruction of the
	 * 	original function.
	 * o Replace the original instruction with the branch absolute.
	 */

	int escapeIslandEngaged = FALSE;

	do {
		if (reentryIsland){
			if((err = setBranchIslandTarget(reentryIsland,
					(void *) (originalFunctionPtr + 1),
					originalInstruction)))
				goto error;
		}

		/*
		 * XXX: CompareAndSwap() requires Carbon so
		 * implement this in assembly sometime using 
		 * the algo in the PPC970 manual. For now just
		 * use C
		 */
#if 0
		escapeIslandEngaged = CompareAndSwap(originalInstruction,
				branchAbsoluteInstruction,
				(UInt32 *) originalFunctionPtr);
#endif
		if (*originalFunctionPtr == originalInstruction) {
			*originalFunctionPtr = branchAbsoluteInstruction;
			escapeIslandEngaged = 1;
		} else {
			escapeIslandEngaged = 0;
		}

		if (!escapeIslandEngaged) {
			/* Someone replaced the instruction out
			 * from under us, * re-read the
			 * instruction, make sure it's still
			 * not 'mfctr' and try again.
			 */
			originalInstruction = *originalFunctionPtr;

			if ((originalInstruction & kMFCTRMask)
					== kMFCTRInstruction)
				err = err_cannot_override;
		}
	} while (!err && !escapeIslandEngaged);

	return err;

error:
	assert(err);

	assert(0);
	exit(1);

	return err;
}

/*******************************************************************************
*	
*	Implementation
*	
*******************************************************************************/
#pragma mark	-
#pragma mark	(Implementation)

/***************************************************************************
 * 
 * Implementation: Allocates memory for a branch island.
 *	
 * @param island	<- The allocated island.
 * @param allocateHigh	-> Whether to allocate the island at the end of
 *                         the address space (for use with the branch absolute
 *                          instruction).
 * @result	        <- mach_error_t
 ****************************************************************************/
mach_error_t
allocateBranchIsland(BranchIsland ** island)
{
	static vm_address_t stk_ptr = NULL, stk_top= NULL;
	vm_size_t stk_size;

	assert(island);

	mach_error_t err = err_none;

	/* first time in, initialize the island stack */
	if (NULL == stk_ptr) {
		vm_size_t pageSize;
#ifdef DEBUG
		setup_SIGILL_handler();
#endif

		if ((err = host_page_size(mach_host_self(), &pageSize))){
			assert(0);
			exit(1);
		}

		stk_ptr = 0xfeffffff;
		stk_size = pageSize * 4;

		while ( (err = vm_allocate(mach_task_self(), &stk_ptr,
						stk_size, FALSE))){

			if (err == KERN_NO_SPACE) {
				stk_ptr += pageSize;
				err = err_none;
			} else {
				assert(0);
				exit(1);
			}
		}

		/* now write protect it */
		if( (err = vm_protect(mach_task_self(), stk_ptr, stk_size, FALSE,
				VM_PROT_READ|VM_PROT_EXECUTE)) ){
			assert(0);
			exit(1);
		}

		stk_top = stk_ptr + stk_size;
	}

	/* make sure we have space left */
	assert(sizeof(BranchIsland) < (stk_top - stk_ptr));

	/* assign to the current stack top and increment for the next */
	*island = (void *) stk_ptr;

	stk_ptr += sizeof(BranchIsland);

	return err_none;
}

/*****************************************************************************
 * Implementation: Sets the branch island's target, with an optional
 * instruction.
 *
 * @param	island		->	The branch island to insert target into.
 * @param	branchTo	->	The address of the target.
 * @param	instruction	->	Optional instruction to execute prior
 * 					to branch. Set to zero for nop.
 * @result				<-	mach_error_t
 ***************************************************************************/

mach_error_t
setBranchIslandTarget(BranchIsland * island,
		      const void *branchTo, long instruction)
{
	mach_error_t err;

	if( (err = vm_protect(mach_task_self(), (vm_address_t) island,
					sizeof(BranchIsland), FALSE,
					VM_PROT_ALL))){
		assert(0);
		exit(1);
	}

	//      Copy over the template code.
	bcopy(kIslandTemplate, island->instructions, sizeof(kIslandTemplate));

	//  Fill in the address.
	((short *) island->instructions)[kAddressLo] =
		((long) branchTo) & 0x0000FFFF;
	((short *) island->instructions)[kAddressHi]
		= (((long) branchTo) >> 16) & 0x0000FFFF;

	//  Fill in the (optional) instuction.
	if (instruction != 0) {
		((short *) island->instructions)[kInstructionLo]
			= instruction & 0x0000FFFF;
		((short *) island->instructions)[kInstructionHi]
			= (instruction >> 16) & 0x0000FFFF;
	}
	//MakeDataExecutable( island->instructions, sizeof( kIslandTemplate ) );
	msync(island->instructions, sizeof(kIslandTemplate), MS_INVALIDATE);

	if( (err = vm_protect(mach_task_self(), (vm_address_t) island,
					sizeof(BranchIsland), FALSE,
					VM_PROT_READ | VM_PROT_EXECUTE))){
		assert(0);
		exit(1);
	}

	return err_none;
}
