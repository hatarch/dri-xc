/*
 * Abstraction of the AGP GART interface.
 *
 * This version is for both Linux and FreeBSD.
 *
 * Copyright © 2000 VA Linux Systems, Inc.
 * Copyright © 2001 The XFree86 Project, Inc.
 */

/* $XFree86: xc/programs/Xserver/hw/xfree86/os-support/linux/lnx_agp.c,v 3.8 2001/11/26 19:02:02 dawes Exp $ */

#include "X.h"
#include "xf86.h"
#include "xf86Priv.h"
#include "xf86_OSlib.h"
#include "xf86OSpriv.h"

#ifndef AGP_DEVICE
#define AGP_DEVICE		"/dev/agpgart"
#endif
/* AGP page size is independent of the host page size. */
#ifndef AGP_PAGE_SIZE
#define AGP_PAGE_SIZE		4096
#endif
#define AGPGART_MAJOR_VERSION	0
#define AGPGART_MINOR_VERSION	99

#if defined(linux)
#include <asm/ioctl.h>
#include <linux/agpgart.h>
#elif defined(__FreeBSD__) || defined(__NetBSD__)
#include <sys/ioctl.h>
#include <sys/agpio.h>
#endif

#ifndef _AGP_EXTENDED_DEFINES
#include "agp_3_0_stuff.h"
#endif

static int gartFd = -1;
static int acquiredScreen = -1;
static Bool initDone = FALSE;
/*
 * Close /dev/agpgart.  This frees all associated memory allocated during
 * this server generation.
 */
Bool
xf86GARTCloseScreen(int screenNum)
{
	if(gartFd != -1) {
		close(gartFd);
		acquiredScreen = -1;
		gartFd = -1;
		initDone = FALSE;
	}
	return TRUE;
}

/*
 * Open /dev/agpgart.  Keep it open until xf86GARTCloseScreen is called.
 */
static Bool
GARTInit(int screenNum)
{
	struct _agp_info agpinf;

	if (initDone)
		return (gartFd != -1);

	initDone = TRUE;

	if (gartFd == -1)
		gartFd = open(AGP_DEVICE, O_RDWR, 0);
	else
		return FALSE;

	if (gartFd == -1) {
	    xf86DrvMsg(screenNum, X_ERROR,
		"GARTInit: Unable to open " AGP_DEVICE " (%s)\n",
		strerror(errno));
	    return FALSE;
	}

	xf86AcquireGART(-1);
	/* Check the kernel driver version. */
	if (ioctl(gartFd, AGPIOC_INFO, &agpinf) != 0) {
		xf86DrvMsg(screenNum, X_ERROR,
			"GARTInit: AGPIOC_INFO failed (%s)\n", strerror(errno));
		close(gartFd);
		gartFd = -1;
		return FALSE;
	}
	xf86ReleaseGART(-1);

#if defined(linux)
	/* Per Dave Jones, every effort will be made to keep the 
	 * agpgart interface backwards compatible, so allow all 
	 * future versions.
	 */
	if (
#if (AGPGART_MAJOR_VERSION > 0) /* quiet compiler */
	    agpinf.version.major < AGPGART_MAJOR_VERSION ||
#endif
	    (agpinf.version.major == AGPGART_MAJOR_VERSION &&
	     agpinf.version.minor < AGPGART_MINOR_VERSION)) {
		xf86DrvMsg(screenNum, X_ERROR,
			"GARTInit: Kernel agpgart driver version is not current"
			" (%d.%d vs %d.%d)\n",
			agpinf.version.major, agpinf.version.minor,
			AGPGART_MAJOR_VERSION, AGPGART_MINOR_VERSION);
		close(gartFd);
		gartFd = -1;
		return FALSE;
	}
#endif
	
	return TRUE;
}

Bool
xf86AgpGARTSupported()
{
	return GARTInit(-1);
}

