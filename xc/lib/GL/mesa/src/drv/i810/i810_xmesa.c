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
 *   Daryll Strauss <daryll@precisioninsight.com> -- tdfx original.
 *   Keith Whitwell <keithw@precisioninsight.com> -- port to i810.
 *
 * $PI: $
 */

#ifdef GLX_DIRECT_RENDERING

#include <X11/Xlibint.h>
#include <stdio.h>

#include "i810_init.h"
#include "context.h"
#include "vbxform.h"
#include "matrix.h"
#include "simple_list.h"

#include "i810dd.h"
#include "i810state.h"
#include "i810tex.h"
#include "i810span.h"
#include "i810depth.h"
#include "i810tris.h"
#include "i810swap.h"

#include "i810_dri.h"

XMesaContext        gCC     = 0;
i810ContextPtr      i810Ctx = 0;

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
   GLcontext *ctx;
   XMesaContext c;
   i810ContextPtr imesa;
   __DRIscreenPrivate *driScrnPriv = driContextPriv->driScreenPriv;
   i810ScreenPrivate *i810Screen = (i810ScreenPrivate *)driScrnPriv->private;
   GLcontext *shareCtx = 0;
   static int onetimeinit = 1;

   c = (XMesaContext)Xmalloc(sizeof(struct xmesa_context));
   if (!c) {
      return 0;
   }

   imesa = (i810ContextPtr)Xmalloc(sizeof(i810Context));
   if (!imesa) {
      Xfree(c);
      return 0;
   }

   c->driContextPriv = driContextPriv;
   c->xm_visual = v;
   c->xm_buffer = 0; /* Set by MakeCurrent */
   c->display = v->display;
   c->private = (void *)imesa;

   if (share_list)
      shareCtx=((i810ContextPtr)(share_list->private))->glCtx;

   ctx = imesa->glCtx = gl_create_context(v->gl_visual, shareCtx, 
					  (void*)imesa, GL_TRUE);

   /* Dri stuff
    */
   imesa->hHWContext = driContextPriv->hHWContext;
   imesa->i810Screen = i810Screen;
   imesa->glBuffer=gl_create_framebuffer(v->gl_visual);


   imesa->haveDoubleBuffer=GL_TRUE; /* Bogus??? */
   imesa->needClip=1;

   /* Utah stuff
    */
   imesa->renderindex = -1;		/* impossible value */
   imesa->new_state = ~0;
   imesa->reg_dirty = ~0;

   make_empty_list(&imesa->SwappedOut);
   make_empty_list(&imesa->TexObjList);
   
   imesa->TextureMode = ctx->Texture.Unit[0].EnvMode;
   imesa->CurrentTexObj[0] = 0;
   imesa->CurrentTexObj[1] = 0;
   
   i810DDExtensionsInit( ctx );

   i810DDInitStateFuncs( ctx );
   i810DDInitTextureFuncs( ctx );
   i810DDInitSpanFuncs( ctx );
   i810DDInitDepthFuncs( ctx );
   i810DDInitDriverFuncs( ctx );


   ctx->Driver.TriangleCaps = (DD_TRI_CULL|
			       DD_TRI_LIGHT_TWOSIDE|
			       DD_TRI_OFFSET);

   /* Ask mesa to clip fog coordinates for us.
    */
   ctx->TriangleCaps |= DD_CLIP_FOG_COORD;

   ctx->Shared->DefaultD[2][0].DriverData = 0;
   ctx->Shared->DefaultD[2][1].DriverData = 0;

   if (ctx->VB) 
      i810DDRegisterVB( ctx->VB );

   if (ctx->NrPipelineStages)
      ctx->NrPipelineStages =
	 i810DDRegisterPipelineStages(ctx->PipelineStage,
				      ctx->PipelineStage,
				      ctx->NrPipelineStages);

   i810DDInitState( imesa );

   if (onetimeinit) {
      i810DDTrifuncInit();
      i810DDSetupInit();
      onetimeinit = 0;
   }

   return c;
}

