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
#include "dmxfont.h"
#include "dmxlog.h"

#include "fontstruct.h"
#include "dixfont.h"
#include "dixstruct.h"

#define DMX_FONTPATH_DEBUG 0

static int  dmxFontLastError;

static int dmxFontErrorHandler(Display *dpy, XErrorEvent *ev)
{
    dmxFontLastError = ev->error_code;

    return 0;
}

static char **dmxGetFontPath(int *npaths)
{
    char          **fp;
    unsigned char  *c, *paths;
    char           *newfp;
    int             len, l, i;

    paths = GetFontPath(npaths, &len);

    newfp = xalloc(*npaths + len);
    c = (unsigned char *)newfp;
    fp = xalloc(*npaths * sizeof(*fp));

    memmove(newfp, paths+1, *npaths + len - 1);
    l = *paths;
    for (i = 0; i < *npaths; i++) {
	fp[i] = (char *)c;
	c += l;
	l = *c;
	*c++ = '\0';
    }

#if DMX_FONTPATH_DEBUG
    for (i = 0; i < *npaths; i++)
	dmxLog(dmxDebug, "FontPath[%d] = %s\n", i, fp[i]);
#endif

    return fp;
}

static void dmxFreeFontPath(char **fp)
{
    xfree(fp[0]);
    xfree(fp);
}

static int dmxSetFontPath(DMXScreenInfo *dmxScreen)
{
    int           (*oldErrorHandler)(Display *, XErrorEvent *);
    char          **fp;
    int             result = Success;
    int             npaths;

    fp = dmxGetFontPath(&npaths);
    if (!fp) return BadAlloc;

    dmxFontLastError = 0;
    oldErrorHandler = XSetErrorHandler(dmxFontErrorHandler);
    XSetFontPath(dmxScreen->display, fp, npaths);
    dmxSync(dmxScreen, False);
    XSetErrorHandler(oldErrorHandler);

    if (dmxFontLastError) {
	result = dmxFontLastError;
	/* We could set *error here to the offending path, but it is
	 * ignored, so we don't bother figuring out which path is bad.
	 * If we do add this support in the future, we'll need to add
	 * error to the function's argument list.
	 */
    }

    dmxFreeFontPath(fp);

    return result;
}

static int dmxCheckFontPath(DMXScreenInfo *dmxScreen, int *error)
{
    char          **oldFontPath;
    int             nOldPaths;
    int             result = Success;

    /* Save old font path */
    oldFontPath = XGetFontPath(dmxScreen->display, &nOldPaths);

    result = dmxSetFontPath(dmxScreen);

    /* Restore old font path */
    XSetFontPath(dmxScreen->display, oldFontPath, nOldPaths);
    XFreeFontPath(oldFontPath);
    dmxSync(dmxScreen, False);

    return result;
}

static int dmxProcSetFontPath(ClientPtr client)
{
    unsigned char *ptr;
    unsigned long  nbytes, total;
    long           nfonts;
    int            i, n, result;
    int            error;
    unsigned char *oldFontPath, *tmpFontPath;
    int            nOldPaths;
    int            lenOldPaths;
    REQUEST(xSetFontPathReq);
    
    REQUEST_AT_LEAST_SIZE(xSetFontPathReq);
    
    nbytes = (client->req_len << 2) - sizeof(xSetFontPathReq);
    total = nbytes;
    ptr = (unsigned char *)&stuff[1];
    nfonts = stuff->nFonts;

    while (--nfonts >= 0) {
	if ((total == 0) || (total < (n = (*ptr + 1))))
	    return BadLength;
	total -= n;
	ptr += n;
    }
    if (total >= 4)
        return BadLength;

    tmpFontPath = GetFontPath(&nOldPaths, &lenOldPaths);
    oldFontPath = xalloc(nOldPaths + lenOldPaths);
    memmove(oldFontPath, tmpFontPath, nOldPaths + lenOldPaths);

    result = SetFontPath(client, stuff->nFonts, (unsigned char *)&stuff[1],
			 &error);
    if (!result) {
	for (i = 0; i < dmxNumScreens; i++)
	    if ((result = dmxCheckFontPath(&dmxScreens[i], &error)))
		break;

	if (result) {
	    int  ignoreresult, ignoreerror;

	    /* Restore old fontpath in the DMX server */
	    ignoreresult = SetFontPath(client, nOldPaths, oldFontPath,
				       &ignoreerror);
	} else {
	    result = client->noClientException;
	    client->errorValue = error;
	}
    }

    xfree(oldFontPath);
    return result;
}

