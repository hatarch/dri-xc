/* $XFree86$ */
/*
 * Copyright 2000 Precision Insight, Inc., Cedar Park, Texas.
 * All rights reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 * 
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 * 
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR ANY CLAIM, DAMAGES OR
 * OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
 * ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 *
 * Author: Rickard E. (Rik) Faith <faith@precisioninsight.com>
 *
 * NOTE: This file provides support for client-side access of the SMT
 * protocol.  This support has to be available to libX11 so that the SMT
 * connection can be brought up transparently for all connections (i.e.,
 * even though this is a protocol "extension", it should not have to be
 * linked into each application specially).
 */

/* THIS IS NOT AN X CONSORTIUM STANDARD */

#include <sys/types.h>
#ifndef Lynx
#include <sys/ipc.h>
#include <sys/shm.h>
#else
#include <ipc.h>
#include <shm.h>
#endif
#define NEED_EVENTS
#define NEED_REPLIES
#include "Xlibint.h"
#include <X11/Xtrans.h>
#include "xf86smtstr.h"
#include "Xext.h"
#include "extutil.h"

static XExtensionInfo _xf86smt_info_data;
static XExtensionInfo *xf86smt_info = &_xf86smt_info_data;
static char *xf86smt_extension_name = XF86SMTNAME;

#define XF86SmtCheckExtension(dpy,i,val) \
  XextCheckExtension (dpy, i, xf86smt_extension_name, val)



				/* Private Utility Routines */

static int close_display(Display *, XExtCodes *);
static /* const */ XExtensionHooks xf86smt_extension_hooks = {
    NULL,				/* create_gc */
    NULL,				/* copy_gc */
    NULL,				/* flush_gc */
    NULL,				/* free_gc */
    NULL,				/* create_font */
    NULL,				/* free_font */
    close_display,			/* close_display */
    NULL,				/* wire_to_event */
    NULL,				/* event_to_wire */
    NULL,				/* error */
    NULL,				/* error_string */
};

static XEXT_GENERATE_FIND_DISPLAY (find_display, xf86smt_info, 
				   xf86smt_extension_name, 
				   &xf86smt_extension_hooks, 
				   0, NULL)

static XEXT_GENERATE_CLOSE_DISPLAY (close_display, xf86smt_info)



				/* Public XFree86-SMT Extension Routines */

Bool XF86SmtQueryExtension(Display *dpy, int *event_basep, int *error_basep)
{
    XExtDisplayInfo *info = find_display(dpy);

    if (XextHasExtension(info)) {
	if (event_basep) *event_basep = info->codes->first_event;
	if (error_basep) *error_basep = info->codes->first_error;
	return True;
    } else {
	return False;
    }
}

Bool XF86SmtQueryVersion(Display *dpy, int *majorVersion, int *minorVersion)
{
    XExtDisplayInfo           *info = find_display(dpy);
    xXF86SmtQueryVersionReply rep;
    xXF86SmtQueryVersionReq   *req;

    XF86SmtCheckExtension(dpy, info, False);
    LockDisplay(dpy);
    
    GetReq(XF86SmtQueryVersion, req);
    req->reqType = info->codes->major_opcode;
    req->smtReqType = X_XF86SmtQueryVersion;
    if (!_XReply(dpy, (xReply *)&rep, 0, xFalse)) {
	UnlockDisplay(dpy);
	SyncHandle();
	return False;
    }
    if (majorVersion) *majorVersion = rep.majorVersion;
    if (minorVersion) *minorVersion = rep.minorVersion;
    
    UnlockDisplay(dpy);
    SyncHandle();
    return True;
}

#include <stdio.h>

Bool XF86SmtUseExtension(Display *dpy, int *majorVersion, int *minorVersion)
{
    char         *size;
    int          majorV;
    int          minorV;
    int          grant;
    char         *buf;
    XtransSmtSrv *server;
    int          eventBase;
    int          errorBase;
				/* Determine if SMT is requested */
    if (!(size = getenv("XF86SMT")))                           return False;

				/* Determine if SMT if available */
    if (!XF86SmtQueryExtension(dpy, &eventBase, &errorBase))   return False;
    if (!XF86SmtQueryVersion(dpy, &majorV, &minorV))           return False;

				/* Determine is versions match   */
    if (majorV != 1)                                           return False;

    

				/* Switch from local transport to SMT */
    fprintf(stderr, "Calling XF86SmtOpen =================================\n");
    if (!XF86SmtOpen(dpy, atoi(size), &grant, &buf, &server))  return False;
    fprintf(stderr, "Calling SmtStart %d %d ==============================\n",
	    eventBase, errorBase);
    if (_X11TransSmtStart(dpy->trans_conn, buf, grant, server,
			  eventBase, errorBase))               return False;
    fprintf(stderr, "Finished calling SmtStart   =========================\n");

    if (majorVersion) *majorVersion = majorV;
    if (minorVersion) *minorVersion = minorV;
    return True;
}

