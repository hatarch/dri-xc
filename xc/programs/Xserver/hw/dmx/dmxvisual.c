/* $XFree86$ */
/*
 * Copyright 2002 Red Hat Inc., Durham, North Carolina.
 *
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation on the rights to use, copy, modify, merge,
 * publish, distribute, sublicense, and/or sell copies of the Software,
 * and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the
 * next paragraph) shall be included in all copies or substantial
 * portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NON-INFRINGEMENT.  IN NO EVENT SHALL RED HAT AND/OR THEIR SUPPLIERS
 * BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
 * ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

/*
 * Authors:
 *   Kevin E. Martin <kem@redhat.com>
 *
 */

#include "dmx.h"
#include "dmxvisual.h"

#include "scrnintstr.h"

Visual *dmxLookupVisual(ScreenPtr pScreen, VisualPtr pVisual)
{
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    int            i;

    for (i = 0; i < dmxScreen->numVisuals; i++) {
	if (pVisual->class == dmxScreen->visuals[i].class &&
	    pVisual->bitsPerRGBValue == dmxScreen->visuals[i].bits_per_rgb &&
	    pVisual->ColormapEntries == dmxScreen->visuals[i].colormap_size &&
	    pVisual->nplanes == dmxScreen->visuals[i].depth &&
	    pVisual->redMask == dmxScreen->visuals[i].red_mask &&
	    pVisual->greenMask == dmxScreen->visuals[i].green_mask &&
	    pVisual->blueMask == dmxScreen->visuals[i].blue_mask) {
	    return dmxScreen->visuals[i].visual;
	}
    }

    return NULL;
}

Visual *dmxLookupVisualFromID(ScreenPtr pScreen, VisualID vid)
{
    Visual *visual;
    int     i;

    for (i = 0; i < pScreen->numVisuals; i++) {
	if (pScreen->visuals[i].vid == vid) {
	    visual = dmxLookupVisual(pScreen, &pScreen->visuals[i]);
	    if (visual) return visual;
	}
    }

    return NULL;
}

Colormap dmxColormapFromDefaultVisual(ScreenPtr pScreen, Visual *visual)
{
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    int            i;

    for (i = 0; i < dmxScreen->numDefColormaps; i++)
	if (visual == dmxScreen->visuals[i].visual)
	    return dmxScreen->defColormaps[i];

    return None;
}
