/* $XFree86$ */
/*
 * Copyright 2000 VA Linux Systems Inc., Fremont, California.
 *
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
 * VA LINUX SYSTEMS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF
 * OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 * Original rewrite:
 *    Gareth Hughes <gareth@valinux.com>, 29 Sep - 1 Oct 2000
 *
 * Authors:
 *    Gareth Hughes <gareth@valinux.com>
 *    Brian Paul <brianp@valinux.com>
 */

#include "dri_glide.h"
#include "tdfx_context.h"
#include "tdfx_render.h"
#include "tdfx_state.h"
#include "tdfx_texman.h"
#include "swrast/swrast.h"

/* Clear the color and/or depth buffers.
 */
static void tdfxClear( GLcontext *ctx,
		       GLbitfield mask, GLboolean all,
		       GLint x, GLint y, GLint width, GLint height )
{
   tdfxContextPtr tmesa = (tdfxContextPtr) ctx->DriverCtx;
   GLbitfield softwareMask = mask & (DD_ACCUM_BIT);
#if 0
   const GLuint stencil_size =
      tmesa->haveHwStencil ? tmesa->glCtx->Visual.stencilBits : 0;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %d, %d, %d, %d )\n",
	       __FUNCTION__, (int) x, (int) y, (int) width, (int) height );
   }

   /* Need this check to respond to glScissor and clipping updates */
   if ((tmesa->new_state & (TDFX_NEW_CLIP | TDFX_NEW_DEPTH)) ||
       (tmesa->dirty & TDFX_UPLOAD_COLOR_MASK)) {
      tdfxDDUpdateHwState(ctx);
   }

   /* we can't clear accum buffers */
   mask &= ~(DD_ACCUM_BIT);

   if (mask & DD_STENCIL_BIT) {
      if (!tmesa->haveHwStencil || ctx->Stencil.WriteMask != 0xff) {
         /* Napalm seems to have trouble with stencil write masks != 0xff */
         /* do stencil clear in software */
         mask &= ~(DD_STENCIL_BIT);
         softwareMask |= DD_STENCIL_BIT;
      }
   }

   if (tmesa->glCtx->Visual.redBits != 8) {
      /* can only do color masking if running in 24/32bpp on Napalm */
      if (ctx->Color.ColorMask[RCOMP] != ctx->Color.ColorMask[GCOMP] ||
          ctx->Color.ColorMask[GCOMP] != ctx->Color.ColorMask[BCOMP]) {
         softwareMask |= (mask & (DD_FRONT_LEFT_BIT | DD_BACK_LEFT_BIT));
         mask &= ~(DD_FRONT_LEFT_BIT | DD_BACK_LEFT_BIT);
      }
   }

   if (tmesa->haveHwStencil) {
      /*
       * If we want to clear stencil, it must be enabled
       * in the HW, even if the stencil test is not enabled
       * in the OGL state.
       */
      LOCK_HARDWARE(tmesa);
      if (mask & DD_STENCIL_BIT) {
	 FX_grStencilMask_NoLock(/*ctx->Stencil.WriteMask*/ 0xff);
	 /* set stencil ref value = desired clear value */
	 FX_grStencilFunc_NoLock(GR_CMP_ALWAYS, ctx->Stencil.Clear, 0xff);
	 FX_grStencilOp_NoLock(GR_STENCILOP_REPLACE,
			       GR_STENCILOP_REPLACE, GR_STENCILOP_REPLACE);
	 FX_grEnable_NoLock(GR_STENCIL_MODE_EXT);
      }
      else {
	 FX_grDisable_NoLock(GR_STENCIL_MODE_EXT);
      }
      UNLOCK_HARDWARE(tmesa);
   }

   /*
    * FIXME: This is just plain ugly...
    */
   BEGIN_CLIP_LOOP(tmesa);
   {
      /*
       * This could probably be done fancier but doing each possible case
       * explicitly is less error prone.
       */
      switch (mask & ~DD_STENCIL_BIT) {
      case DD_BACK_LEFT_BIT | DD_DEPTH_BIT:
	 /* back buffer & depth */
	 FX_grColorMaskv_NoLock(ctx, true4); /* work around Voodoo3 bug */
	 FX_grDepthMask_NoLock(FXTRUE);
	 FX_grRenderBuffer_NoLock(GR_BUFFER_BACKBUFFER);
	 if (stencil_size > 0) {
            FX_grBufferClearExt_NoLock(tmesa->Color.ClearColor,
				       tmesa->Color.ClearAlpha,
				       tmesa->Depth.Clear,
                                       (FxU32) ctx->Stencil.Clear);
         }
	 else
            FX_grBufferClear_NoLock(tmesa->Color.ClearColor,
				    tmesa->Color.ClearAlpha,
                                    tmesa->Depth.Clear);
	 if (!ctx->Depth.Mask || !ctx->Depth.Test) {
            FX_grDepthMask_NoLock(FXFALSE);
	 }
	 break;
      case DD_FRONT_LEFT_BIT | DD_DEPTH_BIT:
	 /* XXX it appears that the depth buffer isn't cleared when
	  * glRenderBuffer(GR_BUFFER_FRONTBUFFER) is set.
	  * This is a work-around/
	  */
	 /* clear depth */
	 FX_grDepthMask_NoLock(FXTRUE);
	 FX_grRenderBuffer_NoLock(GR_BUFFER_BACKBUFFER);
	 FX_grColorMaskv_NoLock(ctx, false4);
	 if (stencil_size > 0)
            FX_grBufferClearExt_NoLock(tmesa->Color.ClearColor,
                                       tmesa->Color.ClearAlpha,
				       tmesa->Depth.Clear,
                                       (FxU32) ctx->Stencil.Clear);
	 else
            FX_grBufferClear_NoLock(tmesa->Color.ClearColor,
                                    tmesa->Color.ClearAlpha,
                                    tmesa->Depth.Clear);
	 /* clear front */
	 FX_grColorMaskv_NoLock(ctx, true4);
	 FX_grRenderBuffer_NoLock(GR_BUFFER_FRONTBUFFER);
	 if (stencil_size > 0)
            FX_grBufferClearExt_NoLock(tmesa->Color.ClearColor,
                                       tmesa->Color.ClearAlpha,
				       tmesa->Depth.Clear,
                                       (FxU32) ctx->Stencil.Clear);
	 else
            FX_grBufferClear_NoLock(tmesa->Color.ClearColor,
                                    tmesa->Color.ClearAlpha,
                                    tmesa->Depth.Clear);
	 if (!ctx->Depth.Mask || !ctx->Depth.Test) {
            FX_grDepthMask_NoLock(FXFALSE);
	 }
	 break;
      case DD_BACK_LEFT_BIT:
	 /* back buffer only */
	 FX_grDepthMask_NoLock(FXFALSE);
	 FX_grRenderBuffer_NoLock(GR_BUFFER_BACKBUFFER);
	 if (stencil_size > 0)
            FX_grBufferClearExt_NoLock(tmesa->Color.ClearColor,
                                       tmesa->Color.ClearAlpha,
				       tmesa->Depth.Clear,
                                       (FxU32) ctx->Stencil.Clear);
	 else
            FX_grBufferClear_NoLock(tmesa->Color.ClearColor,
                                    tmesa->Color.ClearAlpha,
                                    tmesa->Depth.Clear);
	 if (ctx->Depth.Mask && ctx->Depth.Test) {
            FX_grDepthMask_NoLock(FXTRUE);
	 }
	 break;
      case DD_FRONT_LEFT_BIT:
	 /* front buffer only */
	 FX_grDepthMask_NoLock(FXFALSE);
	 FX_grRenderBuffer_NoLock(GR_BUFFER_FRONTBUFFER);
	 if (stencil_size > 0)
            FX_grBufferClearExt_NoLock(tmesa->Color.ClearColor,
                                       tmesa->Color.ClearAlpha,
				       tmesa->Depth.Clear,
                                       (FxU32) ctx->Stencil.Clear);
	 else
            FX_grBufferClear_NoLock(tmesa->Color.ClearColor,
                                    tmesa->Color.ClearAlpha,
                                    tmesa->Depth.Clear);
	 if (ctx->Depth.Mask && ctx->Depth.Test) {
            FX_grDepthMask_NoLock(FXTRUE);
	 }
	 break;
      case DD_FRONT_LEFT_BIT | DD_BACK_LEFT_BIT:
	 /* front and back */
	 FX_grDepthMask_NoLock(FXFALSE);
	 FX_grRenderBuffer_NoLock(GR_BUFFER_BACKBUFFER);
	 if (stencil_size > 0)
            FX_grBufferClearExt_NoLock(tmesa->Color.ClearColor,
                                       tmesa->Color.ClearAlpha,
				       tmesa->Depth.Clear,
                                       (FxU32) ctx->Stencil.Clear);
	 else
            FX_grBufferClear_NoLock(tmesa->Color.ClearColor,
                                    tmesa->Color.ClearAlpha,
                                    tmesa->Depth.Clear);
	 FX_grRenderBuffer_NoLock(GR_BUFFER_FRONTBUFFER);
	 if (stencil_size > 0)
            FX_grBufferClearExt_NoLock(tmesa->Color.ClearColor,
                                       tmesa->Color.ClearAlpha,
				       tmesa->Depth.Clear,
                                       (FxU32) ctx->Stencil.Clear);
	 else
            FX_grBufferClear_NoLock(tmesa->Color.ClearColor,
                                    tmesa->Color.ClearAlpha,
                                    tmesa->Depth.Clear);
	 if (ctx->Depth.Mask && ctx->Depth.Test) {
            FX_grDepthMask_NoLock(FXTRUE);
	 }
	 break;
      case DD_FRONT_LEFT_BIT | DD_BACK_LEFT_BIT | DD_DEPTH_BIT:
	 /* clear front */
	 FX_grDepthMask_NoLock(FXFALSE);
	 FX_grRenderBuffer_NoLock(GR_BUFFER_FRONTBUFFER);
	 if (stencil_size > 0)
            FX_grBufferClearExt_NoLock(tmesa->Color.ClearColor,
                                       tmesa->Color.ClearAlpha,
				       tmesa->Depth.Clear,
                                       (FxU32) ctx->Stencil.Clear);
	 else
            FX_grBufferClear_NoLock(tmesa->Color.ClearColor,
                                    tmesa->Color.ClearAlpha,
                                    tmesa->Depth.Clear);
	 /* clear back and depth */
	 FX_grDepthMask_NoLock(FXTRUE);
	 FX_grRenderBuffer_NoLock(GR_BUFFER_BACKBUFFER);
	 if (stencil_size > 0)
            FX_grBufferClearExt_NoLock(tmesa->Color.ClearColor,
                                       tmesa->Color.ClearAlpha,
				       tmesa->Depth.Clear,
                                       (FxU32) ctx->Stencil.Clear);
	 else
            FX_grBufferClear_NoLock(tmesa->Color.ClearColor,
                                    tmesa->Color.ClearAlpha,
                                    tmesa->Depth.Clear);
	 if (!ctx->Depth.Mask || !ctx->Depth.Mask) {
            FX_grDepthMask_NoLock(FXFALSE);
	 }
	 break;
      case DD_DEPTH_BIT:
	 /* just the depth buffer */
	 FX_grRenderBuffer_NoLock(GR_BUFFER_BACKBUFFER);
	 FX_grColorMaskv_NoLock(ctx, false4);
	 FX_grDepthMask_NoLock(FXTRUE);
	 if (stencil_size > 0)
            FX_grBufferClearExt_NoLock(tmesa->Color.ClearColor,
                                       tmesa->Color.ClearAlpha,
				       tmesa->Depth.Clear,
                                       (FxU32) ctx->Stencil.Clear);
	 else
            FX_grBufferClear_NoLock(tmesa->Color.ClearColor,
                                    tmesa->Color.ClearAlpha,
                                    tmesa->Depth.Clear);
	 FX_grColorMaskv_NoLock(ctx, true4);
	 if (ctx->Color.DrawDestMask & FRONT_LEFT_BIT)
            FX_grRenderBuffer_NoLock(GR_BUFFER_FRONTBUFFER);
	 if (!ctx->Depth.Test || !ctx->Depth.Mask)
	    FX_grDepthMask_NoLock(FXFALSE);
	 break;
      default:
         /* clear no color buffers or depth buffer but might clear stencil */
	 if (stencil_size > 0 && (mask & DD_STENCIL_BIT)) {
            /* XXX need this RenderBuffer call to work around Glide bug */
            FX_grRenderBuffer_NoLock(GR_BUFFER_BACKBUFFER);
            FX_grDepthMask_NoLock(FXFALSE);
            FX_grColorMaskv_NoLock(ctx, false4);
            FX_grBufferClearExt_NoLock(tmesa->Color.ClearColor,
                                       tmesa->Color.ClearAlpha,
				       tmesa->Depth.Clear,
                                       (FxU32) ctx->Stencil.Clear);
            if (ctx->Depth.Mask && ctx->Depth.Test) {
               FX_grDepthMask_NoLock(FXTRUE);
            }
            FX_grColorMaskv_NoLock(ctx, true4);
            if (ctx->Color.DrawDestMask & FRONT_LEFT_BIT)
               FX_grRenderBuffer_NoLock(GR_BUFFER_FRONTBUFFER);
         }
      }
   }
   END_CLIP_LOOP(tmesa);

   if (tmesa->haveHwStencil && (mask & DD_STENCIL_BIT)) {
      /* We changed the stencil state above.  Signal that we need to
       * upload it again.
       */
      tmesa->dirty |= TDFX_UPLOAD_STENCIL;
   }