Bool XF86SmtOpen(Display *dpy, int request_size, int *grant_size, char **buf,
		 XtransSmtSrv **server)
{
    XExtDisplayInfo   *info = find_display(dpy);
    xXF86SmtOpenReply rep;
    xXF86SmtOpenReq   *req;

    XF86SmtCheckExtension(dpy, info, False);
    LockDisplay(dpy);

    GetReq(XF86SmtOpen, req);
    req->reqType    = info->codes->major_opcode;
    req->smtReqType = X_XF86SmtOpen;
    req->size       = request_size ? request_size : XF86SMT_DEFAULT_SIZE;
    req->uid        = getuid();
    if (!_XReply(dpy, (xReply *)&rep, 0, xFalse)) {
	UnlockDisplay(dpy);
	SyncHandle();
	return False;
    }
    
    *buf        = shmat(rep.shmid, NULL, SHM_RND);
    *grant_size = rep.size;
    *server     = shmat(rep.serverid, NULL, SHM_RND | SHM_RDONLY);
#if 0
				/* FIXME: put this in after server-side
                                   resource tracking is working. */
    shmctl(rep.shmid, IPC_RMID, NULL);
#endif

    UnlockDisplay(dpy);
    SyncHandle();

    if (*buf == (void *)(-1) || *server == (void *)(-1)) {
	if (*buf != (void *)(-1))    shmdt(buf);
	if (*server != (void *)(-1)) shmdt(server);
	return False;
    }
    return True;
}

#if 0
Bool XF86SmtLockPixmap(Display *dpy, int screen, Pixmap pixmap, void **addr)
{
  XExtDisplayInfo *info = find_display (dpy);
  xXF86SmtLockPixmapReply rep;
  xXF86SmtLockPixmapReq *req;

  XF86SmtCheckExtension (dpy, info, False);
  LockDisplay(dpy);
  GetReq(XF86SmtLockPixmap, req);
  req->reqType = info->codes->major_opcode;
  req->smtReqType = X_XF86SmtLockPixmap;
  req->screen=screen;
  req->pixmap=pixmap;
  if (!_XReply(dpy, (xReply *)&rep, 0, xFalse)) {
    UnlockDisplay(dpy);
    SyncHandle();
    return False;
  }
  *addr=(void*)rep.addr;
  UnlockDisplay(dpy);
  SyncHandle();
  return True;
}

Bool XF86SmtUnlockPixmap(Display *dpy, int screen, Pixmap pixmap)
{
  XExtDisplayInfo *info = find_display(dpy);
  xXF86SmtUnlockPixmapReq *req;

  XF86SmtCheckExtension (dpy, info, False);
  LockDisplay(dpy);
  GetReq(XF86SmtUnlockPixmap, req);
  req->reqType = info->codes->major_opcode;
  req->smtReqType = X_XF86SmtUnlockPixmap;
  req->screen=screen;
  req->pixmap=pixmap;
  UnlockDisplay(dpy);
  SyncHandle();
  return True;
}

Bool XF86SmtUnlockAllPixmaps(Display *dpy)
{
  XExtDisplayInfo *info = find_display(dpy);
  xXF86SmtUnlockAllPixmapsReq *req;

  XF86SmtCheckExtension (dpy, info, False);
  LockDisplay(dpy);
  GetReq(XF86SmtUnlockAllPixmaps, req);
  req->reqType = info->codes->major_opcode;
  req->smtReqType = X_XF86SmtUnlockAllPixmaps;
  UnlockDisplay(dpy);
  SyncHandle();
  return True;
}

Bool XF86SmtSetCopyMode(Display *dpy, int screen, int mode)
{
  XExtDisplayInfo *info = find_display(dpy);
  xXF86SmtSetCopyModeReq *req;

  XF86SmtCheckExtension (dpy, info, False);
  LockDisplay(dpy);
  GetReq(XF86SmtSetCopyMode, req);
  req->reqType = info->codes->major_opcode;
  req->smtReqType = X_XF86SmtSetCopyMode;
  req->screen = screen;
  req->CopyMode = mode;
  UnlockDisplay(dpy);
  SyncHandle();
  return True;
}

Bool XF86SmtSetPixelStride(Display *dpy, int screen, int stride)
{
  XExtDisplayInfo *info = find_display(dpy);
  xXF86SmtSetPixelStrideReq *req;

  XF86SmtCheckExtension (dpy, info, False);
  LockDisplay(dpy);
  GetReq(XF86SmtSetPixelStride, req);
  req->reqType = info->codes->major_opcode;
  req->smtReqType = X_XF86SmtSetPixelStride;
  req->screen = screen;
  req->PixelStride = stride;
  UnlockDisplay(dpy);
  SyncHandle();
  return True;
}
#endif
