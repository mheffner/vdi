/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdivbuf.h 2979 2005-05-23 19:11:34Z mheffner $
 */

#ifndef __VDI_VBUF_H__
#define __VDI_VBUF_H__

typedef struct vdi_vbuf	*vdi_vbufzone_t;

vdi_vbufzone_t	 vdi_vbuf_create(vdidev_t dev, int size, int wire);
void		 vdi_vbuf_destroy(vdidev_t dev, vdi_vbufzone_t z);

vdi_return_t	 vdi_vbuf_rewire(vdidev_t dev, vdi_vbufzone_t z);

vdi_return_t	 vdi_vbuf_release_vbuf(vdidev_t dev, vdi_vbufzone_t z,
		    void *addr);

int		 vdi_vbuf_get_inuse(vdidev_t dev, vdi_vbufzone_t z);

void		 vdi_vbuf_touch_memory(vdidev_t dev, vdi_vbufzone_t z);

void		*vdi_vbuf_get_vbuf(const char *file, int line, vdidev_t dev,
		    vdi_vbufzone_t z, size_t len, size_t *outlen);
void		*vdi_vbuf_get_wvbuf(const char *file, int line, vdidev_t dev,
		    vdi_vbufzone_t z, size_t len, size_t *outlen,
		    struct vdi_mem_hnd *mr_hnd);

void		 vdi_vbuf_print_use_points(vdidev_t dev, vdi_vbufzone_t z);

#if defined(DEBUG) && defined(WITH_PROFILE)
#define VDI_VBUF_GET_VBUF(a, b, c, d)					\
	vdi_vbuf_get_vbuf(__FILE__, __LINE__, a, b, c, d)
#define VDI_VBUF_GET_WVBUF(a, b, c, d, e)				\
	vdi_vbuf_get_wvbuf(__FILE__, __LINE__, a, b, c, d, e)
#else
#define VDI_VBUF_GET_VBUF(a, b, c, d)					\
	vdi_vbuf_get_vbuf(NULL, -1, a, b, c, d)
#define VDI_VBUF_GET_WVBUF(a, b, c, d, e)				\
	vdi_vbuf_get_wvbuf(NULL, -1, a, b, c, d, e)
#endif

#endif /* !__VDI_VBUF_H__ */
