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
 */

/* THIS IS NOT AN X CONSORTIUM STANDARD */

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

#ifdef EXTMODULE
#include "xf86_ansic.h"
#endif

static int XF86SmtErrorBase;
#if 0
static int XF86SmtGeneration = 0;
static int XF86SmtClientPrivateIndex;
#endif

static void XF86SMTResetProc(ExtensionEntry* extEntry);
extern void XFree86SMTExtensionInit(void);

static DISPATCH_PROC(ProcXF86SMTDispatch);
static DISPATCH_PROC(ProcXF86SMTQueryVersion);
static DISPATCH_PROC(SProcXF86SMTDispatch);

void XFree86SMTExtensionInit(void)
{
    ExtensionEntry* extEntry;

    if ((extEntry = AddExtension(XF86SMTNAME,
				XF86SmtNumberEvents,
				XF86SmtNumberErrors,
				ProcXF86SMTDispatch,
				SProcXF86SMTDispatch,
				XF86SMTResetProc,
				StandardMinorOpcode))) {
	XF86SmtErrorBase = extEntry->errorBase;
	ErrorF("****************** STM Extension Initialized **********\n");
    }
}

static void XF86SMTResetProc (ExtensionEntry *extEntry)
{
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
    return (client->noClientException);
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
    case X_XF86SmtQueryVersion:
	return ProcXF86SMTQueryVersion(client);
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
