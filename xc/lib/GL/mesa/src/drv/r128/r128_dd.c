/* $XFree86: xc/lib/GL/mesa/src/drv/r128/r128_dd.c,v 1.1 2000/06/17 00:03:05 martin Exp $ */
/**************************************************************************

Copyright 1999, 2000 ATI Technologies Inc. and Precision Insight, Inc.,
                                               Cedar Park, Texas.
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
on the rights to use, copy, modify, merge, publish, distribute, sub
license, and/or sell copies of the Software, and to permit persons to whom
the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. IN NO EVENT SHALL
ATI, PRECISION INSIGHT AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *
 */

#include "r128_init.h"
#include "r128_xmesa.h"
#include "r128_context.h"
#include "r128_lock.h"
#include "r128_cce.h"
#include "r128_clear.h"
#include "r128_state.h"
#include "r128_swap.h"
#include "r128_vb.h"
#include "r128_pipeline.h"
#include "r128_dd.h"

#include "extensions.h"

#define R128_DATE	"20000926"


/* Driver entry point for clearing color and ancillary buffers */
static GLbitfield r128DDClear( GLcontext *ctx, GLbitfield mask, GLboolean all,
			       GLint cx, GLint cy, GLint cw, GLint ch )
{
   r128ContextPtr r128ctx = R128_CONTEXT(ctx);
   __DRIdrawablePrivate *dPriv = r128ctx->driDrawable;
   GLuint flags = 0;
   GLint i;
   GLint ret;

   if ( R128_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s:\n", __FUNCTION__ );
   }

   FLUSH_BATCH( r128ctx );

   /* Update and emit any new state.  We need to do this here to catch
    * changes to the masks.
    * FIXME: Just update the masks?
    */
   if ( r128ctx->new_state )
      r128DDUpdateHWState( ctx );

   if ( mask & DD_FRONT_LEFT_BIT ) {
      flags |= DRM_R128_FRONT;
      mask &= ~DD_FRONT_LEFT_BIT;
   }

   if ( mask & DD_BACK_LEFT_BIT ) {
      flags |= DRM_R128_BACK;
      mask &= ~DD_BACK_LEFT_BIT;
   }

   if ( ( mask & DD_DEPTH_BIT ) && ctx->Depth.Mask ) {
      flags |= DRM_R128_DEPTH;
      mask &= ~DD_DEPTH_BIT;
   }
#if 0
   /* FIXME: Add stencil support */
   if ( mask & DD_STENCIL_BIT ) {
      flags |= DRM_R128_DEPTH;
      mask &= ~DD_STENCIL_BIT;
   }
#endif

   /* Flip top to bottom */
   cx += dPriv->x;
   cy  = dPriv->y + dPriv->h - cy - ch;

   LOCK_HARDWARE( r128ctx );

   if ( r128ctx->dirty & ~R128_UPLOAD_CLIPRECTS ) {
      r128EmitHwStateLocked( r128ctx );
   }

   for ( i = 0 ; i < r128ctx->numClipRects ; ) {
      GLint nr = MIN2( i + R128_NR_SAREA_CLIPRECTS , r128ctx->numClipRects );
      XF86DRIClipRectPtr box = r128ctx->pClipRects;
      XF86DRIClipRectPtr b = r128ctx->sarea->boxes;
      GLint n = 0;

      if ( !all ) {
	 for ( ; i < nr ; i++ ) {
	    GLint x = box[i].x1;
	    GLint y = box[i].y1;
	    GLint w = box[i].x2 - x;
	    GLint h = box[i].y2 - y;

	    if ( x < cx ) w -= cx - x, x = cx;
	    if ( y < cy ) h -= cy - y, y = cy;
	    if ( x + w > cx + cw ) w = cx + cw - x;
	    if ( y + h > cy + ch ) h = cy + ch - y;
	    if ( w <= 0 ) continue;
	    if ( h <= 0 ) continue;

	    b->x1 = x;
	    b->y1 = y;
	    b->x2 = x + w;
	    b->y2 = y + h;
	    b++;
	    n++;
	 }
      } else {
	 for ( ; i < nr ; i++ ) {
	    *b++ = *(XF86DRIClipRectRec *)&box[i];
	    n++;
	 }
      }

      r128ctx->sarea->nbox = n;

      if ( R128_DEBUG & DEBUG_VERBOSE_IOCTL ) {
	 fprintf( stderr,
		  "drmR128Clear: flag 0x%x color %x depth %x nbox %d\n",
		  flags,
		  (GLuint)r128ctx->ClearColor,
		  (GLuint)r128ctx->ClearDepth,
		  r128ctx->sarea->nbox );
      }

      ret = drmR128Clear( r128ctx->driFd, flags,
			  cx, cy, cw, ch,
			  r128ctx->ClearColor, r128ctx->ClearDepth,
			  0xffffffff, 0xffffffff );

      if ( ret ) {
	 fprintf( stderr, "drmR128Clear: return = %d\n", ret );
	 exit( 1 );
      }
   }

   UNLOCK_HARDWARE( r128ctx );

   r128ctx->dirty |= R128_UPLOAD_CLIPRECTS;

   return mask;
}

