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
 * Author: Rickard E. (Rik) Faith <faith@cs.unc.edu>
 */

/* THIS IS NOT AN X CONSORTIUM STANDARD */

#include <sys/types.h>
#include <errno.h>
#ifndef Lynx
#include <sys/ipc.h>
#include <sys/shm.h>
#else
#include <ipc.h>
#include <shm.h>
#endif
#define NEED_REPLIES
#define NEED_EVENTS
#include "X.h"
#include "Xproto.h"
#include "misc.h"
#include "dixstruct.h"
#include "extnsionst.h"
#include "colormapst.h"
#include "cursorstr.h"
#include "scrnintstr.h"
#include "servermd.h"
#define _XF86SMT_SERVER_
#include "xf86smt.h"
#include "xf86smtstr.h"
#include "Xtrans.h"
#include "osdep.h"

#ifdef EXTMODULE
#include "xf86_ansic.h"
#endif

static int          XF86SmtErrorBase;
static int          XF86SmtEventBase;
static int          XF86SmtServerAreaId = -1;
XtransSmtSrv        *XF86SmtServerArea  = NULL;
RESTYPE             XF86SmtSegType;

#if 0
static int          XF86SmtGeneration = 0;
static int          XF86SmtClientPrivateIndex;
#endif

extern void XFree86SMTExtensionInit(void);
extern void XFree86SMTWriteBufferEmptyEvent(ClientPtr client,
					    int sequenceNumber);

static DISPATCH_PROC(ProcXF86SMTDispatch);
static DISPATCH_PROC(ProcXF86SMTQueryVersion);
static DISPATCH_PROC(ProcXF86SMTInit);
static DISPATCH_PROC(ProcXF86SMTOpen);
static DISPATCH_PROC(SProcXF86SMTDispatch);

static void XF86SMTResetProc (ExtensionEntry *extEntry)
{
    if (XF86SmtServerArea) {
	if (shmctl(XF86SmtServerAreaId, IPC_RMID, NULL))
	    ErrorF("RMID failed, errno = %d\n", errno);
	if (shmdt(XF86SmtServerArea))
	    ErrorF("shmdt failed, errno = %d\n", errno);
	XF86SmtServerAreaId = -1;
	XF86SmtServerArea   = NULL;
    }

    ErrorF("******************* SMT RESET ********************\n");
}

static int XF86SMTDetachSegment(pointer value, XID shmseg)
{
    void           *shmbuf    = (void *)value;
    ErrorF("******************* SMT DETACH ********************\n");

    if (shmbuf && shmbuf != (void *)(-1)) shmdt(shmbuf);
    return 0;
}

void XFree86SMTExtensionInit(void)
{
    ExtensionEntry* extEntry;
    struct shmid_ds buf;

    XF86SmtServerAreaId = shmget(IPC_PRIVATE, sizeof(*XF86SmtServerArea),
				 IPC_CREAT);
    if (XF86SmtServerAreaId == -1) {
	ErrorF("****************** SMT Extension Initialized **********\n");
	return;
    }
    
    shmctl(XF86SmtServerAreaId, IPC_STAT, &buf);
    buf.shm_perm.mode = 0644;
    shmctl(XF86SmtServerAreaId, IPC_SET, &buf);

    XF86SmtServerArea = shmat(XF86SmtServerAreaId, 0, SHM_RND);
    if (XF86SmtServerArea == (void *)(-1)) {
	ErrorF("****************** SMT Extension Initialized **********\n");
	shmctl(XF86SmtServerAreaId, IPC_RMID, NULL);
	XF86SmtServerAreaId = -1;
	XF86SmtServerArea   = NULL;
	return;
    }
    
    XF86SmtSegType = CreateNewResourceType(XF86SMTDetachSegment);
    if (XF86SmtSegType
	&& (extEntry = AddExtension(XF86SMTNAME,
				    XF86SmtNumberEvents,
				    XF86SmtNumberErrors,
				    ProcXF86SMTDispatch,
				    SProcXF86SMTDispatch,
				    XF86SMTResetProc,
				    StandardMinorOpcode))) {
	XF86SmtErrorBase = extEntry->errorBase;
	XF86SmtEventBase = extEntry->eventBase;
	ErrorF("****************** SMT Extension Initialized **********\n");
    }
}

