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
#include "dixstruct.h"
#include "extnsionst.h"
#define _XF86SMT_SERVER_
#include "xf86smt.h"
#include "xf86smtstr.h"
#include "Xtrans.h"
#include "osdep.h"
#include "globals.h"

typedef struct {
    int             id;
    int             size;
    void            *buf;
} XF86SmtResourceRec;

static int          XF86SmtErrorBase;
static int          XF86SmtEventBase;
static int          XF86SmtServerAreaId = -1;
static CARD32       XF86SmtGlobalUse    = 0;
XtransSmtSrv        *XF86SmtServerArea  = NULL;
RESTYPE             XF86SmtSegType;

extern void XFree86SMTExtensionInit(void);
extern void XFree86SMTWriteBufferEmptyEvent(ClientPtr client,
					    int sequenceNumber);

static DISPATCH_PROC(ProcXF86SMTDispatch);
static DISPATCH_PROC(ProcXF86SMTQueryVersion);
static DISPATCH_PROC(ProcXF86SMTInit);
static DISPATCH_PROC(ProcXF86SMTOpen);
static DISPATCH_PROC(SProcXF86SMTDispatch);

/* Reset all SMT resources. */
static void XF86SMTResetProc(ExtensionEntry *extEntry)
{
    if (XF86SmtServerArea) {
	shmctl(XF86SmtServerAreaId, IPC_RMID, NULL);
	shmdt(XF86SmtServerArea);
	XF86SmtServerAreaId = -1;
	XF86SmtServerArea   = NULL;
    }
}

/* Detach from our segment when the client dies.  Mark the segment as
   destroyed again, in case a rogue client undid the mark. */
static int XF86SMTDetachSegment(pointer value, XID shmseg)
{
    XF86SmtResourceRec *res = value;

    if (res->id != -1)                        shmctl(res->id, IPC_RMID, NULL);
    if (res->buf && res->buf != (void *)(-1)) shmdt(res->buf);
    XF86SmtGlobalUse -= res->size;
    return 0;
}

/* Initialize SMT resources. */
void XFree86SMTExtensionInit(void)
{
    ExtensionEntry* extEntry;
    struct shmid_ds buf;

    XF86SmtServerAreaId = shmget(IPC_PRIVATE, sizeof(*XF86SmtServerArea),
				 IPC_CREAT);
    if (XF86SmtServerAreaId == -1) return;

				/* Make world readable */
    shmctl(XF86SmtServerAreaId, IPC_STAT, &buf);
    buf.shm_perm.mode = 0644;
    shmctl(XF86SmtServerAreaId, IPC_SET, &buf);

				/* Map server's area */
    XF86SmtServerArea = shmat(XF86SmtServerAreaId, 0, SHM_RND);
    if (XF86SmtServerArea == (void *)(-1)) {
	shmctl(XF86SmtServerAreaId, IPC_RMID, NULL);
	XF86SmtServerAreaId = -1;
	XF86SmtServerArea   = NULL;
	return;
    }

				/* Set limits, if not in XF86Config */
    if (!XF86SmtGlobalMax) XF86SmtGlobalMax = XF86SMT_GLOBAL_MAX;
    if (!XF86SmtClientMin) XF86SmtClientMin = XF86SMT_CLIENT_MIN;
    if (!XF86SmtClientMax) XF86SmtClientMax = XF86SMT_CLIENT_MAX;

				/* Manage client's area */
    XF86SmtSegType = CreateNewResourceType(XF86SMTDetachSegment);

				/* Add extension */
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
	ErrorF("SMT: %dkB global; %dkB client min; %dkB client max\n",
	       XF86SmtGlobalMax/1024,
	       XF86SmtClientMin/1024,
	       XF86SmtClientMax/1024);
    }
}

/* The client will sometimes set a flag requesting that an event be sent
   when the server has read all (or part) of the buffer.  This routine
   sends that event.  It is called in Xtranssmt.c, but is included here to
   honor some X data-hiding conventions. */
void XFree86SMTWriteBufferEmptyEvent(ClientPtr client, int sequenceNumber)
{
    xXF86SmtBufferEmptyEvent ev;
    
    ev.type           = XF86SmtEventBase + XF86SmtBufferEmptyEvent;
    ev.sequenceNumber = sequenceNumber;
    WriteEventsToClient(client, 1, (xEvent *)&ev);
				/* Cast to OsCommPtr for LBX #define. */
    FlushClient(client, (OsCommPtr)client->osPrivate, NULL, 0);
}

