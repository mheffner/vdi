/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: vdiinit.c 4379 2005-08-25 22:31:34Z mheffner $");

#include <unistd.h>

#include "vdipriv.h"
#include "vdicomm.h"
#include "vdilog.h"
#include "vdismsgpak.h"
#include "vdismsg.h"
#include "vdivbuf.h"
#include "vdicq.h"
#include "vdimem.h"
#include "vdimpmsg.h"
#include "vdipba.h"
#include "vdiutil.h"
#include "vdichkpt.h"
#include "vdiconsts.h"
#ifdef WITH_SMP
#include "vdismp.h"
#endif
#include "vdiinit.h"

#include "uck_cfg.h"
#include "hash_table.h"

#include "mpc.h"

#ifndef MAXHOSTNAMELEN
#define MAXHOSTNAMELEN	64
#endif

struct vdi_cfg_opts		cfg_opts_default[] = {

	{ "VDI_DEFAULT_VBUFS",		1000			},
	{ "VDI_DEFAULT_VBUFSIZE",	(1024 * 2) /* 2k */	},
#ifdef _DARWIN
	{ "VDI_DEFAULT_CHNKSIZE",	(1024 * 64) 		},
#else
	{ "VDI_DEFAULT_CHNKSIZE",	(1024 * 1024 * 10) 	},
#endif
	{ "VDI_DEFAULT_WINLEN",		20	/*must be < CNTL_MAXPOSTS*/},
	{ "VDI_SMSG_BUFSIZE",		(1024 * 2) /* 2k */	},
	{ "VDI_SMSG_NBUFS",		32			},
#ifdef WITH_SMP
	{ "VDI_SMP_NPARTS_NODE",	4			},
	{ "VDI_SMP_PARTLEN",		(1000 * 1024)		},
#endif
	{ NULL,				-1			},
};


vdi_return_t
vdi_create(vdidev_t *dev)
{

	*dev = (vdidev_t)malloc(sizeof(struct vdi_dev));
	if (*dev == NULL) {
		VDI_LOG("Memory allocation failed");
		return VDI_RET_ERR_ALLOC;
	}

#ifdef WITH_CHKPT
	/* Create VAPI zone. */
	_vdi_vapi_zid = dv_malloc_new_zone(MALLOC_ZONE_FLAG_NOPROT);

	/* Create WIRED buf zone. */
	_vdi_wirebuf_zid = dv_malloc_new_zone(
		MALLOC_ZONE_FLAG_CHKPT | MALLOC_ZONE_FLAG_NOPROT);
#endif

	memset((*dev), 0, sizeof(struct vdi_dev));
	(*dev)->cfgfile = VDI_CONFFILE;

	return VDI_RET_OK;
}

void
vdi_set_configfile(vdidev_t dev, const char *file)
{

	dev->cfgfile = strdup(file);
}

