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

#ifndef _XF86SMTSTR_H_
#define _XF86SMTSTR_H_

#include "xf86smt.h"

#define XF86SMTNAME             "XFree86-SMT"

#define XF86SMT_MAJOR_VERSION	1	/* current version numbers */
#define XF86SMT_MINOR_VERSION	0
#define XF86SMT_DEFAULT_SIZE    (256 * 1024)
#define XF86SMT_CLIENT_MIN      (64 * 1024)
#define XF86SMT_CLIENT_MAX      XF86SMT_DEFAULT_SIZE
#define XF86SMT_GLOBAL_MAX      (XF86SMT_DEFAULT_SIZE * 4)


typedef struct _XF86SmtQueryVersion {
    CARD8	reqType;		/* always SmtReqCode             */
    CARD8	smtReqType;		/* always X_XF86SmtQueryVersion  */
    CARD16	length B16;
} xXF86SmtQueryVersionReq;
#define sz_xXF86SmtQueryVersionReq	4

typedef struct {
    BYTE	type;			/* X_Reply                       */
    BOOL	pad1;
    CARD16	sequenceNumber B16;
    CARD32	length B32;
    CARD16	majorVersion B16;	/* major version of Smt protocol */
    CARD16	minorVersion B16;	/* minor version of Smt protocol */
    CARD32	pad2 B32;
    CARD32	pad3 B32;
    CARD32	pad4 B32;
    CARD32	pad5 B32;
    CARD32	pad6 B32;
} xXF86SmtQueryVersionReply;
#define sz_xXF86SmtQueryVersionReply	32


typedef struct _XF86SmtInit {
    CARD8	reqType;		/* always SmtReqCode             */
    CARD8	smtReqType;		/* always X_XF86SmtInit          */
    CARD16	length B16;
    CARD32      size B32;	        /* requested size, in bytes      */
    CARD32      uid B32;	        /* uid of requesting process     */
} xXF86SmtInitReq;
#define sz_xXF86SmtInitReq              12

typedef struct {
    BYTE	type;			/* X_Reply                       */
    BOOL	pad1;
    CARD16	sequenceNumber B16;
    CARD32	length B32;
    CARD32      size B32;	        /* granted size, in bytes        */
    CARD32	shmid B32;	        /* id of shared-memory segment   */
    CARD32	serverid B32;	        /* id of server's segment        */
    CARD32	pad3 B32;
    CARD32	pad4 B32;
    CARD32	pad5 B32;
} xXF86SmtInitReply;
#define sz_xXF86SmtInitReply            32


typedef struct _XF86SmtOpen {
    CARD8	reqType;		/* always SmtReqCode             */
    CARD8	smtReqType;		/* always X_XF86SmtOpen          */
    CARD16	length B16;
    CARD32      size B32;	        /* requested size, in bytes      */
} xXF86SmtOpenReq;
#define sz_xXF86SmtOpenReq              8

typedef struct {
    BYTE	type;			/* X_Reply                       */
    BOOL	pad1;
    CARD16	sequenceNumber B16;
    CARD32	length B32;
    CARD32	pad2 B32;
    CARD32      pad3 B32;
    CARD32	pad4 B32;
    CARD32	pad5 B32;
    CARD32	pad6 B32;
    CARD32	pad7 B32;
} xXF86SmtOpenReply;
#define sz_xXF86SmtOpenReply            32


				/* If you change this, visit Xtranssmt.c,
                                   where a stub structure is used to avoid
                                   violating X's data hiding.  Also, we
                                   assume that XF86SmtBufferEmptyEvent is
                                   zero, again for data hiding reasons. */
typedef struct _XF86SmtBufferEmpty {
    BYTE        type;		        /* always eventBase */
    BYTE        pad1;
    CARD16      sequenceNumber B16;
    CARD32	length B32;
    CARD32      pad2 B32;
    CARD32      pad3 B32;
    CARD32      pad4 B32;
    CARD32      pad5 B32;
    CARD32      pad6 B32;
    CARD32      pad7 B32;
} xXF86SmtBufferEmptyEvent;
#define sz_xXF86SmtBufferEmptyEvent     32

#endif
