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
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

#include "X.h"
#include "Xproto.h"
#include "misc.h"
#include "os.h"
#include "dixstruct.h"
#include "extnsionst.h"
#include "opaque.h"

#include "dmxproto.h"
#include "dmx.h"
#include "dmxwindow.h"

#ifdef PANORAMIX
#include "panoramiX.h"
extern unsigned long XRT_WINDOW;
extern int           PanoramiXNumScreens;
#endif

static unsigned char DMXCode;

static DISPATCH_PROC(ProcDMXDispatch);
static DISPATCH_PROC(ProcDMXQueryVersion);
static DISPATCH_PROC(ProcDMXGetScreenCount);
static DISPATCH_PROC(ProcDMXGetScreenInformation);
static DISPATCH_PROC(ProcDMXGetWindowInformation);

static DISPATCH_PROC(SProcDMXDispatch);
static DISPATCH_PROC(SProcDMXQueryVersion);
static DISPATCH_PROC(SProcDMXGetScreenCount);
static DISPATCH_PROC(SProcDMXGetScreenInformation);
static DISPATCH_PROC(SProcDMXGetWindowInformation);

static void DMXResetProc(ExtensionEntry *extEntry)
{
}

void DMXExtensionInit(void)
{
    ExtensionEntry *extEntry;
    
    if ((extEntry = AddExtension(DMX_EXTENSION_NAME, 0, 0,
                                 ProcDMXDispatch, SProcDMXDispatch,
                                 DMXResetProc, StandardMinorOpcode)))
	DMXCode = extEntry->base;
}

static int ProcDMXQueryVersion(ClientPtr client)
{
    /* REQUEST(xDMXQueryVersionReq); */
    xDMXQueryVersionReply rep;
    int                   n;

    REQUEST_SIZE_MATCH(xDMXQueryVersionReq);

    rep.type           = X_Reply;
    rep.sequenceNumber = client->sequence;
    rep.length         = 0;
    rep.majorVersion   = DMX_EXTENSION_MAJOR;
    rep.minorVersion   = DMX_EXTENSION_MINOR;
    rep.patchVersion   = DMX_EXTENSION_PATCH;
    if (client->swapped) {
    	swaps(&rep.sequenceNumber, n);
	swapl(&rep.majorVersion, n);
	swapl(&rep.minorVersion, n);
    }
    WriteToClient(client, sizeof(xDMXQueryVersionReply), (char *)&rep);
    return client->noClientException;
}

static int ProcDMXGetScreenCount(ClientPtr client)
{
    xDMXGetScreenCountReply rep;
    int                     n;

    REQUEST_SIZE_MATCH(xDMXGetScreenCountReq);

    rep.type           = X_Reply;
    rep.sequenceNumber = client->sequence;
    rep.length         = 0;
    rep.screenCount    = dmxNumScreens;
    if (client->swapped) {
    	swaps(&rep.sequenceNumber, n);
        swapl(&rep.screenCount, n);
    }
    WriteToClient(client, sizeof(xDMXGetScreenCountReply), (char *)&rep);
    return client->noClientException;
}

static int ProcDMXGetScreenInformation(ClientPtr client)
{
    REQUEST(xDMXGetScreenInformationReq);
    xDMXGetScreenInformationReply rep;
    int                           n;
    int                           length;
    int                           paddedLength;
    DMXScreenInfo                 *dmxScreen;

    REQUEST_SIZE_MATCH(xDMXGetScreenInformationReq);

    if (stuff->physicalScreen < 0 || stuff->physicalScreen >= dmxNumScreens)
        return BadValue;
    
    dmxScreen             = &dmxScreens[stuff->physicalScreen];
    length                = dmxScreen->name ? strlen(dmxScreen->name) : 0;
    paddedLength          = (length + 3) & ~3;
    rep.type              = X_Reply;
    rep.sequenceNumber    = client->sequence;
    rep.length            = paddedLength >> 2;
    rep.displayNameLength = length;
    rep.width             = dmxScreen->width;
    rep.height            = dmxScreen->height;
    rep.xoffset           = dmxScreen->xoff;
    rep.yoffset           = dmxScreen->yoff;
#ifdef PANORAMIX
    rep.logicalScreen     = noPanoramiXExtension ? dmxScreen->index : 0;
#else
    rep.logicalScreen     = dmxScreen->index;
#endif
    rep.xorigin           = dmxScreen->originX;
    rep.yorigin           = dmxScreen->originY;
    if (client->swapped) {
    	swaps(&rep.sequenceNumber, n);
        swapl(&rep.length, n);
        swapl(&rep.displayNameLength, n);
        swaps(&rep.width, n);
        swaps(&rep.height, n);
        swaps(&rep.xoffset, n);
        swaps(&rep.yoffset, n);
        swaps(&rep.xorigin, n);
        swaps(&rep.yorigin, n);
    }
    WriteToClient(client, sizeof(xDMXGetScreenInformationReply), (char *)&rep);
    if (length) WriteToClient(client, length, (char *)dmxScreen->name);
    return client->noClientException;
}

