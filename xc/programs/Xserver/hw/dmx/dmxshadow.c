/* $XFree86$ */

#include "dmx.h"
#include "dmxshadow.h"

void dmxShadowUpdateProc(ScreenPtr pScreen, PixmapPtr pShadow,
			 RegionPtr damage)
{
    int            nbox = REGION_NUM_RECTS(damage);
    BoxPtr         pbox = REGION_RECTS(damage);
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];

    while (nbox--) {
	XPutImage(dmxScreen->display,
		  dmxScreen->window,
		  dmxScreen->gc,
		  dmxScreen->image,
		  pbox->x1, pbox->y1,
		  pbox->x1, pbox->y1,
		  pbox->x2 - pbox->x1,
		  pbox->y2 - pbox->y1);

	pbox++;
    }

    XSync(dmxScreen->display, False);
}
