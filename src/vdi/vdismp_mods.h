/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#ifndef __VDISMP_MODS_H__
#define __VDISMP_MODS_H__

#ifdef WITH_SMP_MOD_DUMMY
vdi_return_t	 vdi_smp_dummy_init(vdidev_t dev, int rank, int nprocs);
vdi_return_t	 vdi_smp_dummy_uninit(vdidev_t dev, int rank, int nprocs);
void		*vdi_smp_dummy_malloc(vdidev_t dev, size_t len);
void		 vdi_smp_dummy_free(vdidev_t dev, void *ptr);
vdi_return_t	 vdi_smp_dummy_write(vdidev_t dev, comm_t comm, tag_t tag,
		    void *buf, size_t len);
vdi_return_t	 vdi_smp_dummy_read(vdidev_t dev, comm_t comm, tag_t tag,
		    void *buf, size_t len, vdi_status_t *status);
vdi_return_t	 vdi_smp_dummy_probe(vdidev_t dev, comm_t comm, tag_t tag,
		    vdi_status_t *status, int block);
#endif

#endif /* !__VDISMP_MODS_H__ */
