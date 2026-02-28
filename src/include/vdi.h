/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdi.h 4275 2005-08-15 17:22:53Z mheffner $
 */

#ifndef __VDI_H__
#define __VDI_H__

#include <stdint.h>
#include <sys/types.h>

typedef struct vdi_dev		*vdidev_t;
typedef struct vdi_collset	*vdicollset_t;
typedef int			 commid_t;
typedef int32_t			 tag_t;

#define VDI_COMM_ANY	-1
#define VDI_TAG_ANY	-1

struct vdi_status {
	int		len;
	commid_t		comm;
	tag_t		tag;
};

typedef struct vdi_status vdi_status_t;

/* yes, this type is overloaded... */
typedef enum {
	/* Success states must be in lower 8 bits */
	VDI_RET_OK 		= 1,
	VDI_RET_DONE		= 2,

	/* Error states in upper 8 bits */
	VDI_RET_ERR_BUSY	= (1 << 8),	/* Message is busy */
	VDI_RET_ERR_ALLOC	= (2 << 8),	/* Allocation error */
	VDI_RET_ERR_BUFFER	= (3 << 8),	/* Buffer error */
	VDI_RET_ERR_INVALID	= (4 << 8),	/* Invalid parameter */
	VDI_RET_ERR_INTERNAL	= (0xFF << 8),	/* All other errors.. */
} vdi_return_t;

/* VDI async operation options. */
#define VDI_ASYNCOP_FREEBUF	(1<<0)	/* VDI should free buf after xfer */
#define VDI_ASYNCOP_NOCOMP	(1<<1)	/* Completion will not be called. */

/*
 * These macros must perform a single evaluation of the return status,
 * otherwise, it might lead to functions being called multiple times
 * in a single macro.
 */
#define VDI_SUCCESS(r)	((r) & 0x00ff)
#define VDI_FAILED(r)	(!VDI_SUCCESS(r))

/* Startup/shutdown */
vdi_return_t	 vdi_create(vdidev_t *dev);
void		 vdi_set_configfile(vdidev_t dev, const char *file);
vdi_return_t	 vdi_init(vdidev_t dev, int rank, int ncomms, int *port);
vdi_return_t	 vdi_enable(vdidev_t dev, const char *server, int port);
vdi_return_t	 vdi_uninit(vdidev_t dev);
void		 vdi_destroy(vdidev_t dev);

/* Message communication */
vdi_return_t	 vdi_send(vdidev_t dev, commid_t commid, void *data,
		    int64_t len, tag_t tag);
vdi_return_t	 vdi_recv(vdidev_t dev, commid_t commid, void *data,
		    int64_t len, tag_t tag, vdi_status_t *status);
vdi_return_t	 vdi_async_send(vdidev_t dev, commid_t commid, void *data,
		    int64_t len, tag_t tag, void **hnd);
vdi_return_t	 vdi_async_recv(vdidev_t dev, commid_t commid, void *data,
		    int64_t len, tag_t tag, vdi_status_t *status, void **hnd);
vdi_return_t	 vdi_async_poll(vdidev_t dev, void *hnd);
vdi_return_t	 vdi_async_wait(vdidev_t dev, void *hnd);
void		 vdi_async_disassociate(vdidev_t dev, void *hnd, int options);
vdi_return_t	 vdi_async_cancel(vdidev_t dev, void *hnd);
vdi_return_t	 vdi_probe(vdidev_t dev, vdi_status_t *status, commid_t commid,
		    tag_t tag, int block);

/* Checkpointing */
vdi_return_t	 vdi_chkpt_freeze_state(vdidev_t dev);
vdi_return_t	 vdi_chkpt_finalize_state(vdidev_t dev);
vdi_return_t	 vdi_chkpt_unfreeze_state(vdidev_t dev);
vdi_return_t	 vdi_chkpt_restore_init(vdidev_t dev);
vdi_return_t	 vdi_chkpt_restore_enable(vdidev_t dev);
vdi_return_t	 vdi_chkpt_restore_finalize(vdidev_t dev);

/* Collective operations. */
vdicollset_t	 vdi_coll_set_create(vdidev_t dev, commid_t me,
		    commid_t *commids, int ncomms);
void		 vdi_coll_set_destroy(vdidev_t dev, vdicollset_t collset);
vdi_return_t	 vdi_coll_barrier(vdidev_t dev, vdicollset_t collset);

/* SMP */
int		 vdi_is_smp(vdidev_t dev, commid_t commid);
void		*vdi_smp_malloc(vdidev_t dev, size_t len);
void		 vdi_smp_free(vdidev_t dev, void *ptr);

/* Direct memory registration routines. */
vdi_return_t	vdi_memory_register(vdidev_t dev, void *addr, size_t len,
		    void **hnd);
vdi_return_t	vdi_memory_deregister(vdidev_t dev, void *hnd);
vdi_return_t	vdi_mem_clear(vdidev_t dev, void *addr, size_t len);

#endif /* !__VDI_H__ */