AgpInfoPtr
xf86GetAGPInfo(int screenNum)
{
	struct _agp_info agpinf;
	AgpInfoPtr info;

	if (!GARTInit(screenNum))
		return NULL;


	if ((info = xcalloc(sizeof(AgpInfo), 1)) == NULL) {
		xf86DrvMsg(screenNum, X_ERROR,
			   "xf86GetAGPInfo: Failed to allocate AgpInfo\n");
		return NULL;
	}

	if (ioctl(gartFd, AGPIOC_INFO, &agpinf) != 0) {
		xf86DrvMsg(screenNum, X_ERROR,
			   "xf86GetAGPInfo: AGPIOC_INFO failed (%s)\n",
			   strerror(errno));
		return NULL;
	}

	info->bridgeId = agpinf.bridge_id;
	info->agpMode = agpinf.agp_mode;
	info->base = agpinf.aper_base;
	info->size = agpinf.aper_size;
	info->totalPages = agpinf.pg_total;
	info->systemPages = agpinf.pg_system;
	info->usedPages = agpinf.pg_used;

	return info;
}

/*
 * XXX If multiple screens can acquire the GART, should we have a reference
 * count instead of using acquiredScreen?
 */

Bool
xf86AcquireGART(int screenNum)
{
	if (screenNum != -1 && !GARTInit(screenNum))
		return FALSE;

	if (screenNum == -1 || acquiredScreen != screenNum) {
		if (ioctl(gartFd, AGPIOC_ACQUIRE, 0) != 0) {
			xf86DrvMsg(screenNum, X_WARNING,
				"xf86AcquireGART: AGPIOC_ACQUIRE failed (%s)\n",
				strerror(errno));
			return FALSE;
		}
		acquiredScreen = screenNum;
	}
	return TRUE;
}

Bool
xf86ReleaseGART(int screenNum)
{
	if (screenNum != -1 && !GARTInit(screenNum))
		return FALSE;

	if (acquiredScreen == screenNum) {
		/*
		 * The FreeBSD agp driver removes allocations on release.
		 * The Linux driver doesn't.  xf86ReleaseGART() is expected
		 * to give up access to the GART, but not to remove any
		 * allocations.
		 */
#if !defined(linux)
	    if (screenNum == -1)
#endif
	    {
		if (ioctl(gartFd, AGPIOC_RELEASE, 0) != 0) {
			xf86DrvMsg(screenNum, X_WARNING,
				"xf86ReleaseGART: AGPIOC_RELEASE failed (%s)\n",
				strerror(errno));
			return FALSE;
		}
		acquiredScreen = -1;
	    }
	    return TRUE;
	}
	return FALSE;
}

int
xf86AllocateGARTMemory(int screenNum, unsigned long size, int type,
			unsigned long *physical)
{
	struct _agp_allocate alloc;
	int pages;

	/*
	 * Allocates "size" bytes of GART memory (rounds up to the next
	 * page multiple) or type "type".  A handle (key) for the allocated
	 * memory is returned.  On error, the return value is -1.
	 */

	if (!GARTInit(screenNum) || acquiredScreen != screenNum)
		return -1;

	pages = (size / AGP_PAGE_SIZE);
	if (size % AGP_PAGE_SIZE != 0)
		pages++;

	/* XXX check for pages == 0? */

	alloc.pg_count = pages;
	alloc.type = type;

	if (ioctl(gartFd, AGPIOC_ALLOCATE, &alloc) != 0) {
		xf86DrvMsg(screenNum, X_WARNING, "xf86AllocateGARTMemory: "
			   "allocation of %d pages failed\n\t(%s)\n", pages,
			   strerror(errno));
		return -1;
	}

	if (physical)
		*physical = alloc.physical;

	return alloc.key;
}