#ifdef PANORAMIX
static int dmxPopulatePanoramiX(ClientPtr client, Window window,
                                CARD32 *screens, CARD32 *windows,
                                xRectangle *rectangles)
{
    WindowPtr    pWin;
    PanoramiXRes *win;
    int          i, count = 0;
    
    if (!(win = SecurityLookupIDByType(client, window, XRT_WINDOW,
                                       SecurityReadAccess)))
        return -1;               /* BadWindow */
    
    FOR_NSCREENS(i) {
        if (!(pWin = SecurityLookupWindow(win->info[i].id, client,
                                          SecurityReadAccess))) {
            DEALLOCATE_LOCAL(rectangles);
            DEALLOCATE_LOCAL(windows);
            DEALLOCATE_LOCAL(screens);
            return BadWindow;
        }
        if (dmxGetWindowInformation(pWin, &screens[count], &windows[count],
                                    &rectangles[count]))
            ++count;            /* Count non-offscreen windows */
    }
    return count;
}
#endif

static int dmxPopulate(ClientPtr client, Window window, CARD32 *screens,
                       CARD32 *windows, xRectangle *rectangles)
{
    WindowPtr    pWin;

#ifdef PANORAMIX
    if (!noPanoramiXExtension)
        return dmxPopulatePanoramiX(client, window, screens, windows,
                                    rectangles);
#endif
    
    if (!(pWin = SecurityLookupWindow(window, client, SecurityReadAccess)))
        return -1;               /* BadWindow */
    
    dmxGetWindowInformation(pWin, screens, windows, rectangles);
    return 1;
}

static int dmxMaxNumScreens(void)
{
#ifdef PANORAMIX
    if (!noPanoramiXExtension) return PanoramiXNumScreens;
#endif
    return 1;
}

static int ProcDMXGetWindowInformation(ClientPtr client)
{
    REQUEST(xDMXGetWindowInformationReq);
    xDMXGetWindowInformationReply rep;
    int                           i, n;
    CARD32                        *screens;
    CARD32                        *windows;
    xRectangle                    *rectangles;
    int                           count = dmxMaxNumScreens();

    REQUEST_SIZE_MATCH(xDMXGetWindowInformationReq);

    if (!(screens = ALLOCATE_LOCAL(count * sizeof(*screens))))
        return BadAlloc;
    if (!(windows = ALLOCATE_LOCAL(count * sizeof(*windows)))) {
        DEALLOCATE_LOCAL(screens);
        return BadAlloc;
    }
    if (!(rectangles = ALLOCATE_LOCAL(count * sizeof(*rectangles)))) {
        DEALLOCATE_LOCAL(windows);
        DEALLOCATE_LOCAL(screens);
        return BadAlloc;
    }

    if ((count = dmxPopulate(client, stuff->window, screens, windows,
                             rectangles)) < 0)
        return BadWindow;

    rep.type           = X_Reply;
    rep.sequenceNumber = client->sequence;
    rep.length         = count * 4;
    rep.screenCount    = count;
    if (client->swapped) {
    	swaps(&rep.sequenceNumber, n);
        swapl(&rep.length, n);
        swapl(&rep.screenCount, n);
        for (i = 0; i < count; i++) {
            swapl(&screens[i], n);
            swapl(&windows[i], n);
            swaps(&rectangles[i].x, n);
            swaps(&rectangles[i].y, n);
            swaps(&rectangles[i].width, n);
            swaps(&rectangles[i].height, n);
        }
    }

    WriteToClient(client, sizeof(xDMXGetWindowInformationReply), (char *)&rep);
    if (count) {
        WriteToClient(client, count * sizeof(*screens),    (char *)screens);
        WriteToClient(client, count * sizeof(*windows),    (char *)windows);
        WriteToClient(client, count * sizeof(*rectangles), (char *)rectangles);
    }

    DEALLOCATE_LOCAL(rectangles);
    DEALLOCATE_LOCAL(windows);
    DEALLOCATE_LOCAL(screens);

    return client->noClientException;
}