#endif

   if (softwareMask)
      _swrast_Clear( ctx, softwareMask, all, x, y, width, height );
}



static void tdfxFinish( GLcontext *ctx )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   LOCK_HARDWARE( tmesa );
   grFinish();
   UNLOCK_HARDWARE( tmesa );
}

static void tdfxFlush( GLcontext *ctx )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   LOCK_HARDWARE( tmesa );
   grFlush();
   UNLOCK_HARDWARE( tmesa );
}


#if 0

static const char *texSource(int k)
{
   switch (k) {
      case GR_CMBX_ZERO:
         return "GR_CMBX_ZERO";
      case GR_CMBX_TEXTURE_ALPHA:
         return "GR_CMBX_TEXTURE_ALPHA";
      case GR_CMBX_ALOCAL:
         return "GR_CMBX_ALOCAL";
      case GR_CMBX_AOTHER:
         return "GR_CMBX_AOTHER";
      case GR_CMBX_B:
         return "GR_CMBX_B";
      case GR_CMBX_CONSTANT_ALPHA:
         return "GR_CMBX_CONSTANT_ALPHA";
      case GR_CMBX_CONSTANT_COLOR:
         return "GR_CMBX_CONSTANT_COLOR";
      case GR_CMBX_DETAIL_FACTOR:
         return "GR_CMBX_DETAIL_FACTOR";
      case GR_CMBX_ITALPHA:
         return "GR_CMBX_ITALPHA";
      case GR_CMBX_ITRGB:
         return "GR_CMBX_ITRGB";
      case GR_CMBX_LOCAL_TEXTURE_ALPHA:
         return "GR_CMBX_LOCAL_TEXTURE_ALPHA";
      case GR_CMBX_LOCAL_TEXTURE_RGB:
         return "GR_CMBX_LOCAL_TEXTURE_RGB";
      case GR_CMBX_LOD_FRAC:
         return "GR_CMBX_LOD_FRAC";
      case GR_CMBX_OTHER_TEXTURE_ALPHA:
         return "GR_CMBX_OTHER_TEXTURE_ALPHA";
      case GR_CMBX_OTHER_TEXTURE_RGB:
         return "GR_CMBX_OTHER_TEXTURE_RGB";
      case GR_CMBX_TEXTURE_RGB:
         return "GR_CMBX_TEXTURE_RGB";
      case GR_CMBX_TMU_CALPHA:
         return "GR_CMBX_TMU_CALPHA";
      case GR_CMBX_TMU_CCOLOR:
         return "GR_CMBX_TMU_CCOLOR";
      default:
         return "";
   }
}

