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
#include <stdio.h>

#include "mga_xmesa.h"
#include "context.h"
#include "vbxform.h"
#include "matrix.h"
#include "simple_list.h"

#include "mgadd.h"
#include "mgastate.h"
#include "mgatex.h"
#include "mgaspan.h"
#include "mgadepth.h"
#include "mgatris.h"
#include "mgaswap.h"

#include "xf86dri.h"
#include "mga_dri.h"
#include "mga_init.h"

#ifdef DEBUG_LOCKING
char *prevLockFile=0;
int prevLockLine=0;
#endif


XMesaContext        gCC     = 0;
mgaContextPtr      mgaCtx = 0;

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
   mgaScreenPrivate *gsp;

   /* Allocate the private area */
   gsp = (mgaScreenPrivate *)Xmalloc(sizeof(mgaScreenPrivate));
   if (!gsp) return GL_FALSE;

   gsp->driScrnPriv = driScrnPriv;

   driScrnPriv->private = (void *)gsp;

   if (!mgaMapAllRegions(driScrnPriv)) {
      Xfree(driScrnPriv->private);
      return GL_FALSE;
   }

   /* Other mgaglx stuff, too??
    */
   mgaglx.warp_serieStart = 0;
   mgaglx.warp_index = -1;	

   return GL_TRUE;
}

/* Accessed by dlsym from dri_mesa_init.c
 */
void XMesaResetDriver(__DRIscreenPrivate *driScrnPriv)
{
   mgaUnmapAllRegions(driScrnPriv); /* in mga_init.c */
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

   /* Only RGB visuals are supported on the MGA boards */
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
   mgaContextPtr mmesa;
   __DRIscreenPrivate *driScrnPriv = driContextPriv->driScreenPriv;
   mgaScreenPrivate *sPriv = (mgaScreenPrivate *)driScrnPriv->private;
   GLcontext *shareCtx = 0;
   static int onetimeinit = 1;

   c = (XMesaContext)Xmalloc(sizeof(struct xmesa_context));
   if (!c) {
      return 0;
   }

   mmesa = (mgaContextPtr)Xmalloc(sizeof(mgaContext));
   if (!mmesa) {
      Xfree(c);
      return 0;
   }

   c->driContextPriv = driContextPriv;
   c->xm_visual = v;
   c->xm_buffer = 0; /* Set by MakeCurrent */
   c->display = v->display;
   c->private = (void *)mmesa;

   if (share_list)
      shareCtx=((mgaContextPtr)(share_list->private))->glCtx;

   ctx = mmesa->glCtx = gl_create_context(v->gl_visual, shareCtx, 
					  (void*)mmesa, GL_TRUE);

   /* Dri stuff
    */
   mmesa->hHWContext = driContextPriv->hHWContext;
   mmesa->mgaScrnPriv = sPriv;
   mmesa->glBuffer=gl_create_framebuffer(v->gl_visual);

/*     mmesa->glVis=v->gl_visual; */
/*     mmesa->screen_width=sPriv->width; */
/*     mmesa->screen_height=sPriv->height; */
/*     mmesa->haveAlphaBuffer=GL_FALSE;  */
/*     mmesa->haveZBuffer=GL_TRUE; */


   mmesa->haveDoubleBuffer=GL_TRUE; /* Bogus??? */
   mmesa->needClip=1;

   /* Utah stuff
    */
   mmesa->renderindex = -1;		/* impossible value */
   mmesa->new_state = ~0;
   mmesa->reg_dirty = ~0;

   make_empty_list(&mmesa->SwappedOut);
   make_empty_list(&mmesa->TexObjList);
   
   mmesa->TextureMode = ctx->Texture.Unit[0].EnvMode;
   mmesa->CurrentTex0Obj = 0;
   mmesa->CurrentTex1Obj = 0;
   
   mgaDDExtensionsInit( ctx );

   mgaDDInitStateFuncs( ctx );
   mgaDDInitTextureFuncs( ctx );
   mgaDDInitSpanFuncs( ctx );
   mgaDDInitDepthFuncs( ctx );
   mgaDDInitDriverFuncs( ctx );


   ctx->Driver.TriangleCaps = (DD_TRI_CULL|
			       DD_TRI_LIGHT_TWOSIDE|
			       DD_TRI_OFFSET);

   /* Ask mesa to clip fog coordinates for us.
    */
   ctx->TriangleCaps |= DD_CLIP_FOG_COORD;

   ctx->Shared->DefaultD[2][0].DriverData = 0;
   ctx->Shared->DefaultD[2][1].DriverData = 0;

   if (ctx->VB) 
      mgaDDRegisterVB( ctx->VB );

   if (ctx->NrPipelineStages)
      ctx->NrPipelineStages =
	 mgaDDRegisterPipelineStages(ctx->PipelineStage,
				      ctx->PipelineStage,
				      ctx->NrPipelineStages);

   mgaDDInitState( mmesa );

   if (onetimeinit) {
      mgaDDTrifuncInit();
      mgaDDSetupInit();
      onetimeinit = 0;
   }

   return c;
}

