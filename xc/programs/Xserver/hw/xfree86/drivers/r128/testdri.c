/* testdri.c -- For ATI r128
 * Created: Sat Jan  8 04:17:57 2000 by faith@acm.org
 * 
 * Copyright 1999, 2000 Precision Insight, Inc., Cedar Park, Texas.
 * All Rights Reserved.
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
 * Authors:
 *    Rickard E. (Rik) Faith <faith@precisioninsight.com>
 *    Kevin E. Martin <martin@precisioninsight.com>
 *    Jens Owen <jens@precisioninsight.com>
 *
 * $XFree86$
 * 
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <GL/gl.h>
#include <GL/glx.h>
#include <xf86dri.h>
#include <sarea.h>
#include "r128_dri.h"

static void usage(void)
{
    fprintf(stderr,
	    "Usage: testdri [options]\n"
	    "-v    verbose\n"
	    );
    exit(2);
}

typedef struct R128Client {
				/* Information about server */
    Display       *display;
    int           screen;

				/* DRI information from server */
    drmHandle     sareaHandle;
    char          *busid;
    drmHandle     fbHandle;
    int           fbOrigin;
    int           fbSize;
    int           fbStride;
    int           privSize;
    R128DRIPtr    priv;
    drmMagic      magic;

				/* Local information */
    int           fd;
    unsigned char *REG;
    unsigned char *FB;
    unsigned char *SAREA;
    unsigned char *AGP;
} R128ClientRec, *R128ClientPtr;

static void cv(long retval, long failure, const char *message)
{
    if (retval <= failure) {
        printf("FAILED: %s\n", message);
        exit(1);
    }
}

static void cvp(void *retval, void *failure, const char *message)
{
    if (retval == failure) {
        printf("FAILED: %s\n", message);
        exit(1);
    }
}

static void R128MapRegion(int fd, drmHandle handle, drmSize size,
			  unsigned char **p)
{
    int ret = 0;

    ret = drmMap(fd, handle, size, (drmAddressPtr)p);
    printf("drmMap(0x%08lx, 0x%08x)     [%d]: %p\n", handle, size, ret, *p);
    cv(ret, -1, "drmMap");
}

static void R128MapAllRegions(R128ClientPtr cr)
{
    R128DRIPtr p = cr->priv;
    
    R128MapRegion(cr->fd, cr->fbHandle,      cr->fbSize,      &cr->FB);
    R128MapRegion(cr->fd, cr->sareaHandle,   SAREA_MAX,       &cr->SAREA);
    R128MapRegion(cr->fd, p->registerHandle, p->registerSize, &cr->REG);
    R128MapRegion(cr->fd, p->agpHandle,      p->agpSize,      &cr->AGP);
}