/* Bind GART memory with "key" at "offset" */
Bool
xf86BindGARTMemory(int screenNum, int key, unsigned long offset)
{
	struct _agp_bind bind;
	int pageOffset;

	if (!GARTInit(screenNum) || acquiredScreen != screenNum)
		return FALSE;

	if (acquiredScreen != screenNum) {
		xf86DrvMsg(screenNum, X_ERROR,
		      "xf86BindGARTMemory: AGP not acquired by this screen\n");
		return FALSE;
	}

	if (offset % AGP_PAGE_SIZE != 0) {
		xf86DrvMsg(screenNum, X_WARNING, "xf86BindGARTMemory: "
			   "offset (0x%x) is not page-aligned (%d)\n",
			   offset, AGP_PAGE_SIZE);
		return FALSE;
	}
	pageOffset = offset / AGP_PAGE_SIZE;

	xf86DrvMsgVerb(screenNum, X_INFO, 3,
		       "xf86BindGARTMemory: bind key %d at 0x%08x "
		       "(pgoffset %d)\n", key, offset, pageOffset);

	bind.pg_start = pageOffset;
	bind.key = key;

	if (ioctl(gartFd, AGPIOC_BIND, &bind) != 0) {
		xf86DrvMsg(screenNum, X_WARNING, "xf86BindGARTMemory: "
			   "binding of gart memory with key %d\n"
			   "\tat offset 0x%x failed (%s)\n",
			   key, offset, strerror(errno));
		return FALSE;
	}

	return TRUE;
}


/* Unbind GART memory with "key" */
Bool
xf86UnbindGARTMemory(int screenNum, int key)
{
	struct _agp_unbind unbind;

	if (!GARTInit(screenNum) || acquiredScreen != screenNum)
		return FALSE;

	if (acquiredScreen != screenNum) {
		xf86DrvMsg(screenNum, X_ERROR,
		    "xf86UnbindGARTMemory: AGP not acquired by this screen\n");
		return FALSE;
	}

	unbind.priority = 0;
	unbind.key = key;

	if (ioctl(gartFd, AGPIOC_UNBIND, &unbind) != 0) {
		xf86DrvMsg(screenNum, X_WARNING, "xf86UnbindGARTMemory: "
			   "unbinding of gart memory with key %d "
			   "failed (%s)\n", key, strerror(errno));
		return FALSE;
	}

	xf86DrvMsgVerb(screenNum, X_INFO, 3,
		       "xf86UnbindGARTMemory: unbind key %d\n", key);

	return TRUE;
}


/* XXX Interface may change. */
Bool
xf86EnableAGP(int screenNum, CARD32 mode)
{
	agp_setup setup;

	if (!GARTInit(screenNum) || acquiredScreen != screenNum)
		return FALSE;

	setup.agp_mode = mode;
	if (ioctl(gartFd, AGPIOC_SETUP, &setup) != 0) {
		xf86DrvMsg(screenNum, X_WARNING, "xf86EnableAGP: "
			   "AGPIOC_SETUP with mode %d failed (%s)\n",
			   mode, strerror(errno));
		return FALSE;
	}

	return TRUE;
}

static agp_driver_info *agp_alloc_driver_info(int screenNum, int ctx)
{
	agp_query_request rq;
	agp_driver_info *drv;

	rq.ctx = ctx;

	if(ioctl(gartFd, AGPIOC_QUERY_SIZE, &rq) != 0) {
		xf86DrvMsg(screenNum, X_ERROR,
			   "xf86GetAGPInfoExtended: Failed to query "
			   "AgpExtInfo size\n");
		return NULL;
	}
	if ((drv = xcalloc(rq.size, 1)) == NULL) {
		xf86DrvMsg(screenNum, X_ERROR,
			   "xf86GetAGPInfoExtended: Failed to allocate "
			   "AgpExtInfo\n");
		return NULL;
	}
	return drv;
}

static int agp_copy_driver_info(int ctx, agp_driver_info *buffer)
{
	agp_query_request rq;
   
	rq.ctx = ctx;
	rq.buffer = (void *)buffer;
	if(ioctl(gartFd, AGPIOC_QUERY_CTX, &rq) != 0) {
		return errno;
	}
	return 0;
}