void XMesaDestroyContext(XMesaContext c)
{
   mgaContextPtr mmesa = (mgaContextPtr) c->private;

   if (mmesa) {
      mgaTextureObjectPtr next_t, t;

      gl_destroy_context(mmesa->glCtx);
      gl_destroy_framebuffer(mmesa->glBuffer);

      foreach_s (t, next_t, &(mmesa->TexObjList))
	 mgaDestroyTexObj(mmesa, t);

      foreach_s (t, next_t, &(mmesa->SwappedOut))
	 mgaDestroyTexObj(mmesa, t);

      Xfree(mmesa);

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
   mgaContextPtr mmesa = (mgaContextPtr) xmc->private;

   FLUSH_VB( mmesa->glCtx, "swap buffers" );

   if (mmesa->haveDoubleBuffer) {
      mgaSwapBuffers(mmesa);
   } else {
      fprintf(stderr, "No double buffer\n");
   }
}


static void mgaXMesaWindowMoved( XMesaContext xmc ) 
{
   mgaContextPtr mmesa = (mgaContextPtr) xmc->private;
   __DRIdrawablePrivate *dPriv = xmc->driContextPriv->driDrawablePriv;
   GLcontext *ctx=mmesa->glCtx;

/*     mmesa->numClipRects=dPriv->numClipRects; */
/*     mmesa->pClipRects=dPriv->pClipRects; */
/*     if (dPriv->x!=mmesa->x_offset || dPriv->y!=mmesa->y_offset || */
/*         dPriv->w!=mmesa->width || dPriv->h!=mmesa->height) { */
/*        mmesa->x_offset=dPriv->x; */
/*        mmesa->y_offset=dPriv->y; */
/*        mmesa->width=dPriv->w; */
/*        mmesa->height=dPriv->h; */
/*        mmesa->y_delta=mmesa->screen_height-mmesa->y_offset-mmesa->height; */
/*     } */

   switch (dPriv->numClipRects) {
   case 0:
      mmesa->clipMinX=dPriv->x;
      mmesa->clipMaxX=dPriv->x+dPriv->w;
      mmesa->clipMinY=dPriv->y;
      mmesa->clipMaxY=dPriv->y+dPriv->h;
      mgaEmitScissorValues(ctx);
      mmesa->needClip=0;
      break;
   case 1:
      mmesa->clipMinX=dPriv->pClipRects[0].x1;
      mmesa->clipMaxX=dPriv->pClipRects[0].x2;
      mmesa->clipMinY=dPriv->pClipRects[0].y1;
      mmesa->clipMaxY=dPriv->pClipRects[0].y2;
      mgaEmitScissorValues(ctx);
      mmesa->needClip=0;
      break;
   default:
      mmesa->needClip=1;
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
      mgaCtx = (mgaContextPtr)c->private;

      fprintf(stderr, "Make current\n");

      mgaXMesaWindowMoved( gCC );
      gl_make_current(mgaCtx->glCtx, mgaCtx->glBuffer);

/*        FX_grGlideSetState((GrState*)mgaCtx->state); */
/*        fxSetupDDPointers(mgaCtx->glCtx); */

      mgaCtx->new_state |= MGA_NEW_CONTEXT;
      mgaCtx->reg_dirty = ~0;

      if (!mgaCtx->glCtx->Viewport.Width)
	 gl_Viewport(mgaCtx->glCtx, 0, 0, dPriv->w, dPriv->h);


   } else {
      gl_make_current(0,0);
      gCC     = NULL;
      mgaCtx = NULL;
   }
   return GL_TRUE;
}


void mgaXMesaUpdateState(XMesaContext xmc, int windowMoved) {
   mgaContextPtr mmesa = (mgaContextPtr)xmc->private;
   __DRIdrawablePrivate *dPriv = xmc->driContextPriv->driDrawablePriv;
   __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;
   MGASAREAPriv *saPriv=(MGASAREAPriv*)(((char*)sPriv->pSAREA)+
					  sizeof(XF86DRISAREARec));

   if (saPriv->ctxOwner!=dPriv->driContextPriv->hHWContext) {
      mmesa->reg_dirty = ~0;
      mmesa->new_state |= MGA_NEW_CONTEXT;	
   }

   if (saPriv->texOwner!=dPriv->driContextPriv->hHWContext) {
      /* There is no managment of sharing texture space between
       * contexts - if there are two contexts, they kick each others
       * textures out as they become resident.
       */
      mgaTexturesGone(mmesa);
      mmesa->new_state |= MGA_NEW_TEXTURE;
   }

   if (windowMoved)
      mgaXMesaWindowMoved( xmc );

   if (mmesa->new_state)
      mgaDDUpdateHwState( mmesa->glCtx );
}



void mgaXMesaSetSAREA( XMesaContext xmc ) {
   __DRIdrawablePrivate *dPriv = xmc->driContextPriv->driDrawablePriv;
   __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;
   MGASAREAPriv *saPriv=(MGASAREAPriv*)(((char*)sPriv->pSAREA)+
					  sizeof(XF86DRISAREARec));

   saPriv->ctxOwner=dPriv->driContextPriv->hHWContext;
   saPriv->texOwner=dPriv->driContextPriv->hHWContext;
}




GLboolean mgaMapAllRegions(__DRIscreenPrivate *driScrnPriv)
{
    mgaScreenPrivate *mgaScreen = (mgaScreenPrivate *)driScrnPriv->private;
    MGADRIPtr         gDRIPriv = (MGADRIPtr)driScrnPriv->pDevPriv;

    mgaScreen->regs.handle=gDRIPriv->regs;
    mgaScreen->regs.size=gDRIPriv->regsSize;
    mgaScreen->deviceID=gDRIPriv->deviceID;
    mgaScreen->width=gDRIPriv->width;
    mgaScreen->height=gDRIPriv->height;
    mgaScreen->mem=gDRIPriv->mem;
    mgaScreen->cpp=gDRIPriv->cpp;

    mgaScreen->fbStride=gDRIPriv->fbStride;
    mgaScreen->fbOffset=gDRIPriv->fbOffset;

    mgaScreen->backOffset=gDRIPriv->backOffset;
    mgaScreen->backStride=gDRIPriv->backStride;

    mgaScreen->depthOffset=gDRIPriv->depthOffset;
    mgaScreen->depthStride=gDRIPriv->depthStride;

    mgaScreen->textureOffset=gDRIPriv->textureOffset;
    mgaScreen->textureSize=gDRIPriv->textureSize;
    
    if (drmMap(driScrnPriv->fd, mgaScreen->regs.handle, mgaScreen->regs.size, 
	       &mgaScreen->regs.map)) {
      return GL_FALSE;
    }

    return GL_TRUE;
}

void mgaUnmapAllRegions(__DRIscreenPrivate *driScrnPriv)
{
    mgaScreenPrivate *mgaScreen = (mgaScreenPrivate *)driScrnPriv->private;

    drmUnmap(mgaScreen->regs.map, mgaScreen->regs.size);
}


#endif
