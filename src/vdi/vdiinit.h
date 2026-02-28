/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdiinit.h 3784 2005-07-11 20:48:31Z mheffner $
 */

#ifndef __VDIINIT_H__
#define __VDIINIT_H__

vdi_return_t		vdi_init_stage1(vdidev_t dev);
vdi_return_t		vdi_init_stage2(vdidev_t dev);
vdi_return_t		vdi_init_stage3(vdidev_t dev);
vdi_return_t		vdi_init_stage4(vdidev_t dev);
vdi_return_t		vdi_init_stage5(vdidev_t dev);


#endif /* !__VDIINIT_H__ */
