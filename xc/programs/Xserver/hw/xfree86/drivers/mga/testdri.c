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
    MGAMapRegion(cr->fd, p->agpHandle,      p->agpSize,      &cr->AGP);
    MGAMapRegion(cr->fd, p->iload,          p->iloadSize,    &cr->ILOAD);
}

#define INREG8(addr) *(volatile CARD8 *)(cr->REG + (addr))
#define INREG16(addr) *(volatile CARD16 *)(cr->REG + (addr))
#define INREG(addr) *(volatile CARD32 *)(cr->REG + (addr))
#define OUTREG8(addr, val) *(volatile CARD8 *)(cr->REG + (addr)) = (val)
#define OUTREG16(addr, val) *(volatile CARD16 *)(cr->REG + (addr)) = (val)
#define OUTREG(addr, val) *(volatile CARD32 *)(cr->REG + (addr)) = (val)

#if 0
typedef _mga_primary_buffer {
           u32 *head;
           u32 *dma_ptr;
           u8 tempIndex[4];
           int outcount;
           int num_dwords;
           int max_dwords;
           unsigned long phys_head;
           int last_softrap;
           u8 first_time;
} mgaPrimBuf;

static mgaPrimBuf buffer;
typedef enum {
           TT_GENERAL,
           TT_BLIT,
           TT_VECTOR,
           TT_VERTEX
} transferType_t;

#define DWGREG0         0x1c00
#define DWGREG0_END     0x1dff

#define ISREG0(r)       (r >= DWGREG0 && r <= DWGREG0_END)
#define ADRINDEX0(r)    (u8)((r - DWGREG0) >> 2)
#define ADRINDEX1(r)    (u8)(((r - DWGREG1) >> 2) | 0x80)
#define ADRINDEX(r)     (ISREG0(r) ? ADRINDEX0(r) : ADRINDEX1(r)) 

#define DMAOUTREG(reg, val) do {                        \
buffer.tempIndex[buffer.outcount]=ADRINDEX(reg);        \
buffer.dma_ptr[1+buffer.outcount] = val;                \
if( ++buffer.outcount == 4) {                           \
buffer.outcount = 0;                                    \
buffer.dma_ptr[0] = *(u32 *)buffer.tempIndex;           \
buffer.dma_ptr+=5;                                      \
buffer.num_dwords += 5;                                 \
}                                                       \
}while (0)

/*
 * VisualDmaTest
 * This will scroll a half meg image on the screen using dma
 */
static void VisualDmaTest( void ) {
	int	*dest, *destPtr;
	int	cmd;
	int	i, j, k, r, g, b;
	DMALOCALS;
	int	*test;
	
	test = malloc( 16*1024*1024 );
	
	/* start the primary commands */
	for ( j = 0 ; j < 1280-512 ; j += 5 ) {
	
	dest = mgaAllocSecondaryBuffer( 512*256 );
	mgaglx.warp_serieStart = mgaAllocSecondaryBuffer(0);	// FIXME: do this better...

	/* fill in the secondary buffer */
	destPtr = dest;
        for ( i = 0 ; i < 512 ; i++ ) {
		for ( k = 0 ; k < 256 ; k++ ) {
			int	pix;
			
			r = i * 255 / 512;
			g = k * 255 / 256;
			b = 128;
			pix = MGAPACKCOLOR565(r,g,b) |  
				( MGAPACKCOLOR565(r,g,b) << 16 );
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
	 	DC_shftzero_enable |	/* required for iload */
	 	DC_clipdis_enable;		/* don't use the clip rect */

	for ( i = 0 ; i < 512 ; i+=20 ) {
		MGADMAGETPTR( 20 );

		MGADMA_YDSTLEN( i, 512 );	/* top to bottom */
		MGADMA_FXBNDRY( j, 511+j );	/* full width */

		DMAOUTREG( MGAREG_AR0, 512 * 512 - 1);	/* source pixel count */
		DMAOUTREG( MGAREG_AR3, 0 );			/* required */
	
		/* pad if needed so the exec is at the end of a quad */
		DMAOUTREG( MGAREG_DMAPAD, 0 );
		DMAOUTREG( MGAREG_DMAPAD, 0 );
		DMAOUTREG( MGAREG_DMAPAD, 0 );
		
		MGADMA_DWGCTL_EXEC(cmd);
	
		DMAADVANCE();

		/* send the secondary data */	
		mgaSecondaryDma( TT_BLIT, dest, 512*256 );
	}
	
	mgaDmaFlush();
	
		/* pound on memory some */
		for ( i = 0 ; i < 4*1024*1024 ; i++ ) {
			test[i] = test[(i+2*1024*1024)&(4*1024*1024-1)];
		}
//mgaFlushRealDma();
	}

	free( test );
}


/* Visual dma test */
static void mga_visual_dma_test(MGAClientPtr cr)
{
/* Create false buffers for dma */
   VisualDmaTest();
}

#endif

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

    MGAMapAllRegions(&cr);

				/* FIXME: we'll hardcode 0 for everything
                                   for now, but the server should pass the
                                   offsets to the client. */
    cr.agpStart    = 0;
    
    DRM_LIGHT_LOCK(cr.fd, cr.SAREA, cr.hHWContext);
	/* Do something here */
#if 0
    mga_visual_dma_test(&cr);
#endif
    DRM_UNLOCK(cr.fd, cr.SAREA, cr.hHWContext);


				/* Cleanup */
    ret = drmClose(cr.fd);
    printf("drmClose                           [%d]\n", ret);
    
    ret = XF86DRICloseConnection(cr.display, cr.screen);
    printf("XF86DRICloseConnection             [%d]\n", ret);

    XCloseDisplay(cr.display);

    return 0;
}
