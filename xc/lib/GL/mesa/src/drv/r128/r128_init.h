/* $XFree86$ */
/**************************************************************************

Copyright 1999, 2000 ATI Technologies Inc. and Precision Insight, Inc.,
                                               Cedar Park, Texas. 
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
on the rights to use, copy, modify, merge, publish, distribute, sub
license, and/or sell copies of the Software, and to permit persons to whom
the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. IN NO EVENT SHALL
ATI, PRECISION INSIGHT AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *
 */

#ifndef _R128_INIT_H_
#define _R128_INIT_H_

#ifdef GLX_DIRECT_RENDERING

#include <X11/Xlibint.h>

#include "types.h"
#include "xmesaP.h"
#include "xf86drm.h"
#include "dri_tmm.h"
#include "dri_mesaint.h"

#include "r128_screen.h"
#include "r128_context.h"

/* NOTE: The vertex buffer code is currently unstable because of the
   switches between CCE and MMIO mode in the X server.  Fixing the X
   server to use the CCE should fix this problem.  So, for now, it is
   recommended that you do not use it. */

#define DEBUG                       1
#define USE_FAST_PATH               1
#define USE_VERTEX_BUFFERS          0
#define USE_AGP_TEXTURES            0
#define USE_RGB8_TEXTURES           0
#define FLUSH_VB_ON_STATE_CHANGE    1


#if DEBUG
#include <stdio.h>
#define R128_DEBUG(p) printf p
#endif

#endif
#endif /* _R128_INIT_H_ */