void dmxInitFonts(void)
{
    /* FIXME: Currently we simply substitute our routine in the proc
     * vector; however, in the extension we will need to save it at
     * extension init and restore it at extension reset.
     */
    ProcVector[X_SetFontPath] = dmxProcSetFontPath;
}

Bool dmxRealizeFont(ScreenPtr pScreen, FontPtr pFont)
{
    DMXScreenInfo  *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxFontPrivPtr  pFontPriv;
    char           *name;
    char          **oldFontPath;
    int             nOldPaths;
    Atom            name_atom, value_atom;
    int             i;

    if (!(pFontPriv = FontGetPrivate(pFont, dmxFontPrivateIndex))) {
	FontSetPrivate(pFont, dmxFontPrivateIndex, NULL);
	pFontPriv = xalloc(sizeof(dmxFontPrivRec));
	if (!pFontPriv) return FALSE;
	pFontPriv->refcnt = 0;
    }

    FontSetPrivate(pFont, dmxFontPrivateIndex, (pointer)pFontPriv);

    /* Save old font path */
    oldFontPath = XGetFontPath(dmxScreen->display, &nOldPaths);

    /* Set the font path for the font about to be loaded on the back-end */
    if (dmxSetFontPath(dmxScreen)) {
	char **fp;
	int    npaths;

	/* This could fail only when first starting the X server and
	 * loading the default font.  If it fails here, then the default
	 * font path is invalid.
	 */
	fp = dmxGetFontPath(&npaths);

	dmxLog(dmxError,
	       "The DMX server failed to set the font path on the "
	       "back-end servers\n");
	dmxLog(dmxError,
	       "The font path that the DMX server tried to set was:\n");
	for (i = 0; i < npaths; i++)
	    dmxLog(dmxError, "     %s\n", fp[i]);
	dmxLog(dmxError,
	       "Please see the Xdmx man page for information on how to "
	       "initialize\n");
	dmxLog(dmxError,
	       "the DMX server's font path with \"-fontpath\"\n");

	dmxFreeFontPath(fp);
	XFreeFontPath(oldFontPath);
	return FALSE;
    }

    /* Find requested font on back-end server */
    name_atom = MakeAtom("FONT", 4, True);
    value_atom = 0L;

    for (i = 0; i < pFont->info.nprops; i++) {
	if (pFont->info.props[i].name == name_atom) {
	    value_atom = pFont->info.props[i].value;
	    break;
	}
    }
    if (!value_atom) return FALSE;

    name = (char *)NameForAtom(value_atom);
    if (!name) return FALSE;

    pFontPriv->font[pScreen->myNum] = XLoadQueryFont(dmxScreen->display, name);

    /* Restore old font path */
    XSetFontPath(dmxScreen->display, oldFontPath, nOldPaths);
    XFreeFontPath(oldFontPath);
    dmxSync(dmxScreen, False);

    if (!pFontPriv->font[pScreen->myNum]) return FALSE;

    pFontPriv->refcnt++;

    return TRUE;
}

Bool dmxUnrealizeFont(ScreenPtr pScreen, FontPtr pFont)
{
    DMXScreenInfo  *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxFontPrivPtr  pFontPriv;

    if ((pFontPriv = FontGetPrivate(pFont, dmxFontPrivateIndex))) {
	/* In case the font failed to load properly */
	if (!pFontPriv->refcnt) {
	    xfree(pFontPriv);
	    FontSetPrivate(pFont, dmxFontPrivateIndex, NULL);
	} else if (pFontPriv->font[pScreen->myNum]) {
	    XFreeFont(dmxScreen->display, pFontPriv->font[pScreen->myNum]);
	    if (--pFontPriv->refcnt == 0) {
		xfree(pFontPriv);
		FontSetPrivate(pFont, dmxFontPrivateIndex, NULL);
	    }
	}
    }

    return TRUE;
}
