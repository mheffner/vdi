/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdichkpt.h 2596 2005-05-03 22:51:03Z mheffner $
 */

#ifndef __VDICHKPT_H__
#define __VDICHKPT_H__

#ifdef WITH_CHKPT

extern bword_t	_vdi_vapi_zid;
extern bword_t	_vdi_wirebuf_zid;

/* XXX: these should be in a DV API header file. */
void	dv_malloc_set_zone(bword_t zid);
bword_t	dv_malloc_new_zone(int flags);

#define MALLOC_ZONE_FLAG_CHKPT		(1<<0)	/* Checkpoint? */
#define MALLOC_ZONE_FLAG_NOPROT		(1<<1)	/* Don't protect pages? */

#define VDI_VAPI_RESTORE_ZONE()						\
	dv_malloc_set_zone(0)

#define VDI_VAPI_CALL_ENTER()						\
	dv_malloc_set_zone(_vdi_vapi_zid)

#define VDI_VAPI_CALL_EXIT()	VDI_VAPI_RESTORE_ZONE()

#define VDI_WIREBUF_CALL_ENTER()					\
	dv_malloc_set_zone(_vdi_wirebuf_zid)

#define VDI_WIREBUF_CALL_EXIT()	VDI_VAPI_RESTORE_ZONE()

#define DV_LOCK()							\
	sigprocmask(SIG_BLOCK, &dev->_dv_sigs, NULL)

#define DV_UNLOCK()							\
	sigprocmask(SIG_UNBLOCK, &dev->_dv_sigs, NULL)

#else /* WITH_CHKPT */

#define	VDI_VAPI_RESTORE_ZONE()
#define	VDI_VAPI_CALL_ENTER()
#define	VDI_VAPI_CALL_EXIT()

#define VDI_WIREBUF_CALL_ENTER()
#define VDI_WIREBUF_CALL_EXIT()

#define DV_LOCK()
#define DV_UNLOCK()


#endif

#define VAPI(func)							\
do {									\
	VDI_VAPI_CALL_ENTER();						\
	func;								\
	VDI_VAPI_CALL_EXIT();						\
} while (0)

#define VAPI_RET(func, ret)						\
do {									\
	VDI_VAPI_CALL_ENTER();						\
	ret = func;							\
	VDI_VAPI_CALL_EXIT();						\
} while (0)


#endif /* !__VDICHKPT_H__ */
