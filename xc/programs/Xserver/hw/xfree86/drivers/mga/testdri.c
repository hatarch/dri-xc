/* testdri.c -- For MGA g200/g400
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
#include "mga_dri.h"
#include "mga_reg.h"
#include "mgareg_flags.h"

#define MGATRACE(x) printf x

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

typedef struct MGAClient {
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
    MGADRIPtr     priv;
    drmMagic      magic;
    unsigned long agpStart;

				/* Local information */
    int           fd;
    unsigned char *REG;
    unsigned char *FB;
    unsigned char *SAREA;
    unsigned char *AGP;
    unsigned char *ILOAD;
    Drawable      drawable;
    drmDrawable   hHWDrawable;
    XID           context;
    drmContext    hHWContext;
    drmBufMapPtr  bufs;
} MGAClientRec, *MGAClientPtr;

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

static void MGAMapRegion(int fd, drmHandle handle, drmSize size,
			 unsigned char **p)
{
    int ret = 0;

    ret = drmMap(fd, handle, size, (drmAddressPtr)p);
    printf("drmMap(0x%08lx, 0x%08x)     [%d]: %p\n", handle, size, ret, *p);
    cv(ret, -1, "drmMap");
}

static void MGAMapAllRegions(MGAClientPtr cr)
{
    MGADRIPtr p = cr->priv;
    
    MGAMapRegion(cr->fd, cr->fbHandle,      cr->fbSize,      &cr->FB);
    MGAMapRegion(cr->fd, cr->sareaHandle,   SAREA_MAX,       &cr->SAREA);
    MGAMapRegion(cr->fd, p->regs,           p->regsSize,     &cr->REG);
    MGAMapRegion(cr->fd, p->agp,      p->agpSize,      &cr->AGP);
    MGAMapRegion(cr->fd, p->iload,          p->iloadSize,    &cr->ILOAD);
    cr->bufs = drmMapBufs(cr->fd);
}

#define INREG8(addr) *(volatile CARD8 *)(cr->REG + (addr))
#define INREG16(addr) *(volatile CARD16 *)(cr->REG + (addr))
#define INREG(addr) *(volatile CARD32 *)(cr->REG + (addr))
#define OUTREG8(addr, val) *(volatile CARD8 *)(cr->REG + (addr)) = (val)
#define OUTREG16(addr, val) *(volatile CARD16 *)(cr->REG + (addr)) = (val)
#define OUTREG(addr, val) *(volatile CARD32 *)(cr->REG + (addr)) = (val)

#define GET_DMA_BUFFER(prv,dma,idx) \
    (prv)->bufs->list[(dma).request_list[0]].address

typedef struct {
   unsigned int *buf;
   unsigned int *real_buf;
   unsigned long phys;
   int idx;
   int size;
}mgaBufferInfo;

static void MGAGetDmaBuffer(MGAClientPtr cr, mgaBufferInfo *buf_info)
{
   int idx = 0;
   int size = 0;
   unsigned int *buf;
   drmDMAReq dma;
   int retcode;
   int temp;
   MGADRIPtr priv = cr->priv;

   
   printf( "Getting dma buffer\n");
   
   dma.context = cr->hHWContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = DRM_DMA_BLOCK;
   dma.request_count = 1;
   dma.request_size = 524288;
   dma.request_list = &idx;
   dma.request_sizes = &size;
   
   if ((retcode = drmDMA(cr->fd, &dma))) {
      printf("request drmDMA retcode = %d\n", retcode);
      exit(1);
   }

   buf = GET_DMA_BUFFER(cr, dma, idx);

   temp = dma.request_list[0];
   printf("Using buffer at %p\n", buf);
   buf_info->buf = buf;
   buf_info->real_buf = cr->AGP + 65536 + (temp * 524288);
   buf_info->phys = ((unsigned long)buf_info->real_buf - (unsigned long)cr->AGP) + priv->agpBase;
   printf("real_buf == %p\n", buf_info->real_buf);
   buf_info->idx = idx;
   buf_info->size = size;
}

static void MGASendBuffer(MGAClientPtr cr, mgaBufferInfo *buf_info)
{
   drmDMAReq dma;
   int retcode;
   
   dma.context = cr->hHWContext;
   dma.send_count = 1;
   dma.send_list = &buf_info->idx;
   dma.send_sizes = &buf_info->size;
   dma.flags = DRM_DMA_BLOCK;
   dma.request_count = 0;
   dma.request_list = NULL;
   dma.request_sizes = NULL;
   
   if ((retcode = drmDMA(cr->fd, &dma))) {
      printf("send drmDMA retcode = %d\n", retcode);
      exit(1);
   }
}