static const char *texMode(int k)
{
   switch (k) {
      case GR_FUNC_MODE_ZERO:
         return "GR_FUNC_MODE_ZERO";
      case GR_FUNC_MODE_X:
         return "GR_FUNC_MODE_X";
      case GR_FUNC_MODE_ONE_MINUS_X:
         return "GR_FUNC_MODE_ONE_MINUS_X";
      case GR_FUNC_MODE_NEGATIVE_X:
         return "GR_FUNC_MODE_NEGATIVE_X";
      case GR_FUNC_MODE_X_MINUS_HALF:
         return "GR_FUNC_MODE_X_MINUS_HALF";
      default:
         return "";
   }
}

static const char *texInvert(int k)
{
   return k ? "FXTRUE" : "FXFALSE";
}

static void uploadTextureEnv( tdfxContextPtr tmesa )
{
   if (TDFX_IS_NAPALM(tmesa)) {
      int unit;
      for (unit = 0; unit < TDFX_NUM_TMU; unit++) {
#if 0
         printf("upload env %d\n", unit);
         printf("   cSourceA = %s\t", texSource(tmesa->TexCombineExt[unit].Color.SourceA));
         printf("     cModeA = %s\n", texMode(tmesa->TexCombineExt[unit].Color.ModeA));
         printf("   cSourceB = %s\t", texSource(tmesa->TexCombineExt[unit].Color.SourceB));
         printf("     cModeB = %s\n", texMode(tmesa->TexCombineExt[unit].Color.ModeB));
         printf("   cSourceC = %s\t", texSource(tmesa->TexCombineExt[unit].Color.SourceC));
         printf("   cInvertC = %s\n", texInvert(tmesa->TexCombineExt[unit].Color.InvertC));
         printf("   cSourceD = %s\t", texSource(tmesa->TexCombineExt[unit].Color.SourceD));
         printf("   cInvertD = %s\n", texInvert(tmesa->TexCombineExt[unit].Color.InvertD));
         printf("     cShift = %d\t", tmesa->TexCombineExt[unit].Color.Shift);
         printf("    cInvert = %d\n", tmesa->TexCombineExt[unit].Color.Invert);
         printf("   aSourceA = %s\t", texSource(tmesa->TexCombineExt[unit].Alpha.SourceA));
         printf("     aModeA = %s\n", texMode(tmesa->TexCombineExt[unit].Alpha.ModeA));
         printf("   aSourceB = %s\t", texSource(tmesa->TexCombineExt[unit].Alpha.SourceB));
         printf("     aModeB = %s\n", texMode(tmesa->TexCombineExt[unit].Alpha.ModeB));
         printf("   aSourceC = %s\t", texSource(tmesa->TexCombineExt[unit].Alpha.SourceC));
         printf("   aInvertC = %s\n", texInvert(tmesa->TexCombineExt[unit].Alpha.InvertC));
         printf("   aSourceD = %s\t", texSource(tmesa->TexCombineExt[unit].Alpha.SourceD));
         printf("   aInvertD = %s\n", texInvert(tmesa->TexCombineExt[unit].Alpha.InvertD));
         printf("     aShift = %d\t", tmesa->TexCombineExt[unit].Alpha.Shift);
         printf("    aInvert = %d\n", tmesa->TexCombineExt[unit].Alpha.Invert);
         printf("      Color = 0x%08x\n", tmesa->TexCombineExt[unit].EnvColor);
#endif
         (*grTexColorCombineExtProc)(TDFX_TMU0 + unit,
                                     tmesa->TexCombineExt[unit].Color.SourceA,
                                     tmesa->TexCombineExt[unit].Color.ModeA,
                                     tmesa->TexCombineExt[unit].Color.SourceB,
                                     tmesa->TexCombineExt[unit].Color.ModeB,
                                     tmesa->TexCombineExt[unit].Color.SourceC,
                                     tmesa->TexCombineExt[unit].Color.InvertC,
                                     tmesa->TexCombineExt[unit].Color.SourceD,
                                     tmesa->TexCombineExt[unit].Color.InvertD,
                                     tmesa->TexCombineExt[unit].Color.Shift,
                                     tmesa->TexCombineExt[unit].Color.Invert);
         (*grTexAlphaCombineExtProc)(TDFX_TMU0 + unit,
                                     tmesa->TexCombineExt[unit].Alpha.SourceA,
                                     tmesa->TexCombineExt[unit].Alpha.ModeA,
                                     tmesa->TexCombineExt[unit].Alpha.SourceB,
                                     tmesa->TexCombineExt[unit].Alpha.ModeB,
                                     tmesa->TexCombineExt[unit].Alpha.SourceC,
                                     tmesa->TexCombineExt[unit].Alpha.InvertC,
                                     tmesa->TexCombineExt[unit].Alpha.SourceD,
                                     tmesa->TexCombineExt[unit].Alpha.InvertD,
                                     tmesa->TexCombineExt[unit].Alpha.Shift,
                                     tmesa->TexCombineExt[unit].Alpha.Invert);
         (*grConstantColorValueExtProc)(TDFX_TMU0 + unit,
                                        tmesa->TexCombineExt[unit].EnvColor);
      }
   }
   else {
      /* Voodoo3 */
      int unit;
      for (unit = 0; unit < TDFX_NUM_TMU; unit++) {
         struct tdfx_texcombine *comb = &tmesa->TexCombine[unit];
         FX_grTexCombine_NoLock(TDFX_TMU0 + unit,
                                comb->FunctionRGB,
                                comb->FactorRGB,
                                comb->FunctionAlpha,
                                comb->FactorAlpha,
                                comb->InvertRGB,
                                comb->InvertAlpha);
      }
   }
}


