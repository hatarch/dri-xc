/* testdri3.c -- i810 buffer test
 * Created: Sun Jan  9 8:40:57 2000 by jhartmann@precisioninsight.com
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
 *    Jeff Hartmann <jhartmann@precisioninsight.com>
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
#include "i810_dri.h"
#include "i810_reg.h"

#define I810TRACE(x) printf x

static int attrib[] = { GLX_RGBA,
                        GLX_RED_SIZE,   1,
                        GLX_GREEN_SIZE, 1,
                        GLX_BLUE_SIZE,  1,
                        GLX_DOUBLEBUFFER,
                        None };

static void usage(void)
{
    fprintf(stderr,
	    "Usage: testdri [options]\n"
	    "-v    verbose\n"
	    );
    exit(2);
}

typedef struct I810Client {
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
    I810DRIPtr     priv;
    drmMagic      magic;
    unsigned long agpStart;

				/* Local information */
    int           fd;
    unsigned char *REG;
    unsigned char *AGP;
    unsigned char *FB;
    unsigned char *SAREA;
    Drawable      drawable;
    drmDrawable   hHWDrawable;
    XID           context;
    drmContext    hHWContext;
    drmBufMapPtr  bufs;
} I810ClientRec, *I810ClientPtr;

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

static void I810MapRegion(int fd, drmHandle handle, drmSize size,
			 unsigned char **p)
{
    int ret = 0;

    ret = drmMap(fd, handle, size, (drmAddressPtr)p);
    printf("drmMap(0x%08lx, 0x%08x)     [%d]: %p\n", handle, size, ret, *p);
    cv(ret, -1, "drmMap");
}

static void I810MapAllRegions(I810ClientPtr cr)
{
    I810DRIPtr p = cr->priv;
    
    I810MapRegion(cr->fd, cr->fbHandle,      cr->fbSize,      &cr->FB);
    I810MapRegion(cr->fd, cr->sareaHandle,   SAREA_MAX,       &cr->SAREA);
#if 0
    I810MapRegion(cr->fd, p->agp_buffers,   p->agp_buf_size,       &cr->AGP);
#endif
   
    cr->bufs = drmMapBufs(cr->fd);
}

#define GET_DMA_BUFFER(prv,dma,idx) \
    (prv)->bufs->list[(dma).request_list[0]].address

typedef struct {
   unsigned int *buf;
   volatile unsigned long *real_buf;
   unsigned long phys;
   int idx;
   int size;
}I810BufferInfo;

static void I810GetDmaBuffer(I810ClientPtr cr, I810BufferInfo *buf_info)
{
   int idx = 0;
   int size = 0;
   unsigned int *buf;
   drmDMAReq dma;
   int retcode;
   int temp;
   I810DRIPtr priv = cr->priv;

   
   printf("Getting dma buffer\n");
   
   dma.context = cr->hHWContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = DRM_DMA_WAIT;
   dma.request_count = 1;
   dma.request_size = 16384;
   dma.request_list = &idx;
   dma.request_sizes = &size;
again:   
   
   if ((retcode = drmDMA(cr->fd, &dma))) {
      printf("request drmDMA retcode = %d\n", retcode);
      exit(1);
   }

   if(idx == 0) goto again;

   buf = GET_DMA_BUFFER(cr, dma, idx);

   temp = dma.request_list[0];
   printf("Using buffer at %p\n", buf);
   buf_info->buf = buf;
#if 0
   buf_info->real_buf = cr->AGP + (temp * 16384);
#else
   buf_info->real_buf = buf;
#endif
   buf_info->phys = 0;
   printf("real_buf == %p\n", buf_info->real_buf);
   buf_info->idx = idx;
   buf_info->size = size;
}

static void I810SendBuffer(I810ClientPtr cr, I810BufferInfo *buf_info)
{
   drmDMAReq dma;
   int retcode;
   
   dma.context = cr->hHWContext;
   dma.send_count = 1;
   dma.send_list = &buf_info->idx;
   dma.send_sizes = &buf_info->size;
#if 0
   dma.flags = DRM_DMA_PRIORITY;
#else
   dma.flags = 0;
#endif
   dma.request_count = 0;
   dma.request_list = NULL;
   dma.request_sizes = NULL;
   
   DRM_LIGHT_LOCK(cr->fd, cr->SAREA, cr->hHWContext);

   if ((retcode = drmDMA(cr->fd, &dma))) {
      printf("send drmDMA retcode = %d\n", retcode);
      exit(1);
   }
   
   DRM_UNLOCK(cr->fd, cr->SAREA, cr->hHWContext);

}