vdi_return_t
vdi_init(vdidev_t dev, int rank, int ncomms, int *port)
{
	VAPI_ret_t ret;
	struct uck_cfg_errinfo errinfo;
	uck_cfg_t cfg;
	int i;
	comm_t comm;

	cfg = uck_cfg_create(VDI_CFG_DEFAULT_SIZE);
	if (cfg == NULL)
		return VDI_RET_ERR_ALLOC;

	if (!cfg->load(cfg, dev->cfgfile, &errinfo)) {
		if (errinfo.err_type == UCK_CFGERR_FILE ||
		    errinfo.err_type == UCK_CFGERR_PERM) {
			if (dev->cfgfile != VDI_CONFFILE) {
				/*
				 * Only error if the user explicitly set
				 * a config file.
				 */
				VDI_LOG("Error opening config file: '%s'",
				    dev->cfgfile);
				uck_cfg_destroy(cfg);
				return VDI_RET_ERR_INTERNAL;
			}
		} else if (errinfo.err_type == UCK_CFGERR_PARSE) {
			VDI_LOG("Error parsing config file %s:%d",
			    dev->cfgfile, errinfo.err_loc);
			uck_cfg_destroy(cfg);
			return VDI_RET_ERR_INTERNAL;
		} else {
			VDI_LOG("Error loading config file %s",
			    dev->cfgfile);
			uck_cfg_destroy(cfg);
			return VDI_RET_ERR_INTERNAL;
		}
	}

	/* allocate and copy default values */
	dev->cfg = (vdi_cfg_opts_t)malloc(sizeof(cfg_opts_default));
	if (dev->cfg == NULL) {
		VDI_LOG("Error allocating configuration options");
		uck_cfg_destroy(cfg);
		return VDI_RET_ERR_ALLOC;
	}
	memcpy(dev->cfg, cfg_opts_default, sizeof(cfg_opts_default));

	/* determine if any values have been overridden in the cfgfile */
	for (i = 0; dev->cfg[i].key != NULL; i++) {
		int val;

		if (cfg->get_int(cfg, dev->cfg[i].key, &val))
			dev->cfg[i].val = val;
	}

	/* done with these */
	uck_cfg_destroy(cfg);
	if (dev->cfgfile != VDI_CONFFILE)
		free(dev->cfgfile);

	ret = vdi_init_stage1(dev);
	if (VDI_FAILED(ret))
		return ret;

	dev->hca.ids = malloc(sizeof(VAPI_hca_id_t) * dev->hca.num);
	if (dev->hca.ids == NULL) {
		VDI_LOG("memory allocation failed");
		return VDI_RET_ERR_ALLOC;
	}

	ret = vdi_init_stage2(dev);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to enable the HCA's");
		return ret;
	}

	if (VDI_FAILED(vdi_init_mem(dev))) {
		VDI_LOG("Failed to create memory hash table");
		return VDI_RET_ERR_INTERNAL;
	}

	dev->ncomms = ncomms;

	if (VDI_FAILED(vdi_comms_init(dev))) {
		VDI_LOG("Failed to initialize comms");
		return VDI_RET_ERR_INTERNAL;
	}

	for (i = 0; i < dev->ncomms; i++) {
		comm = vdi_comm_create(dev);
		if (comm == NULL)
			return VDI_RET_ERR_INTERNAL;

		/* XXX: yeah, yeah...but this must be true... */
		assert(comm->id == i);

		if (comm->id == rank)
			dev->me = comm;

		if (VDI_FAILED(vdi_comm_add(dev, comm))) {
			VDI_LOG("Failed to add comm");
			return VDI_RET_ERR_INTERNAL;
		}
	}

	dev->comm_async_pend = bitmap_create(dev->ncomms, 1);
	if (dev->comm_async_pend == NULL) {
		VDI_LOG("Failed to create comm async. pending bitmap");
		return VDI_RET_ERR_ALLOC;
	}

	ret = vdi_init_stage3(dev);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to init stage3");
		return ret;
	}

	dev->vzones = vdi_vbuf_create(dev, CFG(VDI_DEFAULT_VBUFS), 0);
	if (dev->vzones == NULL) {
		VDI_LOG("Failed to create vbuf zone");
		return VDI_RET_ERR_INTERNAL;
	}

	dev->wvzones = vdi_vbuf_create(dev, CFG(VDI_DEFAULT_VBUFS), 1);
	if (dev->wvzones == NULL) {
		VDI_LOG("Failed to create wired vbuf zone");
		return VDI_RET_ERR_INTERNAL;
	}

	dev->mp_queue = uck_ll_create();
	if (dev->mp_queue == NULL) {
		VDI_LOG("Failed to create MPMSG queue");
		return VDI_RET_ERR_ALLOC;
	}

	dev->smsg_self = uck_ll_create();
	if (dev->smsg_self == NULL) {
		VDI_LOG("Failed to create smsg self list");
		return VDI_RET_ERR_ALLOC;
	}

	dev->mpmsg_self = uck_ll_create();
	if (dev->mpmsg_self == NULL) {
		VDI_LOG("Failed to create MPMSG self list");
		return VDI_RET_ERR_ALLOC;
	}

	dev->async_recvs = uck_ll_create();
	if (dev->async_recvs == NULL) {
		VDI_LOG("Failed to create async recvs list");
		return VDI_RET_ERR_ALLOC;
	}

	dev->barr = malloc(sizeof(u_int64_t) * 2);
	if (dev->barr == NULL) {
		VDI_LOG("Failed to create RDMA barrier sync.");
		return VDI_RET_ERR_ALLOC;
	}

	dev->barr[0] = dev->barr[1] = dev->barrsave = 0;

	if ((dev->mpc = mpc_create(rank, ncomms, port)) == NULL) {
		VDI_LOG("Failed to start MPC communicator");
		return VDI_RET_ERR_INTERNAL;
	}

	return VDI_RET_OK;
}