static void uploadTextureParams( tdfxContextPtr tmesa )
{
   int unit;
   for (unit = 0; unit < TDFX_NUM_TMU; unit++) {
      const struct tdfx_texparams *p = &tmesa->TexParams[unit];
      /*
      printf("upload params %d\n", unit);
      printf("   clamp %x %x\n", env->sClamp, env->tClamp);
      printf("   filter %x %x\n", env->minFilt, env->magFilt);
      printf("   mipmap %x %x\n", env->mmMode, env->LODblend);
      printf("   lod bias %f\n", env->LodBias);
      */
      FX_grTexClampMode_NoLock(GR_TMU0 + unit, p->sClamp, p->tClamp);
      FX_grTexFilterMode_NoLock(GR_TMU0 + unit, p->minFilt, p->magFilt);
      FX_grTexMipMapMode_NoLock(GR_TMU0 + unit, p->mmMode, p->LODblend);
      FX_grTexLodBiasValue_NoLock(GR_TMU0 + unit, p->LodBias);
   }
}


static void uploadTextureSource( tdfxContextPtr tmesa )
{
   int unit;
   for (unit = 0; unit < TDFX_NUM_TMU; unit++) {
      const struct tdfx_texsource *src = &tmesa->TexSource[unit];
      /*
      printf("upload source %d @ %d %p\n", unit, src->StartAddress, src->Info);
      */
      if (src->Info) {
         /*
         printf("  smallLodLog2=%d largeLodLog2=%d ar=%d format=%d data=%p\n",
                src->Info->smallLodLog2, src->Info->largeLodLog2,
                src->Info->aspectRatioLog2, src->Info->format,
                src->Info->data);
         */
         FX_grTexSource_NoLock(GR_TMU0 + unit,
                               src->StartAddress,
                               src->EvenOdd,
                               src->Info);
      }
   }
}