void XMesaDestroyContext(XMesaContext c)
{
   i810ContextPtr imesa = (i810ContextPtr) c->private;

   if (imesa) {
      i810TextureObjectPtr next_t, t;

      gl_destroy_context(imesa->glCtx);
      gl_destroy_framebuffer(imesa->glBuffer);

      foreach_s (t, next_t, &(imesa->TexObjList))
	 i810DestroyTexObj(imesa, t);

      foreach_s (t, next_t, &(imesa->SwappedOut))
	 i810DestroyTexObj(imesa, t);

      Xfree(imesa);

      c->private = 0;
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
   XMesaContext xmc = b->xm_context;
   i810ContextPtr imesa = (i810ContextPtr) xmc->private;

   FLUSH_VB( imesa->glCtx, "swap buffers" );

   if (imesa->haveDoubleBuffer) {
      i810SwapBuffers(imesa);
   } else {
      fprintf(stderr, "No double buffer\n");
   }
}


static void i810XMesaWindowMoved( XMesaContext xmc ) 
{
   i810ContextPtr imesa = (i810ContextPtr) xmc->private;
   __DRIdrawablePrivate *dPriv = xmc->driContextPriv->driDrawablePriv;
   __DRIscreenPrivate *driScrnPriv = xmc->driContextPriv->driScreenPriv;
   i810ScreenPrivate *i810Screen = (i810ScreenPrivate *)driScrnPriv->private;
   int x0, x1, y0, y1;

   /* Need to set up the drawing rectangle here: 
    */
   
   
   /* Single onscreen drawing rectangle, normally the window clipped
    * to screen dimensions, but might also include the single scissor
    * rect from GL:
    */
   x0 = dPriv->x;
   y0 = dPriv->y;
   x1 = x0 + dPriv->w;
   y1 = y0 + dPriv->h;
   
   if (x0 < 0) x0 = 0;
   if (y0 < 0) y0 = 0;
   if (x1 > i810Screen->width-1) x1 = i810Screen->width-1;
   if (y1 > i810Screen->height-1) y1 = i810Screen->height-1;

   /* TODO: clip again to GL scissor values.
    */
   imesa->BufferSetup[I810_DESTREG_DR2] = ((y0<<16) | x0);
   imesa->BufferSetup[I810_DESTREG_DR3] = ((y1<<16) | x1);

   /* Real origin of the window - may be offscreen
    */
   imesa->BufferSetup[I810_DESTREG_DR4] = ((dPriv->y<<16) | dPriv->x);
   imesa->dirty |= I810_UPLOAD_BUFFERS;

/*     imesa->numClipRects=dPriv->numClipRects; */
/*     imesa->pClipRects=dPriv->pClipRects; */
/*     if (dPriv->x!=imesa->x_offset || dPriv->y!=imesa->y_offset || */
/*         dPriv->w!=imesa->width || dPriv->h!=imesa->height) { */
/*        imesa->x_offset=dPriv->x; */
/*        imesa->y_offset=dPriv->y; */
/*        imesa->width=dPriv->w; */
/*        imesa->height=dPriv->h; */
/*        imesa->y_delta=imesa->screen_height-imesa->y_offset-imesa->height; */
/*     } */

   switch (dPriv->numClipRects) {
   case 0:
      imesa->clipMinX=dPriv->x;
      imesa->clipMaxX=dPriv->x+dPriv->w;
      imesa->clipMinY=dPriv->y;
      imesa->clipMaxY=dPriv->y+dPriv->h;
      i810EmitScissorValues(imesa);
      imesa->needClip=0;
      break;
   case 1:
      imesa->clipMinX=dPriv->pClipRects[0].x1;
      imesa->clipMaxX=dPriv->pClipRects[0].x2;
      imesa->clipMinY=dPriv->pClipRects[0].y1;
      imesa->clipMaxY=dPriv->pClipRects[0].y2;
      i810EmitScissorValues(imesa);
      imesa->needClip=0;
      break;
   default:
      imesa->needClip=1;
   }
}


/* This looks buggy to me - the 'b' variable isn't used anywhere...
 * Hmm - It seems that the drawable is already hooked in to
 * driDrawablePriv.  
 *
 * But why are we doing context initialization here???
 */
GLboolean XMesaMakeCurrent(XMesaContext c, XMesaBuffer b)
{

   if (c==gCC) return GL_TRUE;

   if (c) {
      __DRIdrawablePrivate *dPriv = c->driContextPriv->driDrawablePriv;
      gCC     = c;
      i810Ctx = (i810ContextPtr)c->private;

      fprintf(stderr, "Make current\n");

      gl_make_current(i810Ctx->glCtx, i810Ctx->glBuffer);
      i810Ctx->reg_dirty = ~0;

      /* This should be done in context creation:
       */
      i810XMesaWindowMoved( gCC );

      /* Why is this here???
       */
      if (!i810Ctx->glCtx->Viewport.Width)
	 gl_Viewport(i810Ctx->glCtx, 0, 0, dPriv->w, dPriv->h);

   } else {
      gl_make_current(0,0);
      gCC     = NULL;
      i810Ctx = NULL;
   }
   return GL_TRUE;
}


void i810XMesaUpdateState(XMesaContext xmc, int windowMoved) {
   i810ContextPtr imesa = (i810ContextPtr)xmc->private;
   __DRIdrawablePrivate *dPriv = xmc->driContextPriv->driDrawablePriv;
   __DRIscreenPrivate *i810Screen = dPriv->driScreenPriv;
   I810SAREAPriv *saPriv=(I810SAREAPriv*)(((char*)i810Screen->pSAREA)+
					  sizeof(XF86DRISAREARec));


   int me = dPriv->driContextPriv->hHWContext;

   /* If another client has touched the ringbuffer, need to update 
    * where we think the pointers are:
    */
   if (saPriv->ringOwner != me) {
      i810glx.c_ringlost++;
      imesa->dirty |= I810_REFRESH_RING;
   }
      
   /* If we lost context, need to dump all registers to hardware.
    * Note that we don't care about 2d contexts, even if they perform
    * accelerated commands, so the DRI locking in the X server is even
    * more broken than usual.
    */
   if (saPriv->ctxOwner != me) {
      i810glx.c_ctxlost++;
      imesa->reg_dirty = ~0;
      imesa->dirty |= I810_UPLOAD_CTX;
   }

   /* There is no managment of sharing texture space between
    * contexts - if there are two contexts, they kick each others
    * textures out as they become resident.
    */
   if (saPriv->texOwner != me) {
      i810glx.c_texlost++;
      i810TexturesGone(imesa);

      imesa->dirty |= (I810_UPLOAD_TEX0IMAGE |
		       I810_UPLOAD_TEX1IMAGE);
   }

   /* If the window moved, may need to set a new cliprect now.
    */
   if (windowMoved) 
      i810XMesaWindowMoved( xmc );

   saPriv->ctxOwner=me;
   saPriv->texOwner=me;
   saPriv->ringOwner=me;
}


#endif