static void agp_fill_master(AgpMasterInfoPtr info, agp_master *master)
{
	info->agp_major_version = master->agp_major_version;
	info->agp_minor_version = master->agp_minor_version;
	info->master_pci_id = master->master_pci_id;
	info->num_requests_enqueue = master->num_requests_enqueue;
	info->calibration_cycle_ms = master->calibration_cycle_ms;
	info->max_bandwidth_bpp = master->max_bandwidth_bpp;
	info->num_trans_per_period = master->num_trans_per_period;
	info->max_requests = master->max_requests;
	info->payload_size = master->payload_size;
	info->flags = master->flags;
}

static void agp_fill_driver(AgpExtInfoPtr info, agp_driver_info *driver)
{
	info->driver_flags = driver->driver_flags;
	info->agp_major_version = driver->agp_major_version;
	info->agp_minor_version = driver->agp_minor_version;
	info->num_requests_enqueue = driver->num_requests_enqueue;
	info->calibration_cycle_ms = driver->calibration_cycle_ms;
	info->optimum_request_size = driver->optimum_request_size;
	info->max_bandwidth_bpp = driver->max_bandwidth_bpp;
	info->iso_latency_in_periods = driver->iso_latency_in_periods;
	info->num_trans_per_period = driver->num_trans_per_period;
	info->payload_size = driver->payload_size;
	info->target_pci_id = driver->target_pci_id;
	info->target_flags = driver->target_flags;
	info->aper_base = driver->aper_base;
	info->aper_size = driver->aper_size;
	info->agp_page_shift = driver->agp_page_shift;
	info->agp_page_mask = driver->agp_page_mask;
	info->alloc_page_shift = driver->alloc_page_shift;
	info->alloc_page_mask = driver->alloc_page_mask;
	info->max_system_pages = driver->max_system_pages;
	info->current_memory = driver->current_memory;
	info->num_masters = driver->num_masters;
	info->context_id = driver->context_id;
}

static AgpExtInfoPtr parse_extended_info(int screenNum, agp_driver_info *kinfo)
{
	AgpExtInfoPtr info = xcalloc(sizeof(AgpExtInfo), 1);
	AgpMasterInfoPtr master = NULL;
	agp_master *m_info;
	int i, length;
	if(!info) {
		xf86DrvMsg(screenNum, X_ERROR,
			   "xf86GetAGPInfoExtended: Failed to allocate "
			   "AgpExtInfo\n");
		xfree(kinfo);
		return NULL;
	}
	if(kinfo->num_masters) {
		master = xcalloc(sizeof(AgpExtInfo), kinfo->num_masters);
		if(!master) {
			xf86DrvMsg(screenNum, X_ERROR,
				   "xf86GetAGPInfoExtended: Failed to "
				   "allocate AgpExtInfo\n");
			xfree(kinfo);
			xfree(info);
			return NULL;
		}
	}

	agp_fill_driver(info, kinfo);

	length = strlen(kinfo->driver_name);
	info->driver_name = xcalloc(length + 1, 1);
	if(!info->driver_name) {
		xf86DrvMsg(screenNum, X_ERROR,
			   "xf86GetAGPInfoExtended: Failed to "
			   "allocate AgpExtInfo\n");
		xfree(master);
		xfree(kinfo);
		xfree(info);
		return NULL;
	}
	strcpy(info->driver_name, kinfo->driver_name);
	m_info = kinfo->masters;
	for(i = 0; i < kinfo->num_masters; i++) {
		agp_fill_master(master, m_info);
		master++;
		m_info++;
	}
	xfree(kinfo);
	return info;
}

AgpExtInfoPtr xf86GetAGPInfoExtended(int screenNum)
{
	agp_driver_info *drv;
	AgpExtInfoPtr info;
	int ret;
	
	drv = agp_alloc_driver_info(screenNum, 0);
	if(!drv) return NULL;
	ret = agp_copy_driver_info(0, drv);
	if(ret != 0) {
		xf86DrvMsg(screenNum, X_ERROR,
			   "xf86GetAGPInfoExtended: Failed to copy over "
			   "AgpExtInfo from kernel.\n");
	}
	info = parse_extended_info(screenNum, drv);
	return info;
}