#if 0
static int ProcDMXGetWindowInformation(ClientPtr client)
{
    REQUEST(xDMXGetWindowInformationReq);
    xDMXGetWindowInformationReply rep;
    int                           n;
    CARD32                        screen;
    CARD32                        window;
    xRectangle                    rectangle;
    WindowPtr                     pWin;

#ifdef PANORAMIX
    if (!noPanoramiXExtension)
        return ProcPanoramiXDMXGetWindowInformation(client);
#endif

    REQUEST_SIZE_MATCH(xDMXGetWindowInformationReq);

    if (!(pWin = SecurityLookupWindow(stuff->window, client,
                                      SecurityReadAccess)))
        return BadWindow;

    dmxGetWindowInformation(pWin, &screen, &window, &rectangle);

    rep.type           = X_Reply;
    rep.sequenceNumber = client->sequence;
    rep.length         = 4;
    rep.screenCount    = 1;
    if (client->swapped) {
    	swaps(&rep.sequenceNumber, n);
        swapl(&rep.length, n);
        swapl(&rep.screenCount, n);
        swapl(&screen, n);
        swapl(&window, n);
        swaps(&rectangle.x, n);
        swaps(&rectangle.y, n);
        swaps(&rectangle.width, n);
        swaps(&rectangle.height, n);
    }

    WriteToClient(client, sizeof(xDMXGetWindowInformationReply), (char *)&rep);
    WriteToClient(client, sizeof(screen),    (char *)&screen);
    WriteToClient(client, sizeof(window),    (char *)&window);
    WriteToClient(client, sizeof(rectangle), (char *)&rectangle);

    return client->noClientException;
}
#endif

static int ProcDMXDispatch (ClientPtr client)
{
    REQUEST(xReq);

    switch (stuff->data) {
    case X_DMXQueryVersion:         return ProcDMXQueryVersion(client);
    case X_DMXGetScreenCount:       return ProcDMXGetScreenCount(client);
    case X_DMXGetScreenInformation: return ProcDMXGetScreenInformation(client);
    case X_DMXGetWindowInformation: return ProcDMXGetWindowInformation(client);
    default:                        return BadRequest;
    }
}

static int SProcDMXQueryVersion(ClientPtr client)
{
    int n;
    REQUEST(xDMXQueryVersionReq);

    swaps(&stuff->length, n);
    REQUEST_SIZE_MATCH(xDMXQueryVersionReq);
    return ProcDMXQueryVersion(client);
}

static int SProcDMXGetScreenCount(ClientPtr client)
{
    int n;
    REQUEST(xDMXGetScreenCountReq);

    swaps(&stuff->length, n);
    REQUEST_SIZE_MATCH(xDMXGetScreenCountReq);
    return ProcDMXGetScreenCount(client);
}

static int SProcDMXGetScreenInformation(ClientPtr client)
{
    int n;
    REQUEST(xDMXGetScreenInformationReq);

    swaps(&stuff->length, n);
    REQUEST_SIZE_MATCH(xDMXGetScreenInformationReq);
    return ProcDMXGetScreenInformation(client);
}

static int SProcDMXGetWindowInformation(ClientPtr client)
{
    int n;
    REQUEST(xDMXGetWindowInformationReq);

    swaps(&stuff->length, n);
    REQUEST_SIZE_MATCH(xDMXGetWindowInformationReq);
    return ProcDMXGetWindowInformation(client);
}

static int SProcDMXDispatch (ClientPtr client)
{
    REQUEST(xReq);
    switch (stuff->data) {
    case X_DMXQueryVersion:        return SProcDMXQueryVersion(client);
    case X_DMXGetScreenCount:      return SProcDMXGetScreenCount(client);
    case X_DMXGetScreenInformation:return SProcDMXGetScreenInformation(client);
    case X_DMXGetWindowInformation:return SProcDMXGetWindowInformation(client);
    default:                       return BadRequest;
    }
}
