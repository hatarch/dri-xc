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
 *   Rickard E. Faith <faith@precisioninsight.com>
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *
 */

#ifndef _R128_DRI_
#define _R128_DRI_

#include <xf86drm.h>


typedef struct {
    drmHandle     registerHandle;
    drmSize       registerSize;
    drmHandle     agpHandle;
    drmSize       agpSize;

    int           deviceID;
    int           width;
    int           height;
    int           depth;
    int           bpp;

    int           fbX;
    int           fbY;
    int           backX;
    int           backY;
    int           depthX;
    int           depthY;
    int           textureX;
    int           textureY;
    int           textureSize;

    int           CCEMode;
    int           CCEFifoSize;

    unsigned long ringStart;
    int           ringSize;
    int           ringWrite;
    unsigned long ringReadOffset;
} R128DRIRec, *R128DRIPtr;

#endif
