/**************************************************************************

Copyright 1998-1999 Precision Insight, Inc., Cedar Park, Texas.
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sub license, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice (including the
next paragraph) shall be included in all copies or substantial portions
of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT.
IN NO EVENT SHALL PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR
ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Daryll Strauss <daryll@precisioninsight.com>
 *
 * $PI: $
 */

#ifdef GLX_DIRECT_RENDERING

#include <X11/Xlibint.h>
#include <glide.h>
#include "i810_init.h"
#include "context.h"
#include "vbxform.h"
#include "matrix.h"

XMesaContext        gCC     = 0;
i810ContextPtr     *i810Ctx = 0;

static int count_bits(unsigned int n)
{
   int bits = 0;

   while (n > 0) {
      if (n & 1) bits++;
      n >>= 1;
   }
   return bits;
}

/* These functions are accessed by dlsym from dri_mesa_init.c:
 *
 * XMesaInitDriver
 * XMesaResetDriver
 * XMesaCreateVisual
 * XMesaDestroyVisual
 * XMesaCreateContext 
 * XMesaDestroyContext
 * XMesaCreateWindowBuffer
 * XMesaCreatePixmapBuffer
 * XMesaDestroyBuffer
 * XMesaSwapBuffers
 * XMesaMakeCurrent
 *
 * So this is kind of the public interface to the driver.  The driver
 * uses the X11 mesa driver context as a kind of wrapper around its
 * own driver context - but there isn't much justificiation for doing
 * it that way - the DRI might as well use a (void *) to refer to the
 * driver contexts.  Nothing in the X context really gets used.
 */


GLboolean XMesaInitDriver(__DRIscreenPrivate *driScrnPriv)
{
   i810ScreenPrivate *gsp;

   /* Allocate the private area */
   gsp = (i810ScreenPrivate *)Xmalloc(sizeof(i810ScreenPrivate));
   if (!gsp) return GL_FALSE;

   gsp->driScrnPriv = driScrnPriv;

   driScrnPriv->private = (void *)gsp;

   if (!i810MapAllRegions(driScrnPriv)) {
      Xfree(driScrnPriv->private);
      return GL_FALSE;
   }

   return GL_TRUE;
}

/* Accessed by dlsym from dri_mesa_init.c
 */
void XMesaResetDriver(__DRIscreenPrivate *driScrnPriv)
{
   i810UnmapAllRegions(driScrnPriv); /* in i810_init.c */
   Xfree(driScrnPriv->private);
}

/* Accessed by dlsym from dri_mesa_init.c
 */
XMesaVisual XMesaCreateVisual(XMesaDisplay *display,
			      XMesaVisualInfo visinfo,
			      GLboolean rgb_flag,
			      GLboolean alpha_flag,
			      GLboolean db_flag,
			      GLboolean stereo_flag,
			      GLboolean ximage_flag,
			      GLint depth_size,
			      GLint stencil_size,
			      GLint accum_size,
			      GLint level)
{
   XMesaVisual v;

   /* Only RGB visuals are supported on the I810 boards */
   if (!rgb_flag) return 0;

   v = (XMesaVisual)Xmalloc(sizeof(struct xmesa_visual));
   if (!v) return 0;

   v->visinfo = (XVisualInfo *)Xmalloc(sizeof(*visinfo));
   if(!v->visinfo) {
      Xfree(v);
      return 0;
   }
   memcpy(v->visinfo, visinfo, sizeof(*visinfo));

   v->display = display;
   v->level = level;
  
   v->gl_visual = (GLvisual *)Xmalloc(sizeof(GLvisual));
   if (!v->gl_visual) {
      Xfree(v->visinfo);
      XFree(v);
      return 0;
   }

   v->gl_visual->RGBAflag   = rgb_flag;
   v->gl_visual->DBflag     = db_flag;
   v->gl_visual->StereoFlag = stereo_flag;

   v->gl_visual->RedBits   = count_bits(visinfo->red_mask);
   v->gl_visual->GreenBits = count_bits(visinfo->green_mask);
   v->gl_visual->BlueBits  = count_bits(visinfo->blue_mask);
   v->gl_visual->AlphaBits = 0; /* Not currently supported */

   v->gl_visual->AccumBits   = accum_size;
   v->gl_visual->DepthBits   = depth_size;
   v->gl_visual->StencilBits = stencil_size;

   return v;
}

void XMesaDestroyVisual(XMesaVisual v)
{
   Xfree(v->gl_visual);
   Xfree(v->visinfo);
   Xfree(v);
}