static void uploadTextureImages( tdfxContextPtr tmesa )
{
   GLcontext *ctx = tmesa->glCtx;
   int unit;

   for ( unit = 0 ; unit < TDFX_NUM_TMU ; unit++ ) {
      if ( ctx->Texture.Unit[unit]._ReallyEnabled == TEXTURE0_2D ) {
         struct gl_texture_object *tObj = ctx->Texture.Unit[unit].Current2D;
         tdfxTexObjPtr t = TDFX_TEXTURE_DATA(tObj);
         if ( t && t->reloadImages ) {
            tdfxTMDownloadTextureLocked( tmesa, tObj );
            t->reloadImages = GL_FALSE;
         }
      }
   }
}

#endif

/*
 * If scissoring is enabled, compute intersection of scissor region
 * with all X clip rects, resulting in new cliprect list.
 * If number of cliprects is zero or one, call grClipWindow to setup
 * the clip region.  Otherwise we'll call grClipWindow inside the
 * BEGIN_CLIP_LOOP macro.
 */
void tdfxUploadClipping( tdfxContextPtr tmesa )
{
   __DRIdrawablePrivate *dPriv = tmesa->dri.drawable;

   assert( dPriv );

   if ( tmesa->numClipRects == 0 ) {
      /* all drawing clipped away */
      grClipWindow( 0, 0, 0, 0 );
   }
   else if ( tmesa->numClipRects == 1 ) {
      grClipWindow( tmesa->pClipRects[0].x1,
		    tmesa->state.color.height - tmesa->pClipRects[0].y2,
		    tmesa->pClipRects[0].x2,
		    tmesa->state.color.height - tmesa->pClipRects[0].y1 );
   }
   /* else, we'll do a cliprect loop around all drawing */

   grDRIPosition( dPriv->x, dPriv->y, dPriv->w, dPriv->h,
		  tmesa->numClipRects, tmesa->pClipRects );
}