vdi_return_t
vdi_enable(vdidev_t dev, const char *server, int port)
{
	vdi_return_t ret;
	VAPI_ret_t vret;
	int i;

	if (dev->ncomms == 0 || uck_hb_length(dev->comm_hb) == 0) {
		VDI_LOG("Comms must be created before setting comm info");
		return VDI_RET_ERR_INTERNAL;
	}

	if (gethostname(dev->hname, sizeof(dev->hname)) != 0) {
		VDI_LOG("Failed to retrieve hostname");
		return VDI_RET_ERR_INTERNAL;
	}

	/* Collapse the hostname to only the first part. */
	for (i = 0; i < (int)strlen(dev->hname); i++)
		if (dev->hname[i] == '.') {
			dev->hname[i] = '\0';
			break;
		}

	/* Startup MPC communication */
	if (mpc_startup(dev->mpc, server, port) != 0) {
		VDI_LOG("Failed to initialize MPC communication");
		return VDI_RET_ERR_INTERNAL;
	}

	ret = vdi_init_stage4(dev);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to initialize stage 4");
		return ret;
	}

	ret = vdi_init_stage5(dev);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to initialize stage5");
		return ret;
	}

	/* Initialize the mpmsg tables */
	if (VDI_FAILED(vdi_mpmsg_init(dev))) {
		VDI_LOG("Failed to initialize mpmsg state");
		return VDI_RET_ERR_INTERNAL;
	}

	/* Set the callback routine for completion events. */
	vdi_cq_set_callback(dev);

	/* Set the callback for async events. */
	VAPI_RET(EVAPI_set_async_event_handler(dev->hca.hnd, vdi_async_handler,
	    dev, &dev->asynchnd), vret);
	if (VDI_VAPI_FAILED(vret)) {
		VDI_VAPI_LOG(vret, "Failed to register async handler");
		return VDI_RET_ERR_INTERNAL;
	}

	/* Start the polling thread */
	VDI_VAPI_CALL_ENTER();
	if (pthread_create(&dev->poll_thread, NULL, vdi_mpmsg_start_poll, dev)
	    != 0) {
		VDI_VAPI_CALL_EXIT();
		VDI_LOG("Failed to start polling thread");
		return VDI_RET_ERR_INTERNAL;
	}
	VDI_VAPI_CALL_EXIT();

	return VDI_RET_OK;
}

/* Stage 1 */
vdi_return_t
vdi_init_stage1(vdidev_t dev)
{
	VAPI_ret_t ret;

	VDI_DEBUG("Stage 1");

#ifdef WITH_CHKPT
	sigemptyset(&dev->_dv_sigs);
	sigaddset(&dev->_dv_sigs, SIGUSR2);
#endif

	dev->npend_cqes = 0;

	VAPI_RET(EVAPI_list_hcas(0, &dev->hca.num, NULL), ret);
	if (ret != VAPI_EAGAIN) {
		VDI_VAPI_LOG(ret, "Failed to list HCA's");
		return VDI_RET_ERR_INTERNAL;
	}

	if (dev->hca.num == 0) {
		VDI_LOG("No HCA's are available");
		return VDI_RET_ERR_INTERNAL;
	}

	return VDI_RET_OK;
}