XMesaContext XMesaCreateContext(XMesaVisual v, XMesaContext share_list,
				__DRIcontextPrivate *driContextPriv)
{
   XMesaContext c;
   i810ContextPtr cPriv;
   __DRIscreenPrivate *driScrnPriv = driContextPriv->driScreenPriv;
   i810ScreenPrivate *sPriv = (i810ScreenPrivate *)driScrnPriv->private;
   I810SAREAPriv *saPriv;
   GLcontext *shareCtx;
/*     int **fifoPtr; */

   c = (XMesaContext)Xmalloc(sizeof(struct xmesa_context));
   if (!c) return 0;

   c->driContextPriv = driContextPriv;
   c->xm_visual = v;
   c->xm_buffer = 0; /* Set by MakeCurrent */
   c->display = v->display;

   cPriv = (i810ContextPtr)Xmalloc(sizeof(i810Context));
   if (!cPriv) {
      Xfree(c);
      return NULL;
   }

   cPriv->hHWContext = driContextPriv->hHWContext;
   cPriv->i810ScrnPriv = sPriv;
   c->private = (void *)cPriv;

   cPriv->glVis=v->gl_visual;
   cPriv->glBuffer=gl_create_framebuffer(v->gl_visual);
   cPriv->screen_width=sPriv->width;
   cPriv->screen_height=sPriv->height;

   cPriv->new_state = ~0;

   if (share_list)
      shareCtx=((i810ContextPtr)(share_list->private))->glCtx;
   else
      shareCtx=0;
   cPriv->glCtx=gl_create_context(v->gl_visual, shareCtx, (void*)cPriv, GL_TRUE);
   cPriv->initDone=GL_FALSE;

   saPriv=(I810SAREAPriv*)((void*)driScrnPriv->pSAREA+sizeof(XF86DRISAREARec));


   fprintf(stderr, "would call grDRIOpen here\n");


/*
  grDRIOpen(driScrnPriv->pFB, sPriv->regs.map, sPriv->deviceID, 
  sPriv->width, sPriv->height, sPriv->mem, sPriv->cpp, sPriv->stride,
  sPriv->fifoOffset, sPriv->fifoSize, sPriv->fbOffset,
  sPriv->backOffset, sPriv->depthOffset, sPriv->textureOffset, 
  sPriv->textureSize, &saPriv->fifoPtr, &saPriv->fifoRead);
*/

   return c;
}

void XMesaDestroyContext(XMesaContext c)
{
   i810ContextPtr cPriv;

   cPriv=(i810ContextPtr)c->private;
   if (cPriv) {
      gl_destroy_context(cPriv->glCtx);
      gl_destroy_framebuffer(cPriv->glBuffer);
   }
}

XMesaBuffer XMesaCreateWindowBuffer(XMesaVisual v, XMesaWindow w,
				    __DRIdrawablePrivate *driDrawPriv)
{
  return (XMesaBuffer)1;
}

XMesaBuffer XMesaCreatePixmapBuffer(XMesaVisual v, XMesaPixmap p,
				    XMesaColormap c, 
				    __DRIdrawablePrivate *driDrawPriv)
{
  return (XMesaBuffer)1;
}

void XMesaDestroyBuffer(XMesaBuffer b)
{
}

void XMesaSwapBuffers(XMesaBuffer b)
{
   FxI32 result;
   XMesaContext *xmc = b->xm_context;
   i810ContextPtr imesa;
   
   if (!xmc || !xmc->private) return;

   imesa = (i810ContextPtr) xmc->private;

   fprintf(stderr, "imesa %x i810Ctx %x\n", imesa, i810Ctx );

   FLUSH_VB( imesa->glCtx, "swap buffers" );

   if (imesa->haveDoubleBuffer) {
      i810BackToFront(imesa);
      i810Ctx->stats.swapBuffer++;
   } else {
      fprintf(stderr, "No double buffer\n");
   }
}

/* This looks buggy to me:
 */
