/* $XFree86$ */
/*
 * Copyright 2001,2002 Red Hat Inc., Durham, North Carolina.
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
#include "dmxsync.h"
#include "dmxcmap.h"
#include "dmxvisual.h"

#include "micmap.h"

static int dmxInitColormapPrivateFunc(ColormapPtr pColormap)
{
    return TRUE;
}

static Bool dmxAllocateColormapPrivates(ColormapPtr pColormap)
{
    static int          dmxColormapGeneration;
    dmxColormapPrivPtr  pCmapPriv;

    if (dmxColormapGeneration != serverGeneration) {
	if ((dmxColormapPrivateIndex
	     = AllocateColormapPrivateIndex(dmxInitColormapPrivateFunc)) < 0)
	    return FALSE;

	dmxColormapGeneration = serverGeneration;
    }

    pCmapPriv = (dmxColormapPrivPtr)xalloc(sizeof(*pCmapPriv));
    if (!pCmapPriv)
	return FALSE;

    DMX_SET_COLORMAP_PRIV(pColormap, pCmapPriv);

    return TRUE;
}


Bool dmxCreateColormap(ColormapPtr pColormap)
{
    ScreenPtr           pScreen   = pColormap->pScreen;
    DMXScreenInfo      *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxColormapPrivPtr  pCmapPriv;
    VisualPtr           pVisual   = pColormap->pVisual;
    Visual             *visual;
    Bool                ret       = TRUE;

    if (!dmxAllocateColormapPrivates(pColormap))
	return FALSE;

    pCmapPriv = DMX_GET_COLORMAP_PRIV(pColormap);

    visual = dmxLookupVisual(pScreen, pVisual);

    pCmapPriv->cmap = XCreateColormap(dmxScreen->display,
				      dmxScreen->window,
				      visual,
				      (pVisual->class & DynamicClass ?
				       AllocAll : AllocNone));
    if (!pCmapPriv->cmap)
	return FALSE;

    DMX_UNWRAP(CreateColormap, dmxScreen, pScreen);
    if (pScreen->CreateColormap)
	ret = pScreen->CreateColormap(pColormap);
    DMX_WRAP(CreateColormap, dmxCreateColormap, dmxScreen, pScreen);

    return ret;
}

void dmxDestroyColormap(ColormapPtr pColormap)
{
    ScreenPtr           pScreen   = pColormap->pScreen;
    DMXScreenInfo      *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxColormapPrivPtr  pCmapPriv = DMX_GET_COLORMAP_PRIV(pColormap);

    XFreeColormap(dmxScreen->display, pCmapPriv->cmap);
    xfree(pCmapPriv);
    DMX_SET_COLORMAP_PRIV(pColormap, NULL);

    DMX_UNWRAP(DestroyColormap, dmxScreen, pScreen);
    if (pScreen->DestroyColormap)
	pScreen->DestroyColormap(pColormap);
    DMX_WRAP(DestroyColormap, dmxDestroyColormap, dmxScreen, pScreen);
}

void dmxInstallColormap(ColormapPtr pColormap)
{
    ScreenPtr           pScreen   = pColormap->pScreen;
    DMXScreenInfo      *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxColormapPrivPtr  pCmapPriv = DMX_GET_COLORMAP_PRIV(pColormap);

    DMX_UNWRAP(InstallColormap, dmxScreen, pScreen);
    if (pScreen->InstallColormap)
	pScreen->InstallColormap(pColormap);
    DMX_WRAP(InstallColormap, dmxInstallColormap, dmxScreen, pScreen);

    XInstallColormap(dmxScreen->display, pCmapPriv->cmap);
    dmxSync(dmxScreen, False);
}

void dmxStoreColors(ColormapPtr pColormap, int ndef, xColorItem *pdef)
{
    ScreenPtr           pScreen   = pColormap->pScreen;
    DMXScreenInfo      *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxColormapPrivPtr  pCmapPriv = DMX_GET_COLORMAP_PRIV(pColormap);

    if (pColormap->pVisual->class & DynamicClass) {
	XStoreColors(dmxScreen->display, pCmapPriv->cmap,
		     (XColor *)pdef, ndef);
	dmxSync(dmxScreen, False);
    }

    DMX_UNWRAP(StoreColors, dmxScreen, pScreen);
    if (pScreen->StoreColors)
	pScreen->StoreColors(pColormap, ndef, pdef);
    DMX_WRAP(StoreColors, dmxStoreColors, dmxScreen, pScreen);
}

Bool dmxCreateDefColormap(ScreenPtr pScreen)
{
    return miCreateDefColormap(pScreen);
}