/* Stage 2 */
vdi_return_t
vdi_init_stage2(vdidev_t dev)
{
	VAPI_ret_t ret;

	VDI_DEBUG("Stage 2");

	VAPI_RET(EVAPI_list_hcas(dev->hca.num, &dev->hca.num, dev->hca.ids),
	    ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to retrieve HCA list");
		return VDI_RET_ERR_INTERNAL;
	}

#if 0
	/* This call can fail if the HCA is already open, but
	 * we can continue in this case.
	 *
	 * XXX: Is this call necessary? It doesn't appear to work on
	 * newer driver releases (Permission failed), therefore
	 * disabled.
	 */
	VAPI_RET(EVAPI_open_hca(dev->hca.ids[0], NULL, NULL), ret);
	if (VDI_VAPI_FAILED(ret) && ret != VAPI_EBUSY) {
		VDI_VAPI_LOG(ret, "Failed to open HCA");
		return VDI_RET_ERR_INTERNAL;
	} else if (ret == VAPI_OK)
		dev->flags |= VDI_DEV_FLAG_HCAOPENED;
#endif

	VAPI_RET(EVAPI_get_hca_hndl(dev->hca.ids[0], &dev->hca.hnd), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Can not retrieve HCA handle");
		return VDI_RET_ERR_INTERNAL;
	}

	/* query capabilities */
	VAPI_RET(VAPI_query_hca_cap(dev->hca.hnd, &dev->hca.cap_vendor,
	    &dev->hca.cap_card), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to retrieve HCA capabilities");
		return VDI_RET_ERR_INTERNAL;
	}

	dev->hca.port.id = 1;	/* XXX */
	VAPI_RET(VAPI_query_hca_port_prop(dev->hca.hnd, dev->hca.port.id,
	    &dev->hca.port.prop), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to retrieve port properties");
		return VDI_RET_ERR_INTERNAL;
	}

	return VDI_RET_OK;
}

/* Stage 3 */
vdi_return_t
vdi_init_stage3(vdidev_t dev)
{
	VAPI_cqe_num_t cqenum_want, cqenum_got;
	VAPI_ret_t ret;
#if 0	/* not implemented */
	VAPI_srq_attr_t srq_attrin, srq_attrout;
#endif

	VDI_DEBUG("Stage 3");

	cqenum_want = DEFAULT_MAX_CQ_SIZE;
	VAPI_RET(VAPI_create_cq(dev->hca.hnd, cqenum_want, &dev->cq,
	    &cqenum_got), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to create CQ (%d)");
		return VDI_RET_ERR_INTERNAL;
	}

	vdi_clear_cq(dev);

	VAPI_RET(VAPI_alloc_pd(dev->hca.hnd, &dev->pd), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to create protection domain");
		return VDI_RET_ERR_INTERNAL;
	}


#if 0	/* not implemented */

	VAPI_SRQ_ATTR_T_INIT(&srq_attrin);
	srq_attrin.pd_hndl	= dev->pd;
	srq_attrin.max_outs_wr	= DEFAULT_MAX_WQE;
	srq_attrin.max_sentries	= DEFAULT_SG_LISTSIZE;

	VAPI_RET(VAPI_create_srq(dev->hca.hnd, &srq_attrin, &dev->srq,
	    &srq_attrout), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to create shared recv. queue");
		return VDI_RET_ERR_INTERNAL;
	}
#endif

	return VDI_RET_OK;
}