void tdfxEmitHwStateLocked( tdfxContextPtr tmesa )
{
#if 0
   if ( !tmesa->dirty )
      return;

   if ( tmesa->dirty & TDFX_UPLOAD_COLOR_COMBINE ) {
      if (TDFX_IS_NAPALM(tmesa)) {
         (*grColorCombineExtProc)(tmesa->ColorCombineExt.SourceA,
                                  tmesa->ColorCombineExt.ModeA,
                                  tmesa->ColorCombineExt.SourceB,
                                  tmesa->ColorCombineExt.ModeB,
                                  tmesa->ColorCombineExt.SourceC,
                                  tmesa->ColorCombineExt.InvertC,
                                  tmesa->ColorCombineExt.SourceD,
                                  tmesa->ColorCombineExt.InvertD,
                                  tmesa->ColorCombineExt.Shift,
                                  tmesa->ColorCombineExt.Invert);
      }
      else {
         /* Voodoo 3 */
         grColorCombine( tmesa->ColorCombine.Function,
                         tmesa->ColorCombine.Factor,
                         tmesa->ColorCombine.Local,
                         tmesa->ColorCombine.Other,
                         tmesa->ColorCombine.Invert );
      }
      tmesa->dirty &= ~TDFX_UPLOAD_COLOR_COMBINE;
   }
   if ( tmesa->dirty & TDFX_UPLOAD_ALPHA_COMBINE ) {
      if (TDFX_IS_NAPALM(tmesa)) {
         (*grAlphaCombineExtProc)(tmesa->AlphaCombineExt.SourceA,
                                  tmesa->AlphaCombineExt.ModeA,
                                  tmesa->AlphaCombineExt.SourceB,
                                  tmesa->AlphaCombineExt.ModeB,
                                  tmesa->AlphaCombineExt.SourceC,
                                  tmesa->AlphaCombineExt.InvertC,
                                  tmesa->AlphaCombineExt.SourceD,
                                  tmesa->AlphaCombineExt.InvertD,
                                  tmesa->AlphaCombineExt.Shift,
                                  tmesa->AlphaCombineExt.Invert);
      }
      else {
         /* Voodoo 3 */
         grAlphaCombine( tmesa->AlphaCombine.Function,
                         tmesa->AlphaCombine.Factor,
                         tmesa->AlphaCombine.Local,
                         tmesa->AlphaCombine.Other,
                         tmesa->AlphaCombine.Invert );
      }
      tmesa->dirty &= ~TDFX_UPLOAD_ALPHA_COMBINE;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_RENDER_BUFFER ) {
      grRenderBuffer( tmesa->DrawBuffer );
      tmesa->dirty &= ~TDFX_UPLOAD_RENDER_BUFFER;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_STIPPLE) {
      grStipplePattern( tmesa->Stipple.Pattern );
      grStippleMode( tmesa->Stipple.Mode );
      tmesa->dirty &= ~TDFX_UPLOAD_STIPPLE;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_ALPHA_TEST ) {
      grAlphaTestFunction( tmesa->Color.AlphaFunc );
      tmesa->dirty &= ~TDFX_UPLOAD_ALPHA_TEST;
   }
   if ( tmesa->dirty & TDFX_UPLOAD_ALPHA_REF ) {
      grAlphaTestReferenceValue( tmesa->Color.AlphaRef );
      tmesa->dirty &= ~TDFX_UPLOAD_ALPHA_REF;
   }
   if ( tmesa->dirty & TDFX_UPLOAD_BLEND_FUNC ) {
      if (grAlphaBlendFunctionExtProc) {
         (*grAlphaBlendFunctionExtProc)( tmesa->Color.BlendSrcRGB,
                                         tmesa->Color.BlendDstRGB,
                                         GR_BLEND_OP_ADD,
                                         tmesa->Color.BlendSrcA,
                                         tmesa->Color.BlendDstA,
                                         GR_BLEND_OP_ADD );
      }
      else {
         grAlphaBlendFunction( tmesa->Color.BlendSrcRGB,
                               tmesa->Color.BlendDstRGB,
                               tmesa->Color.BlendSrcA,
                               tmesa->Color.BlendDstA );
      }
      tmesa->dirty &= ~TDFX_UPLOAD_BLEND_FUNC;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_DEPTH_MODE ) {
      grDepthBufferMode( tmesa->Depth.Mode );
      tmesa->dirty &= ~TDFX_UPLOAD_DEPTH_MODE;
   }
   if ( tmesa->dirty & TDFX_UPLOAD_DEPTH_BIAS ) {
      grDepthBiasLevel( tmesa->Depth.Bias );
      tmesa->dirty &= ~TDFX_UPLOAD_DEPTH_BIAS;
   }
   if ( tmesa->dirty & TDFX_UPLOAD_DEPTH_FUNC ) {
      grDepthBufferFunction( tmesa->Depth.Func );
      tmesa->dirty &= ~TDFX_UPLOAD_DEPTH_FUNC;
   }
   if ( tmesa->dirty & TDFX_UPLOAD_DEPTH_MASK ) {
      grDepthMask( tmesa->Depth.Mask );
      tmesa->dirty &= ~TDFX_UPLOAD_DEPTH_MASK;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_DITHER) {
      grDitherMode( tmesa->Color.Dither );
   }

   if ( tmesa->dirty & TDFX_UPLOAD_FOG_MODE ) {
      grFogMode( tmesa->Fog.Mode );
      tmesa->dirty &= ~TDFX_UPLOAD_FOG_MODE;
   }
   if ( tmesa->dirty & TDFX_UPLOAD_FOG_COLOR ) {
      grFogColorValue( tmesa->Fog.Color );
      tmesa->dirty &= ~TDFX_UPLOAD_FOG_COLOR;
   }
   if ( tmesa->dirty & TDFX_UPLOAD_FOG_TABLE ) {
      grFogTable( tmesa->Fog.Table );
      tmesa->dirty &= ~TDFX_UPLOAD_FOG_TABLE;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_CULL ) {
      grCullMode( tmesa->CullMode );
      tmesa->dirty &= ~TDFX_UPLOAD_CULL;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_CLIP ) {
      tdfxUploadClipping( tmesa );
      tmesa->dirty &= ~TDFX_UPLOAD_CLIP;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_COLOR_MASK ) {
      if ( grColorMaskExtProc && tmesa->glCtx->Visual.redBits == 8) {
	 grColorMaskExtProc( tmesa->Color.ColorMask[RCOMP],
			     tmesa->Color.ColorMask[GCOMP],
			     tmesa->Color.ColorMask[BCOMP],
			     tmesa->Color.ColorMask[ACOMP] );
      } else {
	 grColorMask( tmesa->Color.ColorMask[RCOMP] ||
		      tmesa->Color.ColorMask[GCOMP] ||
		      tmesa->Color.ColorMask[BCOMP],
		      tmesa->Color.ColorMask[ACOMP] );
      }
      tmesa->dirty &= ~TDFX_UPLOAD_COLOR_MASK;
   }

/*     if ( tmesa->dirty & TDFX_UPLOAD_CONSTANT_COLOR ) { */
/*        grConstantColorValue( tmesa->Color.MonoColor ); */
/*        tmesa->dirty &= ~TDFX_UPLOAD_CONSTANT_COLOR; */
/*     } */

   if ( tmesa->dirty & TDFX_UPLOAD_LINE ) {
      if (tmesa->glCtx->Line.SmoothFlag && tmesa->glCtx->Line.Width == 1.0)
         grEnable(GR_AA_ORDERED);
      else
         grDisable(GR_AA_ORDERED);
      tmesa->dirty &= ~TDFX_UPLOAD_LINE;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_STENCIL ) {
      if (tmesa->glCtx->Stencil.Enabled) {
         grEnable(GR_STENCIL_MODE_EXT);
         FX_grStencilOp_NoLock(tmesa->Stencil.FailFunc,
                               tmesa->Stencil.ZFailFunc,
                               tmesa->Stencil.ZPassFunc);
         FX_grStencilFunc_NoLock(tmesa->Stencil.Function,
                                 tmesa->Stencil.RefValue,
                                 tmesa->Stencil.ValueMask);
         FX_grStencilMask_NoLock(tmesa->Stencil.WriteMask);
      }
      else {
         grDisable(GR_STENCIL_MODE_EXT);
      }
      tmesa->dirty &= ~TDFX_UPLOAD_STENCIL;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_VERTEX_LAYOUT ) {
      grGlideSetVertexLayout( tmesa->layout[tmesa->vertexFormat] );
      tmesa->dirty &= ~TDFX_UPLOAD_VERTEX_LAYOUT;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_TEXTURE_ENV ) {
      uploadTextureEnv(tmesa);
      tmesa->dirty &= ~TDFX_UPLOAD_TEXTURE_ENV;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_TEXTURE_PARAMS ) {
      uploadTextureParams(tmesa);
      tmesa->dirty &= ~TDFX_UPLOAD_TEXTURE_PARAMS;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_TEXTURE_PALETTE ) {
      if (tmesa->TexPalette.Data) {
         grTexDownloadTable(tmesa->TexPalette.Type, tmesa->TexPalette.Data);
      }
      tmesa->dirty &= ~TDFX_UPLOAD_TEXTURE_PALETTE;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_TEXTURE_SOURCE ) {
      uploadTextureSource(tmesa);
      tmesa->dirty &= ~TDFX_UPLOAD_TEXTURE_SOURCE;
   }

   if ( tmesa->dirty & TDFX_UPLOAD_TEXTURE_IMAGES ) {
      uploadTextureImages(tmesa);
      tmesa->dirty &= ~TDFX_UPLOAD_TEXTURE_IMAGES;
   }

   tmesa->dirty = 0;
#endif
}


void tdfxInitRenderFuncs( GLcontext *ctx )
{
   ctx->Driver.Clear	= tdfxClear;
   ctx->Driver.Finish	= tdfxFinish;
   ctx->Driver.Flush	= tdfxFlush;
}