int main(int argc, char **argv)
{
    int            c;
    int            verbose_flag   = 0;
    R128ClientRec  cr;
    int            eventBase;
    int            errorBase;
    int            majorVersion;
    int            minorVersion;
    int            patchVersion;
    char           *clientDriverName;
    int            ret;
    Bool           isDirect;
    
    
    while ((c = getopt(argc, argv, "v" )) != EOF)
	switch (c) {
	case 'v':
	    ++verbose_flag;
	    break;
	default:
	    usage();
	    break;
	}

    cr.display = XOpenDisplay(NULL);
    cvp(cr.display, NULL, "XOpenDisplay");
    cr.screen  = DefaultScreen(cr.display);

    ret = XF86DRIQueryExtension(cr.display, &eventBase, &errorBase);
    printf("XF86DRIQueryExtension              [%d]: evBase %x; erBase %x\n",
	   ret, eventBase, errorBase);
    cv(ret, 0, "XF86DRIQueryExtension");

    ret = XF86DRIQueryVersion(cr.display,
			      &majorVersion, &minorVersion, &patchVersion);
    printf("XF86DRIQueryVersion                [%d]: %d.%d.%d\n",
	   ret, majorVersion, minorVersion, patchVersion);
    cv(ret, 0, "XF86DRIQueryVersion");

    ret = XF86DRIQueryDirectRenderingCapable(cr.display, cr.screen, &isDirect);
    printf("XF86DRIQueryDirectRenderingCapable [%d]: isDirect=%d\n",
	   ret, isDirect);
    cv(ret, 0, "XF86DRIQueryDirectRenderingCapable");

    if (!isDirect) {
	printf("No direct rendering available.\n");
	return 0;
    }

    ret = XF86DRIOpenConnection(cr.display,
				cr.screen,
				&cr.sareaHandle,
				&cr.busid);
    printf("XF86DRIOpenConnection              [%d]: 0x%08lx %s\n",
	   ret, cr.sareaHandle, cr.busid);
    cv(ret, 0, "XF86DRIOpenConnection");

    ret = XF86DRIGetClientDriverName(cr.display,
				     cr.screen,
				     &majorVersion,
				     &minorVersion, 
				     &patchVersion,
				     &clientDriverName);
    printf("XF86DRIGetClientDriverName         [%d], %d.%d.%d %s\n",
	   ret, majorVersion, minorVersion, patchVersion, clientDriverName);
    cv(ret, 0, "XF86DRIGetClientDriverName");

    ret = XF86DRIGetDeviceInfo(cr.display,
			       cr.screen,
			       &cr.fbHandle,
			       &cr.fbOrigin,
			       &cr.fbSize,
			       &cr.fbStride,
			       &cr.privSize,
			       (void **)&cr.priv);
    printf("XF86DRIGetDeviceInfo               [%d]: 0x08%lx %d %d [%d %p]\n",
	   ret, cr.fbHandle, cr.fbSize, cr.fbStride, cr.privSize, &cr.priv);
    cv(ret, 0, "XF86DRIGetDeviceInfo");

    cr.fd = drmOpen(NULL, cr.busid);
    printf("drmOpen                            [%d]: %s\n", cr.fd, cr.busid);
    cv(cr.fd, -1, "drmOpen");

    ret = drmGetMagic(cr.fd, &cr.magic);
    printf("drmGetMagic                        [%d]: %d\n", ret, cr.magic);
    cv(ret, -1, "drmGetMagic");

    ret = XF86DRIAuthConnection(cr.display, cr.screen, cr.magic);
    printf("XF86DRIAuthConnection              [%d]\n", ret);
    cv(ret, 0, "XF86DRIAuthConnection");

    R128MapAllRegions(&cr);

#if 0
    glintMapAllRegions(&XXXPrivate);

    if (primitive) {
	do_prim(&XXXPrivate, primitive,
		rect_x, rect_y, rect_width, rect_height,
		delay_flag, verbose_flag, loops,
		use_mx_flag, use_gamma_flag,
		term_flag, init_flag, startup_delay,
		dump_flag, dma_flags);
    } else {
	root = RootWindow( XXXPrivate.dpy, XXXPrivate.screen);
	visinfo = glXChooseVisual( XXXPrivate.dpy, XXXPrivate.screen, attrib);
	if (!visinfo) {
	    printf("Error: couldn't get an RGB, Double-buffered visual\n");
	    exit(1);
	}
	
	/* window attributes */
	attr.background_pixel = 0;
	attr.border_pixel = 0;
	attr.colormap = XCreateColormap( XXXPrivate.dpy, root, 
					 visinfo->visual, AllocNone);
	attr.event_mask = StructureNotifyMask | ExposureMask;
	mask = CWBackPixel | CWBorderPixel | CWColormap | CWEventMask;
	
	win = XCreateWindow( XXXPrivate.dpy, root, 0, 0, 70, 70,
			     0, visinfo->depth, InputOutput,
			     visinfo->visual, mask, &attr );
	XXXPrivate.drawable = (Drawable)win;
	return_val = XF86DRICreateDrawable(XXXPrivate.dpy, XXXPrivate.screen,
					   (Drawable)win,
					   &(XXXPrivate.hHWDrawable));
	printf("CreateDrawable: return_val=%d, hHWDrawable=%x\n",
	       return_val, XXXPrivate.hHWDrawable);
	
	ctx = glXCreateContext( XXXPrivate.dpy, visinfo, NULL, True );
	return_val = XF86DRICreateContext(XXXPrivate.dpy, XXXPrivate.screen,
					  visinfo->visual,
					  &(XXXPrivate.context),
					  &(XXXPrivate.hHWContext));
	printf("CreateContext: return_val=%d, hHWContext=%x\n",
	       return_val, XXXPrivate.hHWContext);
	
	XMapWindow( XXXPrivate.dpy, win );
	XSync(XXXPrivate.dpy, 1);
	XXXPrivate.pClipRects = 0;
	DRM_LIGHT_LOCK(XXXPrivate.fd,XXXPrivate.pSAREA,XXXPrivate.hHWContext);
#ifdef NOT_DONE
				/* This references
                                   *pXXXPriv->pDrawableEntry, which is
                                   currently uninitialized. */
	XXX_VALIDATE_DRAWABLE_INFO(&XXXPrivate);
#else
				/* Perhaps this is better? */
	XXXUpdateDrawableInfo(&XXXPrivate);
#endif
	DRM_UNLOCK(XXXPrivate.fd,XXXPrivate.pSAREA,XXXPrivate.hHWContext);
	XSync(XXXPrivate.dpy, 1);
	
	
	XSelectInput(XXXPrivate.dpy, win, ExposureMask|KeyPressMask);

	do {
	    XNextEvent( XXXPrivate.dpy, &event );
	    
	    switch (event.type) {
	    case Expose:
		/* Here's what a typical software fall back would do */
		{
		    unsigned char      *pFB     = XXXPrivate.pFB;
		    int                fbStride = XXXPrivate.fbStride;
		    XXXPrivPtr         pXXXPriv = &XXXPrivate;
		    int                numClipRects;
		    XF86DRIClipRectPtr pRect;
		    unsigned int      *pPixel;
		    int                winX, winY;

		    
		    DRM_LIGHT_LOCK(pXXXPriv->fd,pXXXPriv->pSAREA,pXXXPriv->hHWContext);
		    XXX_VALIDATE_DRAWABLE_INFO(pXXXPriv);
		    
		    winX = pXXXPriv->X; winY=pXXXPriv->Y;
		    numClipRects = pXXXPriv->numClipRects;
		    printf("SWFallBack: numClipRects=%d\n", numClipRects);
		    pRect = pXXXPriv->pClipRects;
		    if (numClipRects) do {
			
			printf("SWFallBack: pRect: x1=%d, y1=%d, x2=%d, y2=%d\n",
					pRect->x1, pRect->y1, pRect->x2, pRect->y2);
			printf("\t winY=%d, winX=%d\n", winY, winX);

			/* do primitive
			 * we'll just touch inside corners of clip region 
			 *
			 * Assume depth 32
			 */
			pPixel = (unsigned int *)(pFB + 
			    (pRect->y1)*fbStride + (pRect->x1)*4);
			*pPixel = 0xffffff;
			pPixel = (unsigned int *)(pFB + 
			    (pRect->y1)*fbStride + (pRect->x2-1)*4);
			*pPixel = 0xffffff;
			pPixel = (unsigned int *)(pFB + 
			    (pRect->y2-1)*fbStride + (pRect->x1)*4);
			*pPixel = 0xffffff;
			pPixel = (unsigned int *)(pFB + 
			    (pRect->y2-1)*fbStride + (pRect->x2-1)*4);
			*pPixel = 0xffffff;
			
			pRect++;
		    } while(--numClipRects);
		    
		    DRM_UNLOCK(pXXXPriv->fd,pXXXPriv->pSAREA,pXXXPriv->hHWContext);
		}
		break;
	    default: break;
	    }
	} while (event.type != KeyPress);
	
	return_val = XF86DRIDestroyContext(XXXPrivate.dpy, 
					   XXXPrivate.screen,
					   XXXPrivate.context);
	printf("DestroyContext: return_val=%d\n", return_val);
	glXDestroyContext( XXXPrivate.dpy, ctx);
	
	return_val = XF86DRIDestroyDrawable(XXXPrivate.dpy, 
					    XXXPrivate.screen,
					    XXXPrivate.drawable);
	printf("DestroyDrawable: return_val=%d\n", return_val);
	XDestroyWindow( XXXPrivate.dpy, win);
    }

    drmReturn = drmCloseSub(fd);
    printf("drmClose(generic): drmReturn=%d\n", drmReturn);
#endif
    
    ret = XF86DRICloseConnection(cr.display, cr.screen);
    printf("XF86DRICloseConnection             [%d]\n", ret);

    XCloseDisplay(cr.display);

    return 0;
}