void XFree86SMTWriteBufferEmptyEvent(ClientPtr client, int sequenceNumber)
{
    xXF86SmtBufferEmptyEvent ev;
    
    ev.type           = XF86SmtEventBase + XF86SmtBufferEmptyEvent;
    ev.sequenceNumber = sequenceNumber;
    WriteEventsToClient(client, 1, (xEvent *)&ev);
				/* Cast to OsCommPtr for LBX #define. */
    FlushClient(client, (OsCommPtr)client->osPrivate, NULL, 0);
}

static int ProcXF86SMTQueryVersion(ClientPtr client)
{
    xXF86SmtQueryVersionReply rep;

    REQUEST_SIZE_MATCH(xXF86SmtQueryVersionReq);
    rep.type           = X_Reply;
    rep.length         = 0;
    rep.sequenceNumber = client->sequence;
    rep.majorVersion   = XF86SMT_MAJOR_VERSION;
    rep.minorVersion   = XF86SMT_MINOR_VERSION;

    WriteToClient(client, sizeof(xXF86SmtQueryVersionReply), (char *)&rep);
    return client->noClientException;
}

static int ProcXF86SMTInit(ClientPtr client)
{
    xXF86SmtInitReply rep;
    struct shmid_ds   buf;
    XtransConnInfo    trans_conn = ((OsCommPtr)client->osPrivate)->trans_conn;
    REQUEST(xXF86SmtInitReq);

    REQUEST_SIZE_MATCH(xXF86SmtInitReq);
    rep.type           = X_Reply;
    rep.length         = 0;
    rep.sequenceNumber = client->sequence;
    rep.size           = stuff->size;
    rep.shmid          = shmget(IPC_PRIVATE, rep.size, IPC_CREAT);
    rep.serverid       = XF86SmtServerAreaId;

    ErrorF("********** Got %d, errno = %d, size = %d\n",
	   rep.shmid, errno, rep.size);
    if (rep.shmid == -1) return BadAlloc;

    shmctl(rep.shmid, IPC_STAT, &buf);
    rep.size           = buf.shm_segsz;
    buf.shm_perm.uid   = stuff->uid;
    buf.shm_perm.mode  = 0600;
    shmctl(rep.shmid, IPC_SET, &buf);

    if (_XSERVTransSmtInit(trans_conn, buf.shm_segsz, rep.shmid, client)) {
	shmctl(rep.shmid, IPC_RMID, NULL);
	return BadAlloc;
    }
    
    WriteToClient(client, sizeof(xXF86SmtInitReply), (char *)&rep);
    return client->noClientException;
}

static int ProcXF86SMTOpen(ClientPtr client)
{
    xXF86SmtOpenReply rep;
    XtransConnInfo    trans_conn = ((OsCommPtr)client->osPrivate)->trans_conn;
    int               shmid      = _XSERVTransSmtGetClientId(trans_conn);
    void              *shmbuf;

    REQUEST_SIZE_MATCH(xXF86SmtOpenReq);
    rep.type           = X_Reply;
    rep.length         = 0;
    rep.sequenceNumber = client->sequence;

    shmbuf = shmat(shmid, 0, SHM_RND);
    shmctl(shmid, IPC_RMID, NULL);
    if (shmbuf == (void *)(-1) || _XSERVTransSmtOpen(trans_conn, shmbuf)) {
	if (shmbuf != (void *)(-1)) shmdt(shmbuf);
	return BadAlloc;
    }

    AddResource(FakeClientID(client->index), XF86SmtSegType, (pointer)shmbuf);
    WriteToClient(client, sizeof(xXF86SmtOpenReply), (char *)&rep);
    return client->noClientException;
}

static int SProcXF86SMTDispatch (ClientPtr client)
{
   return XF86SmtErrorBase + XF86SmtClientNotLocal;
}

static int ProcXF86SMTDispatch (ClientPtr client)
{
    REQUEST(xReq);
    
    if (!LocalClient(client))
	return XF86SmtErrorBase + XF86SmtClientNotLocal;

    switch (stuff->data){
    case X_XF86SmtQueryVersion: return ProcXF86SMTQueryVersion(client);
    case X_XF86SmtInit:         return ProcXF86SMTInit(client);
    case X_XF86SmtOpen:         return ProcXF86SMTOpen(client);
    default:
	return BadRequest;
    }
}

#ifdef EXTMODULE
void XFree86SMTRegister()
{
  XSMTEventBase = &SMTEventBase; 
}
#endif
