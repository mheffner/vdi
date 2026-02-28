/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdifc.c 3647 2005-07-05 16:19:21Z mheffner $");

#include "vdipriv.h"
#include "vdicomm.h"
#include "vdilog.h"
#include "vdismsgpak.h"
#include "vdismsg.h"
#include "vdipba.h"
#include "vdifc.h"


vdi_return_t
vdi_send_fc_update(vdidev_t dev, comm_t comm, struct vdi_pba_region *pba)
{

	/* XXX: to lock or not to lock is the question */
	if (VDI_FAILED(vdi_pba_get_send_wr_fast(dev, comm, pba, 1)))
		return VDI_RET_ERR_BUSY;

	VDI_DEBUG("SENDING FC update (to index: %d, comm: %d)",
	    MODDECR_POW2(pba->send.head, pba->send.n), comm->id);

	pba->send.fastwr.pak.buflen = 0;
	return vdi_post_send_fast(dev, comm, &pba->send.fastwr, &pba->send.sr);
}
