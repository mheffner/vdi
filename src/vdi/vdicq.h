/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdicq.h 701 2004-12-07 16:40:28Z mheffner $
 */

#ifndef __VDICQ_H__
#define __VDICQ_H__

void vdi_clear_cq(vdidev_t dev);
vdi_return_t vdi_poll_cq_block(vdidev_t dev);
vdi_return_t vdi_poll_cq(vdidev_t dev);

void vdi_cq_set_callback(vdidev_t dev);

#endif /* !__VDICQ_H__ */