typedef struct _mga_primary_buffer {
           unsigned int *head;
           unsigned int *dma_ptr;
           unsigned char tempIndex[4];
           int outcount;
           int num_dwords;
           int max_dwords;
           unsigned long phys_head;
           int last_softrap;
           int first_time;
} mgaPrimBuf;

static mgaPrimBuf buffer;
static mgaPrimBuf sec_buffer;

typedef enum {
           TT_GENERAL,
           TT_BLIT,
           TT_VECTOR,
           TT_VERTEX
} transferType_t;

#define DWGREG0         0x1c00
#define DWGREG0_END     0x1dff
#define DWGREG1         0x2c00

#define ISREG0(r)       (r >= DWGREG0 && r <= DWGREG0_END)
#define ADRINDEX0(r)    (unsigned char)((r - DWGREG0) >> 2)
#define ADRINDEX1(r)    (unsigned char)(((r - DWGREG1) >> 2) | 0x80)
#define ADRINDEX(r)     (ISREG0(r) ? ADRINDEX0(r) : ADRINDEX1(r)) 

#define DMAOUTREG(reg, val) do {                        \
buffer.tempIndex[buffer.outcount]=ADRINDEX(reg);        \
buffer.dma_ptr[1+buffer.outcount] = val;                \
if( ++buffer.outcount == 4) {                           \
buffer.outcount = 0;                                    \
buffer.dma_ptr[0] = *(unsigned int *)buffer.tempIndex;           \
buffer.dma_ptr+=5;                                      \
buffer.num_dwords += 5;                                 \
}                                                       \
}while (0)

#define MGA_YDSTLEN(y,LEN)           DMAOUTREG(MGAREG_YDSTLEN,((y) << 16) | (LEN))
#define MGA_FXBNDRY(x1,x2)           DMAOUTREG(MGAREG_FXBNDRY,((x2) << 16) | (x1))
#define MGA_DWGCTL_EXEC(x)           DMAOUTREG(MGAREG_DWGCTL+MGAREG_MGA_EXEC,x)
#define MGAREG_MGA_EXEC		     0x0100
#define MGAPACKCOLOR565(r,g,b) \
  ((((r) & 0xf8) << 8) | (((g) & 0xfc) << 3) | (((b) & 0xf8) >> 3))
#define PDEA_pagpxfer_enable 0x2
#define MGA_SYNC_TAG         0x423f4230
#define MGAREG_SECADDRESS 0x2c40
#define MGAREG_SECEND 0x2c44
#define MGAREG_DWGSYNC 0x2c4c
#define MGAREG_PRIMADDRESS 0x1e58
#define MGAREG_PRIMEND 0x1e5c