/* Stage 4 */
vdi_return_t
vdi_init_stage4(vdidev_t dev)
{
	vdi_return_t ret;
	comm_t comm;
	vdi_comm_iter_t listk, *li;
	int16_t *lids, mylid;

	struct vdi_comm_qpinfo {
		int32_t		qp_num;
		char		hname[64];
	}		*qpinfo;

	VDI_DEBUG("Stage 4");

	if (pthread_mutex_init(&dev->poll_mut, NULL) != 0) {
		VDI_LOG("Failed to initialize MPMSG polling mutex");
		return VDI_RET_ERR_INTERNAL;
	}

	if (pthread_cond_init(&dev->poll_cond, NULL) != 0) {
		VDI_LOG("Failed to initialize MPMSG polling cond");
		return VDI_RET_ERR_INTERNAL;
	}

	ret = vdi_reg_mem(dev, dev->barr, sizeof(u_int64_t) * 2, &dev->barrhnd);
	if (VDI_FAILED(ret)) {
		VDI_LOG("Failed to register memory for RDMA barrier sync.");
		return VDI_RET_ERR_INTERNAL;
	}

	lids = (int16_t *)malloc(sizeof(int16_t) * dev->ncomms);
	if (lids == NULL) {
		VDI_LOG("Allocation failed");
		return VDI_RET_ERR_ALLOC;
	}

	/* exchange lid numbers */
	mylid = dev->hca.port.prop.lid;
	if (mpc_scatter_all(dev->mpc, &mylid, sizeof(mylid), lids) != 0) {
		VDI_LOG("Failed to exchange lid numbers");
		free(lids);
		return VDI_RET_ERR_INTERNAL;
	}

	VDI_COMM_FOREACH_IDLE(dev, li, listk) {
		comm = VDI_COMM_ITER(li);

		comm->cinfo.lid = lids[comm->id];
	}
	free(lids);

	qpinfo = (struct vdi_comm_qpinfo *)
	    malloc(sizeof(struct vdi_comm_qpinfo) * dev->ncomms);
	if (qpinfo == NULL) {
		VDI_LOG("Allocation failed");
		return VDI_RET_ERR_ALLOC;
	}

	VDI_COMM_FOREACH_IDLE(dev, li, listk) {
		comm = VDI_COMM_ITER(li);

		VDI_COMM_SKIPME(dev, comm);

		ret = vdi_comm_init(dev, comm);
		if (VDI_FAILED(ret)) {
			VDI_LOG("Failed to initialize comm");
			return ret;
		}

		qpinfo[comm->id].qp_num = comm->qp_prop.qp_num;
		memcpy(qpinfo[comm->id].hname, dev->hname,
		    sizeof(qpinfo[comm->id].hname));
	}

	/* now exchange the qp info structures */
	if (mpc_scatterv_all(dev->mpc, qpinfo, sizeof(struct vdi_comm_qpinfo),
	    qpinfo) != 0) {
		VDI_LOG("Failed to exchange qpinfo");
		free(qpinfo);
		return VDI_RET_ERR_INTERNAL;
	}

#ifdef WITH_SMP
	dev->nsmp = 0;
#endif

	VDI_COMM_FOREACH_IDLE(dev, li, listk) {
		comm = VDI_COMM_ITER(li);

		VDI_COMM_SKIPME(dev, comm);

		comm->cinfo.qp_num = qpinfo[comm->id].qp_num;
		memcpy(comm->cinfo.hname, qpinfo[comm->id].hname,
		    sizeof(comm->cinfo.hname));

#ifdef WITH_SMP
		if (strcmp(comm->cinfo.hname, dev->hname) == 0) {
			dev->nsmp++;
			comm->flags |= VDI_COMM_FLAG_SMP;
		}
#endif
	}

#ifdef WITH_SMP
	/* SMP nodes are active by default. */
	vdi_comms_mark_with_flag(dev, VDI_COMM_STATE_ACTIVE, VDI_COMM_FLAG_SMP);
#endif

	free(qpinfo);

	return VDI_RET_OK;
}