/* Return version information. */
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

/* Activating SMT requires that the client:
   1) call XF86SMTInit to initialize the shared-memory segment,
   2) attach to the segment, and
   3) call XF86SMTOpen to tell the server to start using SMT.

   ProcXF86SMTInit performs SMT setup, but does not start using it for
   transport. */
static int ProcXF86SMTInit(ClientPtr client)
{
    xXF86SmtInitReply  rep;
    struct shmid_ds    buf;
    XtransConnInfo     trans_conn = ((OsCommPtr)client->osPrivate)->trans_conn;
    XF86SmtResourceRec *res;
    XID                id;
    int                size;
    REQUEST(xXF86SmtInitReq);

    REQUEST_SIZE_MATCH(xXF86SmtInitReq);
    
    if (!(res = xalloc(sizeof(*res)))) return BadAlloc;

				/* Restrict range of possible sizes */
    size = stuff->size ? stuff->size : XF86SMT_DEFAULT_SIZE;
    if (XF86SmtClientMin && size < XF86SmtClientMin) size = XF86SmtClientMin;
    if (XF86SmtClientMax && size > XF86SmtClientMax) size = XF86SmtClientMax;
    if (XF86SmtGlobalMax && XF86SmtGlobalUse + size > XF86SmtGlobalMax)
	return XF86SmtErrorBase + XF86SmtNoMemory;
    
    rep.type           = X_Reply;
    rep.length         = 0;
    rep.sequenceNumber = client->sequence;
    rep.size           = size;
    rep.shmid          = shmget(IPC_PRIVATE, rep.size, IPC_CREAT);
    rep.serverid       = XF86SmtServerAreaId;

    if (rep.shmid == -1) {
	xfree(res);
	return BadAlloc;
    }

				/* Do resource management */
    res->id    = rep.shmid;
    res->size  = size;
    res->buf   = NULL;
    id         = FakeClientID(client->index);
    AddResource(id, XF86SmtSegType, (pointer)res);

    XF86SmtGlobalUse += res->size;

				/* Make client's area owned and readable
                                   only by the client's uid */
    shmctl(rep.shmid, IPC_STAT, &buf);
    rep.size           = buf.shm_segsz;
    buf.shm_perm.uid   = stuff->uid;
    buf.shm_perm.mode  = 0600;
    shmctl(rep.shmid, IPC_SET, &buf);

				/* Low-level initialization */
    if (_XSERVTransSmtInit(trans_conn, buf.shm_segsz, rep.shmid, id, client)) {
	shmctl(rep.shmid, IPC_RMID, NULL);
	return BadAlloc;
    }
    
    WriteToClient(client, sizeof(xXF86SmtInitReply), (char *)&rep);
    return client->noClientException;
}

/* ProcXF86SMTOpen completes SMT setup and starts using it for transport. */
static int ProcXF86SMTOpen(ClientPtr client)
{
    xXF86SmtOpenReply  rep;
    XtransConnInfo     trans_conn = ((OsCommPtr)client->osPrivate)->trans_conn;
    XF86SmtResourceRec *res;
    XID                id         = _XSERVTransSmtGetClientId(trans_conn);

    REQUEST_SIZE_MATCH(xXF86SmtOpenReq);
    rep.type           = X_Reply;
    rep.length         = 0;
    rep.sequenceNumber = client->sequence;

    if (!(res = LookupIDByType(id, XF86SmtSegType)))
	return XF86SmtErrorBase + XF86SmtNoInit;

    res->buf = shmat(res->id, 0, SHM_RND);
    shmctl(res->id, IPC_RMID, NULL);
    if (res->buf == (void *)(-1) || _XSERVTransSmtOpen(trans_conn, res->buf)) {
	if (res->buf != (void *)(-1)) shmdt(res->buf);
	return BadAlloc;
    }

    WriteToClient(client, sizeof(xXF86SmtOpenReply), (char *)&rep);
    return client->noClientException;
}

/* SMT is only valid on the local machine -- fail all requests in a
   different byte order. */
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