static void VisualDmaTest(MGAClientPtr cr) 
{
   mgaBufferInfo buf_info;
   mgaBufferInfo buf_info2;
   int *test;
   int cmd;
   int *destPtr;
   int i,j,k,l,r,g,b;
   
   test = malloc(32*1024*1024);
   MGAGetDmaBuffer(cr, &buf_info2);
   memset(&buffer, 0, sizeof(mgaPrimBuf));
   buffer.head = buffer.dma_ptr = buf_info2.real_buf;
   buffer.phys_head = buf_info2.phys;
   memset(&sec_buffer, 0, sizeof(mgaPrimBuf));
   MGAGetDmaBuffer(cr, &buf_info);
   sec_buffer.head = sec_buffer.dma_ptr = buf_info.real_buf;
   sec_buffer.phys_head = buf_info.phys;
   
   for(j = 0; j <1280-512; j+=5) {
      destPtr = sec_buffer.head;
      
      for(i = 0; i <512; i++) {
	 for(k = 0; k < 256; k++) {
	    int pix;
	    r = i * 255 /512;
	    g = k * 255 /256;
	    b = 128;
	    pix = MGAPACKCOLOR565(r,g,b) |
	      ( MGAPACKCOLOR565(r,g,b) << 16);
	    *destPtr++ = pix;
	 }
      }
      /* XY destination, linear iload */
      cmd = DC_opcod_iload | 		/* image load */
	DC_atype_rpl |			/* raster replace mode */
	DC_linear_linear | 		/* linear source */
	DC_bltmod_bfcol |		/* source data is pre-formatted color */
	(0xC << DC_bop_SHIFT)  | 	/* use source bit op */
	DC_sgnzero_enable |		/* normal scanning direction */
	DC_shftzero_enable |	        /* required for iload */
	DC_clipdis_enable;		/* don't use the clip rect */

	for ( i = 0 ; i < 512 ; i+=20 ) {

	   MGA_YDSTLEN( i, 512 );	/* top to bottom */
	   MGA_FXBNDRY( j, 511+j );	/* full width */
	   
	   DMAOUTREG( MGAREG_AR0, 512 * 512 - 1); /* source pixel count */
	   DMAOUTREG( MGAREG_AR3, 0 );	       /* required */
	   DMAOUTREG( MGAREG_DMAPAD, 0);
	   DMAOUTREG( MGAREG_DMAPAD, 0);
	   DMAOUTREG( MGAREG_DMAPAD, 0);
	   MGA_DWGCTL_EXEC(cmd);
	   DMAOUTREG(MGAREG_DMAPAD, 0);
	   DMAOUTREG(MGAREG_DMAPAD, 0);
	   DMAOUTREG(MGAREG_SECADDRESS, sec_buffer.phys_head | TT_BLIT);
	   DMAOUTREG(MGAREG_SECEND, (sec_buffer.phys_head + 524288) | PDEA_pagpxfer_enable);
	   DMAOUTREG(MGAREG_DMAPAD, 0);
	   DMAOUTREG(MGAREG_DMAPAD, 0);
	   DMAOUTREG(MGAREG_DMAPAD, 0);
	   DMAOUTREG(MGAREG_DWGSYNC, 0);
	   printf("Trying for lock\n");
	   DRM_LIGHT_LOCK(cr->fd, cr->SAREA, cr->hHWContext);
	   printf("Locked\n");
	   OUTREG(MGAREG_DWGSYNC, MGA_SYNC_TAG);
	   while(INREG(MGAREG_DWGSYNC) != MGA_SYNC_TAG) {
	     printf("waiting on sync\n");
	      for ( l = 0 ; l < 1*1024*1024 ; l++ ) {
		 test[l] = test[(l+(1*1024*1024/512))&(3*1024*1024-1)];
	      }
	   }

	   OUTREG(MGAREG_PRIMADDRESS, buffer.phys_head | TT_GENERAL);
	   OUTREG(MGAREG_PRIMEND, 
		  (buffer.phys_head + (buffer.num_dwords * sizeof(unsigned long))) | PDEA_pagpxfer_enable);
	   while(INREG(MGAREG_DWGSYNC) == MGA_SYNC_TAG) {
	     printf("waiting on sync2\n");
	      for ( l = 0 ; l < 1*1024*1024 ; l++ ) {
		 test[l] = test[(l+(1*1024*1024/512))&(3*1024*1024-1)];
	      }	     
	   }
	   buffer.num_dwords = 0; 
	   buffer.outcount = 0;
           buffer.dma_ptr = buffer.head;
	   
	   printf("Trying to unlock\n");
	   DRM_UNLOCK(cr->fd, cr->SAREA, cr->hHWContext);
	   printf("Unlocked\n");
	   
	   /* send the secondary data */

#if 0
	   buf_info.size = 524288;
	   MGASendBuffer(cr, &buf_info);
#endif
	}
      /* pound on memory some */

   }
   free( test ); 
}

int main(int argc, char **argv)
{
   int                  c;
   int                  verbose_flag   = 0;
   MGAClientRec         cr;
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
   XSetBackground(cr.display, gc, 
		  BlackPixel(cr.display, DefaultScreen(cr.display)));
   XSetForeground(cr.display, gc, 
		  WhitePixel(cr.display, DefaultScreen(cr.display)));
   XSetLineAttributes(cr.display, gc, 1, LineSolid, CapRound, JoinRound);
   
   gc2 = XCreateGC(cr.display, w, 0, NULL);
   XSetBackground(cr.display, gc2, 
		  WhitePixel(cr.display, DefaultScreen(cr.display)));
   XSetForeground(cr.display, gc2, 
		  BlackPixel(cr.display, DefaultScreen(cr.display)));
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
   
   MGAMapAllRegions(&cr);

				/* FIXME: we'll hardcode 0 for everything
                                   for now, but the server should pass the
                                   offsets to the client. */
   cr.agpStart    = 0;
#if 0    
   DRM_LIGHT_LOCK(cr.fd, cr.SAREA, cr.hHWContext);
   /* Do something here */
#endif
   VisualDmaTest(&cr);
#if 0
   DRM_UNLOCK(cr.fd, cr.SAREA, cr.hHWContext);
#endif

				/* Cleanup */
   ret = drmClose(cr.fd);
   printf("drmClose                           [%d]\n", ret);
    
   ret = XF86DRICloseConnection(cr.display, cr.screen);
   printf("XF86DRICloseConnection             [%d]\n", ret);

   XCloseDisplay(cr.display);

   return 0;
}