static void writebuf(I810ClientPtr cr, I810BufferInfo *buf_info)
{
   I810DRIPtr priv = cr->priv;
   int start;
   int dst;
   int ofs;
   
   ofs = priv->backOffset;
   start = ofs;
   dst = 0;
      
   buf_info->real_buf[0] = INST_PARSER_CLIENT | INST_OP_FLUSH;
   buf_info->real_buf[1] = 0;
   buf_info->real_buf[2] = BR00_BITBLT_CLIENT | BR00_OP_SRC_COPY_BLT | 0x4;
   buf_info->real_buf[3] = cr->fbStride | (0xcc << 16);
   buf_info->real_buf[4] = (400 << 16) | (400 * priv->cpp);
   buf_info->real_buf[5] = dst;
   buf_info->real_buf[6] = priv->auxPitch;
   buf_info->real_buf[7] = start;
   buf_info->real_buf[8] = INST_PARSER_CLIENT | INST_OP_FLUSH;
   buf_info->real_buf[9] = 0;
   buf_info->size = 10 * sizeof(unsigned long);
}

static void VisualDmaTest(I810ClientPtr cr) 
{
   I810BufferInfo buf_info;
   I810BufferInfo buf_info2;
   int *test;
   int cmd;
   int *destPtr;
   int i,j,k;
      
   k = 1;
   for(j = 0; j <1280-512; j+=5) {
	for ( i = 0 ; i < 512 ; i+=20 ) {
	   I810GetDmaBuffer(cr, &buf_info);
	   writebuf(cr, &buf_info);
	   I810SendBuffer(cr, &buf_info);
	}
   }
}

int main(int argc, char **argv)
{
    int                  c;
    int                  verbose_flag   = 0;
    I810ClientRec         cr;
    int                  eventBase;
    int                  errorBase;
    int                  majorVersion;
    int                  minorVersion;
    int                  patchVersion;
    char                 *clientDriverName;
    int                  ret;
    Bool                 isDirect;
    int                  loops  = 1;
    int                  wait   = 10;
    int                  method = 0;
   Window w;
    XVisualInfo *visinfo;
    GC gc;
    GC gc2;
   int x, y, width, height;
   
   x = y = width = height = 200;
   
    while ((c = getopt(argc, argv, "vl:w:m" )) != EOF)
	switch (c) {
	case 'v': ++verbose_flag;       break;
	case 'l': loops = atoi(optarg); break;
	case 'w': wait  = atoi(optarg); break;
	case 'm': ++method;             break;
	default:  usage();              break;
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
   
   w = XCreateSimpleWindow(cr.display,
			   DefaultRootWindow(cr.display),
			   x, y,
			   width, height,
			   0,
			   WhitePixel(cr.display, DefaultScreen(cr.display)),
			   WhitePixel(cr.display, DefaultScreen(cr.display)));
   
   gc = XCreateGC(cr.display, w, 0, NULL);
   XSetBackground(cr.display, gc, BlackPixel(cr.display, DefaultScreen(cr.display)));
   XSetForeground(cr.display, gc, WhitePixel(cr.display, DefaultScreen(cr.display)));
   XSetLineAttributes(cr.display, gc, 1, LineSolid, CapRound, JoinRound);
   
   gc2 = XCreateGC(cr.display, w, 0, NULL);
   XSetBackground(cr.display, gc2, WhitePixel(cr.display, DefaultScreen(cr.display)));
   XSetForeground(cr.display, gc2, BlackPixel(cr.display, DefaultScreen(cr.display)));
   XSetLineAttributes(cr.display, gc2, 1, LineSolid, CapRound, JoinRound);
   if (!(visinfo = glXChooseVisual(cr.display, cr.screen, attrib))) {
      printf("Error: couldn't get an RGB, Double-buffered visual\n");
      exit(1);
   }
   ret = XF86DRICreateDrawable(cr.display, cr.screen, (Drawable)w,
			       &cr.hHWDrawable);
   printf("XF86DRICreateDrawable              [%d]: %d\n",
	  ret, cr.hHWDrawable);
   
   ret = XF86DRICreateContext(cr.display,
			      cr.screen,
			      visinfo->visual,
			      &cr.context,
			      &cr.hHWContext);
   printf("XF86DRICreateContext               [%d]: %d\n",
	  ret, cr.hHWContext);
   
    I810MapAllRegions(&cr);

				/* FIXME: we'll hardcode 0 for everything
                                   for now, but the server should pass the
                                   offsets to the client. */
    cr.agpStart    = 0;
#if 1
    VisualDmaTest(&cr);
#endif
				/* Cleanup */
    ret = drmClose(cr.fd);
    printf("drmClose                           [%d]\n", ret);
    
    ret = XF86DRICloseConnection(cr.display, cr.screen);
    printf("XF86DRICloseConnection             [%d]\n", ret);

    XCloseDisplay(cr.display);

    return 0;
}
