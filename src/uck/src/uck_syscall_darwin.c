/******************************************************************************
 * File Name: uck_syscall_osx.c
 * Author:    Joseph Ruscio <jruscio@californiadigital.com>
 * Created:   7/27/2005
 * Modified:  $Id: uck_syscall_darwin.c 4375 2005-08-25 17:26:29Z jruscio $
 * 
 * Description: For a detailed module description refer to uck_syscall_osx.h
 * 
 ******************************************************************************
 */
#include <sys/types.h>

#include <ctypes.h>
__RCSID("$Id: uck_syscall_darwin.c 4375 2005-08-25 17:26:29Z jruscio $");

#include <uck_assert.h>
#include <uck_syscall_ptr.h>
#include <uck_syscall.h>

#include <mach_override.h>

int
uck_sys_fstat(int fd, struct stat *buf)
{
	int err;
	CHECK_OVERRIDE(fSTAt, SYS_FSTAT);
	err = fSTAt(fd, buf);
	SAVE_ERRNO();
	return err;
}

void
uck_sys_override(uck_sys_enum_t syscall, const void *override_func)
{
	mach_override((char *)uck_sys_func_names[syscall], NULL, override_func,
			uck_sys_func_ptrs[syscall]);
}

kern_return_t
uck_sys_vm_allocate(mach_port_t target_task, vm_address_t *address,
		vm_size_t size, boolean_t anywhere)
{
	CHECK_OVERRIDE(vM_ALLOCATe, SYS_VM_ALLOCATE);
	return vM_ALLOCATe(target_task, address, size, anywhere);
}

kern_return_t
uck_sys_vm_deallocate(mach_port_t target_task, vm_address_t address,
		vm_size_t size)
{
	CHECK_OVERRIDE(vM_DEALLOCATe, SYS_VM_DEALLOCATE);
	return vM_DEALLOCATe(target_task, address, size);
}

kern_return_t
uck_sys_vm_map (vm_map_t target_task, vm_address_t *address, vm_size_t size,
	vm_address_t mask, boolean_t anywhere, memory_object_t memory_object,
	vm_offset_t offset, boolean_t copy, vm_prot_t cur_protection,
	vm_prot_t max_protection, vm_inherit_t inheritance)
{
	CHECK_OVERRIDE(vM_MAp, SYS_VM_MAP);

	return vM_MAp(target_task, address, size, mask, anywhere, memory_object,
			offset, copy, cur_protection, max_protection,
			inheritance);
}

kern_return_t
uck_sys_vm_remap (vm_map_t target_task, vm_address_t *address, vm_size_t size,
	vm_address_t mask, boolean_t anywhere, mach_port_t source_task,
	vm_address_t source_address, boolean_t copy, vm_prot_t *cur_protection,
	vm_prot_t *max_protection, vm_inherit_t inheritance)
{
	CHECK_OVERRIDE(vM_REMAp, SYS_VM_REMAP);

	return vM_REMAp(target_task, address, size, mask, anywhere,
			source_task, source_address, copy, cur_protection,
			max_protection, inheritance);
}

void *
uck_sys_malloc(size_t size)
{
	CHECK_OVERRIDE(mALLOc, SYS_MALLOC);
	return mALLOc(size);
}

void *
uck_sys_calloc(size_t count, size_t size)
{
	CHECK_OVERRIDE(cALLOc, SYS_CALLOC);
	return cALLOc(count, size);
}

void *
uck_sys_valloc(size_t size)
{
	CHECK_OVERRIDE(vALLOc, SYS_VALLOC);
	return vALLOc(size);
}

void *
uck_sys_realloc(void *ptr, size_t size)
{
	CHECK_OVERRIDE(rEALLOc, SYS_REALLOC);
	return rEALLOc(ptr, size);
}
