/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __TDFX_DD_H__
#define __TDFX_DD_H__

#ifdef GLX_DIRECT_RENDERING

#include "context.h"

extern void tdfxDDInitExtensions( GLcontext *ctx );
extern void tdfxDDInitDriverFuncs( GLcontext *ctx );

#endif
#endif
