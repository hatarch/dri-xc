/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __TDFX_STATE_H__
#define __TDFX_STATE_H__

#ifdef GLX_DIRECT_RENDERING

#include "context.h"
#include "tdfx_context.h"

extern void tdfxDDInitStateFuncs( GLcontext *ctx );

extern void tdfxDDUpdateHwState( GLcontext *ctx );

extern void tdfxInitState( tdfxContextPtr fxMesa );

extern void tdfxUpdateClipping( GLcontext *ctx );

#endif
#endif
