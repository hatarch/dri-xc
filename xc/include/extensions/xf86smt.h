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

#ifndef _XF86SMT_H_
#define _XF86SMT_H_

#include <X11/Xfuncproto.h>

#define X_XF86SmtQueryVersion		0
#define X_XF86SmtInit                   1
#define X_XF86SmtOpen                   2

				/* The XF86SmtBufferEmptyEvent *MUST* be
                                   the first event, because the Xtranssmt.c
                                   file does not get this information and
                                   assumes that event 0 is
                                   XF86SmtBufferEmptyEvent. */
#define XF86SmtBufferEmptyEvent         0 /* WARNING: MUST BE FIRST */
#define XF86SmtNumberEvents		1

#define XF86SmtClientNotLocal		0 /* Client not on local machine */
#define XF86SmtNoInit                   1 /* Open called before Init     */
#define XF86SmtNumberErrors		2

#ifndef _XF86SMT_SERVER_

_XFUNCPROTOBEGIN

Bool XF86SmtQueryVersion(
#if NeedFunctionPrototypes
    Display*		/* dpy */,
    int*		/* majorVersion */,
    int*		/* minorVersion */
#endif
);

Bool XF86SmtQueryExtension(
#if NeedFunctionPrototypes
    Display*		/* dpy */,
    int*		/* event_base */,
    int*		/* error_base */
#endif
);

Bool XF86SmtUseExtension(
#if NeedFunctionPrototypes
    Display*		/* dpy */,
    int*		/* majorVersion */,
    int*		/* minorVersion */
#endif
);

Bool XF86SmtInit(
#if NeedFunctionPrototypes
    Display*		/* dpy */,
    int                 /* eventBase */,
    int                 /* errorBase */,
    int                 /* request_size */,
    int*                /* grant_size */,
    char**              /* buf */,
    XtransSmtSrv**      /* server */
#endif
);

Bool XF86SmtOpen(
#if NeedFunctionPrototypes
    Display*		/* dpy */,
    char*               /* buf */,
    XtransSmtSrv*       /* server */
#endif
);

void XF86SmtDetach(
#if NeedFunctionPrototypes
    XtransConnInfo      /* trans_conn */
#endif
);

_XFUNCPROTOEND

#endif

#endif