/* Stage 5 */
vdi_return_t
vdi_init_stage5(vdidev_t dev)
{
	VAPI_qp_attr_t qp_attr;
	VAPI_qp_cap_t qp_cap;
	VAPI_qp_attr_mask_t qp_attr_mask;
	VAPI_ret_t ret;
	vdi_comm_iter_t listk, *li;
	struct vdi_wr *wr;
	comm_t comm;

	VDI_DEBUG("Stage 5");

#ifdef WITH_SMP
	/* Start the SMP support. */
	if (VDI_FAILED(vdi_smp_init(dev))) {
		VDI_LOG("Failed to initialize SMP support");
		return VDI_RET_ERR_INTERNAL;
	}
#endif

	/*
	 * Move QP to INIT state
	 */
	QP_ATTR_MASK_CLR_ALL(qp_attr_mask);
	qp_attr.qp_state = VAPI_INIT;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_QP_STATE);
	qp_attr.pkey_ix = DEFAULT_PKEY_IX;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_PKEY_IX);
	qp_attr.port = dev->hca.port.id;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_PORT);
	qp_attr.remote_atomic_flags =
	    VAPI_EN_REM_WRITE | VAPI_EN_REM_READ | VAPI_EN_REM_ATOMIC_OP;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_REMOTE_ATOMIC_FLAGS);

	VDI_COMM_FOREACH_IDLE(dev, li, listk) {
		comm = VDI_COMM_ITER(li);

		VDI_COMM_SKIPME(dev, comm);

		VAPI_RET(VAPI_modify_qp(dev->hca.hnd, comm->qp, &qp_attr,
		    &qp_attr_mask, &qp_cap), ret);
		if (VDI_VAPI_FAILED(ret)) {
			VDI_VAPI_LOG(ret, "Failed to move QP(%d) to INIT",
			    comm->id);
			return VDI_RET_ERR_INTERNAL;
		}
	}
	VDI_DEBUG("All comm QP's moved to INIT state");

	/*
	 * Move QP's INIT->RTR state
	 */
	QP_ATTR_MASK_CLR_ALL(qp_attr_mask);
	qp_attr.qp_state = VAPI_RTR;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_QP_STATE);
	qp_attr.qp_ous_rd_atom = DEFAULT_QP_OUS_RD_ATOM;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_QP_OUS_RD_ATOM);
	qp_attr.path_mtu = DEFAULT_MTU;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_PATH_MTU);
	qp_attr.rq_psn = DEFAULT_PSN;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_RQ_PSN);
	qp_attr.pkey_ix = DEFAULT_PKEY_IX;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_PKEY_IX);
	qp_attr.min_rnr_timer = DEFAULT_MIN_RNR_TIMER;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_MIN_RNR_TIMER);
	qp_attr.av.sl = DEFAULT_SERVICE_LEVEL;
	qp_attr.av.grh_flag = FALSE;
	qp_attr.av.static_rate = DEFAULT_STATIC_RATE;
	qp_attr.av.src_path_bits = DEFAULT_SRC_PATH_BITS;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_AV);

	VDI_COMM_FOREACH_IDLE(dev, li, listk) {
		comm = VDI_COMM_ITER(li);

		VDI_COMM_SKIPME(dev, comm);

		qp_attr.dest_qp_num = comm->cinfo.qp_num;
		QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_DEST_QP_NUM);
		qp_attr.av.dlid = comm->cinfo.lid;

		VAPI_RET(VAPI_modify_qp(dev->hca.hnd, comm->qp,
		    &qp_attr, &qp_attr_mask, &qp_cap), ret);
		if (VDI_VAPI_FAILED(ret)) {
			VDI_VAPI_LOG(ret, "Failed to move QP(%d) INIT->RTR",
			    comm->id);
			return VDI_RET_ERR_INTERNAL;
		}
	}

	VDI_DEBUG("All comm QP's moved INIT->RTR state");

	/*
	 * Move QP's to RTR->RTS state
	 */
	QP_ATTR_MASK_CLR_ALL(qp_attr_mask);
	qp_attr.qp_state = VAPI_RTS;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_QP_STATE);
	qp_attr.sq_psn = DEFAULT_PSN;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_SQ_PSN);
	qp_attr.timeout = DEFAULT_TIME_OUT;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_TIMEOUT);
	qp_attr.retry_count = DEFAULT_RETRY_COUNT;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_RETRY_COUNT);
	qp_attr.rnr_retry = DEFAULT_RNR_RETRY;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_RNR_RETRY);
	qp_attr.ous_dst_rd_atom = DEFAULT_MAX_RDMA_DST_OPS;
	QP_ATTR_MASK_SET(qp_attr_mask, QP_ATTR_OUS_DST_RD_ATOM);

	VDI_COMM_FOREACH_IDLE(dev, li, listk) {
		comm = VDI_COMM_ITER(li);

		VDI_COMM_SKIPME(dev, comm);

		VAPI_RET(VAPI_modify_qp(dev->hca.hnd, comm->qp,
		    &qp_attr, &qp_attr_mask, &qp_cap), ret);
		if (VDI_VAPI_FAILED(ret)) {
			VDI_VAPI_LOG(ret, "Failed to move QP(%d) RTR->RTS",
			    comm->id);
			return VDI_RET_ERR_INTERNAL;
		}
	}

	VDI_DEBUG("All comm QP's moved RTR->RTS state");

	/* prepost buffer for each QP */
	VDI_COMM_FOREACH_IDLE(dev, li, listk) {
		comm = VDI_COMM_ITER(li);

		VDI_COMM_SKIPME(dev, comm);

		wr = (struct vdi_wr *)VDI_VBUF_GET_VBUF(dev,
		    dev->vzones, sizeof(struct vdi_wr), NULL);
		if (wr == NULL) {
			VDI_LOG("Failed to retrieve virtual buffer");
			return VDI_RET_ERR_ALLOC;
		}
		wr->comm = comm;
		wr->flags = VDI_WR_FLAGS_SIGNALED;
		wr->next = NULL;
		wr->release = vdi_release_tempwr;
		wr->pba = NULL;

		wr->pak.buflen = 0;	/* XXX */
		wr->pak.buf = VDI_VBUF_GET_WVBUF(dev, dev->wvzones,
		    wr->pak.buflen, &wr->pak.buflen, &wr->mrhnd);
		if (wr->pak.buf == NULL) {
			VDI_LOG("Failed to create wired buffer for packet");
			return VDI_RET_ERR_ALLOC;
		}

		if (VDI_FAILED(vdi_post_recv(dev, wr->comm, wr)))
			return VDI_RET_ERR_INTERNAL;
	}

	vdi_comm_mark_active(dev, dev->me);

	mpc_barrier(dev->mpc);

	return VDI_RET_OK;
}