GLboolean XMesaMakeCurrent(XMesaContext c, XMesaBuffer b)
{
   __DRIdrawablePrivate *driDrawPriv;

   if (c) {
      if (c==gCC) return GL_TRUE;
      gCC     = c;
      i810Ctx = (i810ContextPtr)c->private;

      fprintf(stderr, "Make current\n");
      driDrawPriv = c->driContextPriv->driDrawablePriv;
      if (!i810Ctx->initDone) {
	 i810Ctx->width=driDrawPriv->w;
	 i810Ctx->height=driDrawPriv->h;
	 if (!i810InitHW(c)) return GL_FALSE;
	 /* Zap the width to force XMesaWindowMoved to execute */
	 i810Ctx->width=0;
      }
      FX_grSstSelect(i810Ctx->board);
      XMesaWindowMoved();

      FX_grGlideSetState((GrState*)i810Ctx->state);
      gl_make_current(i810Ctx->glCtx, i810Ctx->glBuffer);
      fxSetupDDPointers(i810Ctx->glCtx);
      if (!i810Ctx->glCtx->Viewport.Width)
	 gl_Viewport(i810Ctx->glCtx, 0, 0, driDrawPriv->w, driDrawPriv->h);
   } else {
      gl_make_current(0,0);
      gCC     = NULL;
      i810Ctx = NULL;
   }
   return GL_TRUE;
}

void i810XMesaWindowMoved( XMesaContext xmc ) 
{
   i810ContextPtr imesa = (i810ContextPtr) xmc->private;
   __DRIdrawablePrivate *dPriv = xmc->driContextPriv->driDrawablePriv;
   GLcontext *ctx=imesa->glCtx;

/*     grDRIPosition(dPriv->x, dPriv->y, dPriv->w, dPriv->h, */
/*  		 dPriv->numClipRects, dPriv->pClipRects); */


   imesa->numClipRects=dPriv->numClipRects;
   imesa->pClipRects=dPriv->pClipRects;
   if (dPriv->x!=imesa->x_offset || dPriv->y!=imesa->y_offset ||
       dPriv->w!=imesa->width || dPriv->h!=imesa->height) {
      imesa->x_offset=dPriv->x;
      imesa->y_offset=dPriv->y;
      imesa->width=dPriv->w;
      imesa->height=dPriv->h;
      imesa->y_delta=imesa->screen_height-imesa->y_offset-imesa->height;
   }
   switch (dPriv->numClipRects) {
   case 0:
      imesa->clipMinX=dPriv->x;
      imesa->clipMaxX=dPriv->x+dPriv->w;
      imesa->clipMinY=dPriv->y;
      imesa->clipMaxY=dPriv->y+dPriv->h;
      fxSetScissorValues(ctx);
      imesa->needClip=0;
      break;
   case 1:
      imesa->clipMinX=dPriv->pClipRects[0].x1;
      imesa->clipMaxX=dPriv->pClipRects[0].x2;
      imesa->clipMinY=dPriv->pClipRects[0].y1;
      imesa->clipMaxY=dPriv->pClipRects[0].y2;
      fxSetScissorValues(ctx);
      imesa->needClip=0;
      break;
   default:
      imesa->needClip=1;
   }
}

void i810XMesaUpdateState(XMesaContext *xmc, int windowMoved) {
  __DRIdrawablePrivate *dPriv = xmc->driContextPriv->driDrawablePriv;
  __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;
  I810SAREAPriv *saPriv=(I810SAREAPriv*)(((char*)sPriv->pSAREA)+sizeof(XF86DRISAREARec));

  /* fprintf(stderr, "In FifoPtr=%d FifoRead=%d\n", saPriv->fifoPtr, saPriv->fifoRead); */
  if (saPriv->fifoOwner!=dPriv->driContextPriv->hHWContext) {
    grDRIImportFifo(saPriv->fifoPtr, saPriv->fifoRead);
  }
  if (saPriv->ctxOwner!=dPriv->driContextPriv->hHWContext) {
    grDRIInvalidateAll();
    /* This shouldn't be needed if the state is reset by Glide */
    /* FX_grConstantColorValue_NoLock(FXCOLOR4(&i810Ctx->constColor)); */
  }
  if (saPriv->texOwner!=dPriv->driContextPriv->hHWContext) {
    fxTMRestoreTextures(i810Ctx);
  }
  if (windowMoved)
    XMesaWindowMoved( xmc );
}

void i810XMesaSetSAREA( XMesaContext *xmc ) {
  __DRIdrawablePrivate *dPriv = xmc->driContextPriv->driDrawablePriv;
  __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;
  I810SAREAPriv *saPriv=(I810SAREAPriv*)(((char*)sPriv->pSAREA)+sizeof(XF86DRISAREARec));

  saPriv->fifoOwner=dPriv->driContextPriv->hHWContext;
  saPriv->ctxOwner=dPriv->driContextPriv->hHWContext;
  saPriv->texOwner=dPriv->driContextPriv->hHWContext;
  grDRIResetSAREA();
  /* fprintf(stderr, "Out FifoPtr=%d FifoRead=%d\n", saPriv->fifoPtr, saPriv->fifoRead); */
}

#endif