/* Return the current color buffer size */
static void r128DDGetBufferSize( GLcontext *ctx,
				 GLuint *width, GLuint *height )
{
   r128ContextPtr r128ctx = R128_CONTEXT( ctx );

   *width  = r128ctx->driDrawable->w;
   *height = r128ctx->driDrawable->h;
}

/* Return various strings for glGetString() */
static const GLubyte *r128DDGetString( GLcontext *ctx, GLenum name )
{
   r128ContextPtr r128ctx = R128_CONTEXT( ctx );

   switch ( name ) {
   case GL_VENDOR:
      return "VA Linux Systems, Inc.";

   case GL_RENDERER:
      if ( R128_IS_PLAIN( r128ctx ) ) {
	 return "Mesa DRI Rage128 " R128_DATE;
      }
      if ( R128_IS_PRO( r128ctx ) ) {
	 return "Mesa DRI Rage128 " R128_DATE " (Rage 128 Pro)";
      }
      if ( R128_IS_MOBILITY( r128ctx ) ) {
	 return "Mesa DRI Rage128 " R128_DATE " (Rage 128 Mobility)";
      }
      /* Default to standard Rage 128 */
      return "Mesa DRI Rage128 " R128_DATE " (Unknown)";

   default:
      return NULL;
   }
}

/* Send all commands to the hardware.  If vertex buffers or indirect
   buffers are in use, then we need to make sure they are sent to the
   hardware.  All commands that are normally sent to the ring are
   already considered `flushed'. */
static void r128DDFlush( GLcontext *ctx )
{
   r128ContextPtr r128ctx = R128_CONTEXT( ctx );

   FLUSH_BATCH( r128ctx );

#if ENABLE_PERF_BOXES
   if (r128ctx->boxes) {
      LOCK_HARDWARE( r128ctx );
      r128PerformanceBoxesLocked( r128ctx );
      UNLOCK_HARDWARE( r128ctx );
   }

   /* Log the performance counters if necessary */
   r128PerformanceCounters( r128ctx );
#endif
}

/* Make sure all commands have been sent to the hardware and have
 * completed processing.
 */
static void r128DDFinish( GLcontext *ctx )
{
   r128ContextPtr r128ctx = R128_CONTEXT( ctx );

#if ENABLE_PERF_BOXES
   /* Bump the performance counter */
   r128ctx->c_drawWaits++;
#endif

   r128DDFlush( ctx );
   r128WaitForIdle( r128ctx );
}

/* Return various parameters requested by Mesa (this is deprecated) */
static GLint r128DDGetParameteri( const GLcontext *ctx, GLint param )
{
   switch (param) {
   case DD_HAVE_HARDWARE_FOG:
      return 1;
   default:
      return 0;
   }
}

/* Initialize the extensions supported by this driver */
void r128DDInitExtensions( GLcontext *ctx )
{
   /* FIXME: Are there other extensions to enable/disable??? */
   gl_extensions_disable( ctx, "GL_EXT_shared_texture_palette" );
   gl_extensions_disable( ctx, "GL_EXT_paletted_texture" );
   gl_extensions_disable( ctx, "GL_EXT_point_parameters" );
   gl_extensions_disable( ctx, "ARB_imaging" );
   gl_extensions_disable( ctx, "GL_EXT_blend_minmax" );
   gl_extensions_disable( ctx, "GL_EXT_blend_logic_op" );
   gl_extensions_disable( ctx, "GL_EXT_blend_subtract" );
   gl_extensions_disable( ctx, "GL_INGR_blend_func_separate" );

   if ( getenv( "LIBGL_NO_MULTITEXTURE" ) )
      gl_extensions_disable( ctx, "GL_ARB_multitexture" );

   gl_extensions_disable( ctx, "GL_SGI_color_matrix" );
   gl_extensions_disable( ctx, "GL_SGI_color_table" );
   gl_extensions_disable( ctx, "GL_SGIX_pixel_texture" );
   gl_extensions_disable( ctx, "GL_ARB_texture_cube_map" );
   gl_extensions_disable( ctx, "GL_ARB_texture_compression" );
   gl_extensions_disable( ctx, "GL_EXT_convolution" );
}

/* Initialize the driver's misc functions */
void r128DDInitDriverFuncs( GLcontext *ctx )
{
    ctx->Driver.Clear			= r128DDClear;

    ctx->Driver.GetBufferSize		= r128DDGetBufferSize;
    ctx->Driver.GetString		= r128DDGetString;
    ctx->Driver.Finish			= r128DDFinish;
    ctx->Driver.Flush			= r128DDFlush;

    ctx->Driver.Error			= NULL;
    ctx->Driver.GetParameteri		= r128DDGetParameteri;

    ctx->Driver.DrawPixels		= NULL;
    ctx->Driver.Bitmap			= NULL;

    ctx->Driver.RegisterVB		= r128DDRegisterVB;
    ctx->Driver.UnregisterVB		= r128DDUnregisterVB;
    ctx->Driver.BuildPrecalcPipeline	= r128DDBuildPrecalcPipeline;
}