vdi_return_t
vdi_uninit(vdidev_t dev)
{
	VAPI_ret_t ret;
	comm_t comm;
	vdi_comm_iter_t listk, *li;

	VDI_DEBUG("Uninitializing HCA");

	pthread_mutex_lock(&dev->poll_mut);
	/* signal shutdown to polling thread and join with it */
	dev->flags |= VDI_DEV_FLAG_SHUTDOWN;
	pthread_cond_signal(&dev->poll_cond);
	pthread_mutex_unlock(&dev->poll_mut);
	pthread_join(dev->poll_thread, NULL);

#ifdef WITH_SMP
	vdi_smp_uninit(dev);
#endif

	if (dev->ncomms > 0) {
		/*
		 * XXX: Yes, this is an odd loop, but the comm
		 * code will keep popping these off the list, so we
		 * must restart at the beginning each time.
		 */
		for (li = uck_hb_bin_iter_init(&listk, dev->comm_hb,
			 VDI_COMM_STATE_ACTIVE, UCK_ITER_FWD);
		     !UCK_ITER_ISDONE(li);
		     li = uck_hb_bin_iter_init(&listk, dev->comm_hb,
			 VDI_COMM_STATE_ACTIVE, UCK_ITER_FWD)) {
			comm = VDI_COMM_ITER(li);

			UCK_ITER_FINISH(li);

			if (comm == dev->me) {
				vdi_comm_mark_idle(dev, comm);
				continue;
			}

			vdi_comm_disable(dev, comm);
		}

		VDI_COMM_FOREACH_IDLE(dev, li, listk) {
			comm = VDI_COMM_ITER(li);

			VDI_COMM_SKIPME(dev, comm);

			vdi_comm_uninit(dev, comm);
			vdi_comm_destroy(dev, comm);
		}

		/* XXX: move to vdicomm layer? */
		uck_hb_clear(dev->comm_hb);
	}

	mpc_shutdown(dev->mpc);
	mpc_destroy(dev->mpc);

	/* Deallocate MPMSG state */
	vdi_mpmsg_uninit(dev);

#ifdef WITH_PROFILE
	if (vdi_vbuf_get_inuse(dev, dev->vzones)) {
		VDI_PROFILE("vbuf still has %d allocations",
		    vdi_vbuf_get_inuse(dev, dev->vzones));
		vdi_vbuf_print_use_points(dev, dev->vzones);
	}
	if (vdi_vbuf_get_inuse(dev, dev->wvzones)) {
		VDI_PROFILE("wvbuf still has %d allocations",
		    vdi_vbuf_get_inuse(dev, dev->wvzones));
		vdi_vbuf_print_use_points(dev, dev->wvzones);
	}
	if (dev->smsg_self->len > 0)
		VDI_PROFILE("dev->smsg_self length: %d",
		    dev->smsg_self->len);
	if (dev->mpmsg_self->len > 0)
		VDI_PROFILE("dev->mpmsg_self length: %d",
		    dev->mpmsg_self->len);
	if (dev->async_recvs->len > 0)
		VDI_PROFILE("dev->async_recvs length: %d",
		    dev->async_recvs->len);
	if (dev->prof_commany > 0)
		VDI_PROFILE("dev->prof_commany: %d", dev->prof_commany);
#endif

	vdi_vbuf_destroy(dev, dev->vzones);
	vdi_vbuf_destroy(dev, dev->wvzones);

	/* Destroy the barrier. */
	vdi_dereg_mem(dev, &dev->barrhnd);
	free(dev->barr);

	vdi_uninit_mem(dev);

	uck_ll_free(dev->mp_queue);
	uck_ll_free(dev->mpmsg_self);
	uck_ll_free(dev->async_recvs);
	uck_ll_free(dev->smsg_self);
	bitmap_destroy(dev->comm_async_pend);

	pthread_mutex_destroy(&dev->poll_mut);
	pthread_cond_destroy(&dev->poll_cond);

	VAPI_RET(VAPI_dealloc_pd(dev->hca.hnd, dev->pd), ret);
	if (VDI_VAPI_FAILED(ret))
		VDI_VAPI_LOG(ret, "Could not destroy PD");

	/* unregister completion handler */
	VAPI(EVAPI_clear_comp_eventh(dev->hca.hnd, dev->comphnd));

	/* unregister async handler */
	VAPI(EVAPI_clear_async_event_handler(dev->hca.hnd, dev->asynchnd));

	VAPI_RET(VAPI_destroy_cq(dev->hca.hnd, dev->cq), ret);
	if (VDI_VAPI_FAILED(ret))
		VDI_VAPI_LOG(ret, "Could not destroy CQ");

	VAPI_RET(EVAPI_release_hca_hndl(dev->hca.hnd), ret);
	if (VDI_VAPI_FAILED(ret)) {
		VDI_VAPI_LOG(ret, "Failed to release HCA handle");
		return VDI_RET_ERR_INTERNAL;
	}

	if (dev->flags & VDI_DEV_FLAG_HCAOPENED) {
		VAPI_RET(EVAPI_close_hca(dev->hca.ids[0]), ret);
		if (VDI_VAPI_FAILED(ret)) {
			VDI_VAPI_LOG(ret, "Failed to close HCA");
			return VDI_RET_ERR_INTERNAL;
		}
	}

	free(dev->hca.ids);
	free(dev->cfg);

	return VDI_RET_OK;
}

void
vdi_destroy(vdidev_t dev)
{

	free(dev);
}
