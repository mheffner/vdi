/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: vdismp.h 3520 2005-06-21 20:20:44Z mheffner $
 */
#ifndef __VDISMP_H__
#define __VDISMP_H__

#ifdef WITH_SMP
#define VDI_IS_SMP(comm)	(comm->flags & VDI_COMM_FLAG_SMP)
#endif

struct vdi_smp_ops {
	vdi_return_t	 (*smp_init)	(vdidev_t dev, int rank, int nprocs);
	vdi_return_t	 (*smp_uninit)	(vdidev_t dev, int rank, int nprocs);

	void		*(*smp_malloc)	(vdidev_t dev, size_t len);
	void		 (*smp_free)	(vdidev_t dev, void *ptr);

	vdi_return_t	 (*smp_write)	(vdidev_t dev, comm_t comm, tag_t tag,
					    void *buf, size_t len);

	vdi_return_t	 (*smp_read)	(vdidev_t dev, comm_t comm, tag_t tag,
					    void *buf, size_t len,
					    vdi_status_t *status);
	vdi_return_t	 (*smp_probe)	(vdidev_t dev, comm_t comm, tag_t tag,
					    vdi_status_t *status, int block);
};

vdi_return_t	vdi_smp_init(vdidev_t dev);
vdi_return_t	vdi_smp_uninit(vdidev_t dev);
vdi_return_t	vdi_smp_write(vdidev_t dev, comm_t comm, tag_t tag, void *buf,
		    size_t len);
vdi_return_t	vdi_smp_read(vdidev_t dev, comm_t comm, tag_t tag, void *buf,
		    size_t len, vdi_status_t *status);
vdi_return_t	vdi_smp_probe(vdidev_t dev, comm_t comm, tag_t tag,
		    vdi_status_t *status, int block);


#endif /* !__VDISMP_H__ */
