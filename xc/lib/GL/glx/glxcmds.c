/* $XFree86: xc/lib/GL/glx/glxcmds.c,v 1.19 2003/01/20 21:37:18 tsi Exp $ */ /* -*- mode: c; c-basic-offset: 4 -*- */
/*
** License Applicability. Except to the extent portions of this file are
** made subject to an alternative license as permitted in the SGI Free
** Software License B, Version 1.1 (the "License"), the contents of this
** file are subject only to the provisions of the License. You may not use
** this file except in compliance with the License. You may obtain a copy
** of the License at Silicon Graphics, Inc., attn: Legal Services, 1600
** Amphitheatre Parkway, Mountain View, CA 94043-1351, or at:
** 
** http://oss.sgi.com/projects/FreeB
** 
** Note that, as provided in the License, the Software is distributed on an
** "AS IS" basis, with ALL EXPRESS AND IMPLIED WARRANTIES AND CONDITIONS
** DISCLAIMED, INCLUDING, WITHOUT LIMITATION, ANY IMPLIED WARRANTIES AND
** CONDITIONS OF MERCHANTABILITY, SATISFACTORY QUALITY, FITNESS FOR A
** PARTICULAR PURPOSE, AND NON-INFRINGEMENT.
** 
** Original Code. The Original Code is: OpenGL Sample Implementation,
** Version 1.2.1, released January 26, 2000, developed by Silicon Graphics,
** Inc. The Original Code is Copyright (c) 1991-2000 Silicon Graphics, Inc.
** Copyright in any portions created by third parties is as indicated
** elsewhere herein. All Rights Reserved.
** 
** Additional Notice Provisions: The application programming interfaces
** established by SGI in conjunction with the Original Code are The
** OpenGL(R) Graphics System: A Specification (Version 1.2.1), released
** April 1, 1999; The OpenGL(R) Graphics System Utility Library (Version
** 1.3), released November 4, 1998; and OpenGL(R) Graphics with the X
** Window System(R) (Version 1.3), released October 19, 1998. This software
** was created using the OpenGL(R) version 1.2.1 Sample Implementation
** published by SGI, but has not been independently verified as being
** compliant with the OpenGL(R) version 1.2.1 Specification.
**
*/

#include <inttypes.h>
#include "packsingle.h"
#include "glxclient.h"
#include <extutil.h>
#include <Xext.h>
#include <assert.h>
#include <string.h>
#include "glapi.h"
#ifdef GLX_DIRECT_RENDERING
#include "indirect_init.h"
#include <extensions/xf86vmode.h>
#endif
#include "glxextensions.h"
#include <sys/time.h>

const char __glXGLClientExtensions[] = 
			"GL_ARB_depth_texture "
			"GL_ARB_imaging "
			"GL_ARB_multisample "
			"GL_ARB_multitexture "
			"GL_ARB_point_parameters "
			"GL_ARB_shadow "
			"GL_ARB_shadow_ambient "
			"GL_ARB_texture_border_clamp "
			"GL_ARB_texture_cube_map "
			"GL_ARB_texture_env_add "
			"GL_ARB_texture_env_combine "
			"GL_ARB_texture_env_crossbar "
			"GL_ARB_texture_env_dot3 "
			"GL_ARB_texture_mirrored_repeat "
			"GL_ARB_transpose_matrix "
			"GL_ARB_window_pos "
			"GL_EXT_abgr "
			"GL_EXT_bgra "
 			"GL_EXT_blend_color "
			"GL_EXT_blend_func_separate "
			"GL_EXT_blend_logic_op "
 			"GL_EXT_blend_minmax "
 			"GL_EXT_blend_subtract "
			"GL_EXT_clip_volume_hint "
			"GL_EXT_copy_texture "
			"GL_EXT_draw_range_elements "
			"GL_EXT_fog_coord "
			"GL_EXT_multi_draw_arrays "
			"GL_EXT_packed_pixels "
			"GL_EXT_polygon_offset "
			"GL_EXT_rescale_normal "
			"GL_EXT_secondary_color "
			"GL_EXT_separate_specular_color "
			"GL_EXT_shadow_funcs "
 			"GL_EXT_stencil_two_side "
			"GL_EXT_stencil_wrap "
			"GL_EXT_subtexture "
			"GL_EXT_texture "
			"GL_EXT_texture3D "
			"GL_EXT_texture_edge_clamp "
 			"GL_EXT_texture_env_add "
 			"GL_EXT_texture_env_combine "
 			"GL_EXT_texture_env_dot3 "
			"GL_EXT_texture_filter_anisotropic "
 			"GL_EXT_texture_lod "
 			"GL_EXT_texture_lod_bias "
			"GL_EXT_texture_object "
			"GL_EXT_texture_rectangle "
			"GL_EXT_vertex_array "
 			"GL_APPLE_packed_pixels "
 			"GL_APPLE_ycbcr_422 "
 			"GL_ATI_texture_env_combine3 "
 			"GL_ATI_texture_float "
 			"GL_ATI_texture_mirror_once "
 			"GL_ATIX_texture_env_combine3 "
			"GL_HP_convolution_border_modes "
#if 0
    /* This is currently removed because there seem to be some problems with
     * it and the software-only indirect rendering path.  At this point, I'm
     * not sure which side (client or server) has the problem. - idr
     */
 			"GL_HP_occlusion_test "
#endif
			"GL_IBM_cull_vertex "
			"GL_IBM_pixel_filter_hint "
			"GL_IBM_rasterpos_clip "
			"GL_IBM_texture_clamp_nodraw "
			"GL_IBM_texture_mirrored_repeat "
 			"GL_MESA_pack_invert "
 			"GL_MESA_ycbcr_texture "
			"GL_NV_blend_square "
			"GL_NV_copy_depth_to_color "
			"GL_NV_depth_clamp "
			"GL_NV_fog_distance "
			"GL_NV_light_max_exponent "
			"GL_NV_multisample_filter_hint "
			"GL_NV_texgen_reflection "
			"GL_NV_texture_rectangle "
			"GL_SGIS_generate_mipmap "
			"GL_SGIS_multisample "
			"GL_SGIS_texture_border_clamp "
			"GL_SGIS_texture_edge_clamp "
			"GL_SGIS_texture_lod "
			"GL_SGIX_blend_alpha_minmax "
			"GL_SGIX_clipmap "
			"GL_SGIX_depth_texture "
			"GL_SGIX_fog_offset "
			"GL_SGIX_shadow "
			"GL_SGIX_shadow_ambient "
			"GL_SGIX_texture_coordinate_clamp "
			"GL_SGIX_texture_lod_bias "
			"GL_SGIX_texture_range "
			"GL_SGIX_vertex_preclip "
			"GL_SGIX_vertex_preclip_hint "
			"GL_SGIX_ycrcb "
			"GL_SUN_convolution_border_modes "
			"GL_SUN_slice_accum "
			;

static const char __glXGLXClientVendorName[] = "SGI";
static const char __glXGLXClientVersion[] = "1.2";

static void * DriverCreateContextWrapper( __GLXscreenConfigs *psc,
    Display *dpy, XVisualInfo *vis, void *shared, __DRIcontext *ctx,
    __GLXFBConfig *fbconfig );

static Bool dummyBindContext2( Display *dpy, int scrn,
    GLXDrawable draw, GLXDrawable read, GLXContext gc );

static Bool dummyUnbindContext2( Display *dpy, int scrn,
    GLXDrawable draw, GLXDrawable read, GLXContext gc );

/****************************************************************************/

static Bool dummyBindContext2( Display *dpy, int scrn,
			       GLXDrawable draw, GLXDrawable read,
			       GLXContext gc )
{
    assert( draw == read );
    return (*gc->driContext.bindContext)( dpy, scrn, draw, gc );
}

static Bool dummyUnbindContext2( Display *dpy, int scrn,
				 GLXDrawable draw, GLXDrawable read,
				 GLXContext gc )
{
    assert( draw == read );
    return (*gc->driContext.unbindContext)( dpy, scrn, draw, gc, GL_FALSE );
}


/****************************************************************************/
/**
 * Wrap the call to the driver's \c createContext function.
 *
 * The \c createContext function is wrapped because not all drivers support
 * the "new" \c unbindContext2 and \c bindContext2 interfaces.  libGL should
 * not have to check to see which functions the driver supports.  Instead,
 * if either function is not supported it is wrapped.  The wrappers test to
 * make sure that both drawables are the same and pass control to the old
 * interface.
 */

static void * DriverCreateContextWrapper( __GLXscreenConfigs *psc,
					  Display *dpy, XVisualInfo *vis, void *shared,
			    __DRIcontext *ctx, __GLXFBConfig *fbconfig )
{
    void * ctx_priv;

    ctx_priv = (*psc->driScreen.createContext)(dpy, vis, shared, ctx,
					       fbconfig);
    if ( ctx_priv != NULL ) {
	if ( ctx->unbindContext2 == NULL ) {
	    ctx->unbindContext2 = dummyUnbindContext2;
	}

	if ( ctx->bindContext2 == NULL ) {
	    ctx->bindContext2 = dummyBindContext2;
	}
    }
    
    return ctx_priv;
}


/****************************************************************************/
/**
 * Get the __DRIdrawable for the drawable associated with a GLXContext
 * 
 * \param dpy       The display associated with \c drawable.
 * \param drawable  GLXDrawable whose __DRIdrawable part is to be retrieved.
 * \returns  A pointer to the context's __DRIdrawable on success, or NULL if
 *           the drawable is not associated with a direct-rendering context.
 */

static __DRIdrawable *
GetDRIDrawable( Display *dpy, GLXDrawable drawable )
{
#ifdef GLX_DIRECT_RENDERING
    __DRIdrawable *pdraw = NULL;
    __GLXdisplayPrivate *priv = __glXInitialize(dpy);
    unsigned   i;
    const unsigned  screen_count = ScreenCount(dpy);

    if (priv->driDisplay.private) {
	for ( i = 0 ; i < screen_count ; i++ ) {
	    __GLXscreenConfigs *psc = &priv->screenConfigs[i];

	    if (psc && psc->driScreen.private) {
		/*
		** getDrawable returning NULL implies that the drawable is
		** not bound to a direct rendering context.
		*/
		pdraw = (*psc->driScreen.getDrawable)(dpy, drawable,
						      psc->driScreen.private);
		if ( pdraw != NULL ) {
		    break;
		}
	    }
	}
    }

    return pdraw;
#else
    (void) dpy;
    return NULL;
#endif
}


static
GLXContext AllocateGLXContext( Display *dpy )
{
     GLXContext gc;
     int bufSize;
     CARD8 opcode;

    if (!dpy)
        return NULL;

    opcode = __glXSetupForCommand(dpy);
    if (!opcode) {
	return NULL;
    }

    /* Allocate our context record */
    gc = (GLXContext) Xmalloc(sizeof(struct __GLXcontextRec));
    if (!gc) {
	/* Out of memory */
	return NULL;
    }
    memset(gc, 0, sizeof(struct __GLXcontextRec));

    /*
    ** Create a temporary buffer to hold GLX rendering commands.  The size
    ** of the buffer is selected so that the maximum number of GLX rendering
    ** commands can fit in a single X packet and still have room in the X
    ** packet for the GLXRenderReq header.
    */

    bufSize = (XMaxRequestSize(dpy) * 4) - sz_xGLXRenderReq;
    gc->buf = (GLubyte *) Xmalloc(bufSize);
    if (!gc->buf) {
	Xfree(gc);
	return NULL;
    }
    gc->bufSize = bufSize;

    /* Fill in the new context */
    gc->renderMode = GL_RENDER;

    gc->state.storePack.alignment = 4;
    gc->state.storeUnpack.alignment = 4;

    __glXInitVertexArrayState(gc);

    gc->attributes.stackPointer = &gc->attributes.stack[0];

    /*
    ** PERFORMANCE NOTE: A mode dependent fill image can speed things up.
    ** Other code uses the fastImageUnpack bit, but it is never set
    ** to GL_TRUE.
    */
    gc->fastImageUnpack = GL_FALSE;
    gc->fillImage = __glFillImage;
    gc->isDirect = GL_FALSE;
    gc->pc = gc->buf;
    gc->bufEnd = gc->buf + bufSize;
    if (__glXDebug) {
	/*
	** Set limit register so that there will be one command per packet
	*/
	gc->limit = gc->buf;
    } else {
	gc->limit = gc->buf + bufSize - __GLX_BUFFER_LIMIT_SIZE;
    }
    gc->createDpy = dpy;
    gc->majorOpcode = opcode;

    /*
    ** Constrain the maximum drawing command size allowed to be
    ** transfered using the X_GLXRender protocol request.  First
    ** constrain by a software limit, then constrain by the protocl
    ** limit.
    */
    if (bufSize > __GLX_RENDER_CMD_SIZE_LIMIT) {
        bufSize = __GLX_RENDER_CMD_SIZE_LIMIT;
    }
    if (bufSize > __GLX_MAX_RENDER_CMD_SIZE) {
        bufSize = __GLX_MAX_RENDER_CMD_SIZE;
    }
    gc->maxSmallRenderCommandSize = bufSize;
    return gc;
}

/*
** Create a new context.
*/
static
GLXContext CreateContext(Display *dpy, XVisualInfo *vis,
				GLXContext shareList, 
				Bool allowDirect, GLXContextID contextID)
{
    xGLXCreateContextReq *req;
    GLXContext gc;

    if (!dpy)
       return NULL;

    gc = AllocateGLXContext(dpy);
    if (!gc)
	return NULL;

    if (None == contextID) {
#ifdef GLX_DIRECT_RENDERING
	/*
	** Create the direct rendering context, if requested and
	** available.
	*/
	__GLXdisplayPrivate *priv = __glXInitialize(dpy);
#endif

       if (!vis)
          return NULL;

#ifdef GLX_DIRECT_RENDERING
	if (allowDirect && priv->driDisplay.private) {
	    __GLXscreenConfigs *psc = &priv->screenConfigs[vis->screen];
	    if (psc && psc->driScreen.private) {
		void *shared = (shareList ?
				shareList->driContext.private : NULL);
		gc->driContext.private =
		    DriverCreateContextWrapper( psc, dpy, vis, shared,
						&gc->driContext, NULL );
		if (gc->driContext.private) {
		    gc->isDirect = GL_TRUE;
		    gc->screen = vis->screen;
		    gc->vid = vis->visualid;
		    gc->fbconfigID = None;
		}
	    }
	}
#endif

	/* Send the glXCreateContext request */
	LockDisplay(dpy);
	GetReq(GLXCreateContext,req);
	req->reqType = gc->majorOpcode;
	req->glxCode = X_GLXCreateContext;
	req->context = gc->xid = XAllocID(dpy);
	req->visual = vis->visualid;
	req->screen = vis->screen;
	req->shareList = shareList ? shareList->xid : None;
	req->isDirect = gc->isDirect;
	UnlockDisplay(dpy);
	SyncHandle();
	gc->imported = GL_FALSE;
    }
    else {
	gc->xid = contextID;
	gc->imported = GL_TRUE;
    }

    return gc;
}

GLXContext GLX_PREFIX(glXCreateContext)(Display *dpy, XVisualInfo *vis,
			    GLXContext shareList, Bool allowDirect)
{
   return CreateContext(dpy, vis, shareList, allowDirect, None);
}

void __glXFreeContext(__GLXcontext *gc)
{
    if (gc->vendor) XFree((char *) gc->vendor);
    if (gc->renderer) XFree((char *) gc->renderer);
    if (gc->version) XFree((char *) gc->version);
    if (gc->extensions) XFree((char *) gc->extensions);
    __glFreeAttributeState(gc);
    XFree((char *) gc->buf);
    XFree((char *) gc);
    
}

/*
** Destroy the named context
*/
static void 
DestroyContext(Display *dpy, GLXContext gc)
{
    xGLXDestroyContextReq *req;
    GLXContextID xid;
    CARD8 opcode;
    GLboolean imported;

    opcode = __glXSetupForCommand(dpy);
    if (!opcode || !gc) {
	return;
    }

    __glXLock();
    xid = gc->xid;
    imported = gc->imported;
    gc->xid = None;

#ifdef GLX_DIRECT_RENDERING
    /* Destroy the direct rendering context */
    if (gc->isDirect) {
	if (gc->driContext.private) {
	    (*gc->driContext.destroyContext)(dpy, gc->screen,
					     gc->driContext.private);
	    gc->driContext.private = NULL;
	}
    }
#endif

    if (gc->currentDpy) {
	/* Have to free later cuz it's in use now */
	__glXUnlock();
    } else {
	/* Destroy the handle if not current to anybody */
	__glXUnlock();
	__glXFreeContext(gc);
    }

    if (!imported) {
	/* 
	** This dpy also created the server side part of the context.
	** Send the glXDestroyContext request.
	*/
	LockDisplay(dpy);
	GetReq(GLXDestroyContext,req);
	req->reqType = opcode;
	req->glxCode = X_GLXDestroyContext;
	req->context = xid;
	UnlockDisplay(dpy);
	SyncHandle();
    }
}
void GLX_PREFIX(glXDestroyContext)(Display *dpy, GLXContext gc)
{
    DestroyContext(dpy, gc);
}

/*
** Return the major and minor version #s for the GLX extension
*/
Bool GLX_PREFIX(glXQueryVersion)(Display *dpy, int *major, int *minor)
{
    __GLXdisplayPrivate *priv;

    /* Init the extension.  This fetches the major and minor version. */
    priv = __glXInitialize(dpy);
    if (!priv) return GL_FALSE;

    if (major) *major = priv->majorVersion;
    if (minor) *minor = priv->minorVersion;
    return GL_TRUE;
}

/*
** Query the existance of the GLX extension
*/
Bool GLX_PREFIX(glXQueryExtension)(Display *dpy, int *errorBase, int *eventBase)
{
    int major_op, erb, evb;
    Bool rv;

    rv = XQueryExtension(dpy, GLX_EXTENSION_NAME, &major_op, &evb, &erb);
    if (rv) {
	if (errorBase) *errorBase = erb;
	if (eventBase) *eventBase = evb;
    }
    return rv;
}

/*
** Put a barrier in the token stream that forces the GL to finish its
** work before X can proceed.
*/
void GLX_PREFIX(glXWaitGL)(void)
{
    xGLXWaitGLReq *req;
    GLXContext gc = __glXGetCurrentContext();
    Display *dpy = gc->currentDpy;

    if (!dpy) return;

    /* Flush any pending commands out */
    __glXFlushRenderBuffer(gc, gc->pc);

#ifdef GLX_DIRECT_RENDERING
    if (gc->isDirect) {
/* This bit of ugliness unwraps the glFinish function */
#ifdef glFinish
#undef glFinish
#endif
	glFinish();
	return;
    }
#endif

    /* Send the glXWaitGL request */
    LockDisplay(dpy);
    GetReq(GLXWaitGL,req);
    req->reqType = gc->majorOpcode;
    req->glxCode = X_GLXWaitGL;
    req->contextTag = gc->currentContextTag;
    UnlockDisplay(dpy);
    SyncHandle();
}

/*
** Put a barrier in the token stream that forces X to finish its
** work before GL can proceed.
*/
void GLX_PREFIX(glXWaitX)(void)
{
    xGLXWaitXReq *req;
    GLXContext gc = __glXGetCurrentContext();
    Display *dpy = gc->currentDpy;

    if (!dpy) return;

    /* Flush any pending commands out */
    __glXFlushRenderBuffer(gc, gc->pc);

#ifdef GLX_DIRECT_RENDERING
    if (gc->isDirect) {
	XSync(dpy, False);
	return;
    }
#endif

    /*
    ** Send the glXWaitX request.
    */
    LockDisplay(dpy);
    GetReq(GLXWaitX,req);
    req->reqType = gc->majorOpcode;
    req->glxCode = X_GLXWaitX;
    req->contextTag = gc->currentContextTag;
    UnlockDisplay(dpy);
    SyncHandle();
}

void GLX_PREFIX(glXUseXFont)(Font font, int first, int count, int listBase)
{
    xGLXUseXFontReq *req;
    GLXContext gc = __glXGetCurrentContext();
    Display *dpy = gc->currentDpy;

    if (!dpy) return;

    /* Flush any pending commands out */
    (void) __glXFlushRenderBuffer(gc, gc->pc);

#ifdef GLX_DIRECT_RENDERING
    if (gc->isDirect) {
      DRI_glXUseXFont(font, first, count, listBase);
      return;
    }
#endif

    /* Send the glXUseFont request */
    LockDisplay(dpy);
    GetReq(GLXUseXFont,req);
    req->reqType = gc->majorOpcode;
    req->glxCode = X_GLXUseXFont;
    req->contextTag = gc->currentContextTag;
    req->font = font;
    req->first = first;
    req->count = count;
    req->listBase = listBase;
    UnlockDisplay(dpy);
    SyncHandle();
}

/************************************************************************/

/*
** Copy the source context to the destination context using the
** attribute "mask".
*/
void GLX_PREFIX(glXCopyContext)(Display *dpy, GLXContext source, GLXContext dest,
		    unsigned long mask)
{
    xGLXCopyContextReq *req;
    GLXContext gc = __glXGetCurrentContext();
    GLXContextTag tag;
    CARD8 opcode;

    opcode = __glXSetupForCommand(dpy);
    if (!opcode) {
	return;
    }

#ifdef GLX_DIRECT_RENDERING
    if (gc->isDirect) {
	/* NOT_DONE: This does not work yet */
    }
#endif

    /*
    ** If the source is the current context, send its tag so that the context
    ** can be flushed before the copy.
    */
    if (source == gc && dpy == gc->currentDpy) {
	tag = gc->currentContextTag;
    } else {
	tag = 0;
    }

    /* Send the glXCopyContext request */
    LockDisplay(dpy);
    GetReq(GLXCopyContext,req);
    req->reqType = opcode;
    req->glxCode = X_GLXCopyContext;
    req->source = source ? source->xid : None;
    req->dest = dest ? dest->xid : None;
    req->mask = mask;
    req->contextTag = tag;
    UnlockDisplay(dpy);
    SyncHandle();
}


/*
** Return GL_TRUE if the context is direct rendering or not.
*/
static Bool __glXIsDirect(Display *dpy, GLXContextID contextID)
{
    xGLXIsDirectReq *req;
    xGLXIsDirectReply reply;
    CARD8 opcode;

    opcode = __glXSetupForCommand(dpy);
    if (!opcode) {
	return GL_FALSE;
    }

    /* Send the glXIsDirect request */
    LockDisplay(dpy);
    GetReq(GLXIsDirect,req);
    req->reqType = opcode;
    req->glxCode = X_GLXIsDirect;
    req->context = contextID;
    _XReply(dpy, (xReply*) &reply, 0, False);
    UnlockDisplay(dpy);
    SyncHandle();

    return reply.isDirect;
}

Bool GLX_PREFIX(glXIsDirect)(Display *dpy, GLXContext gc)
{
    if (!gc) {
	return GL_FALSE;
#ifdef GLX_DIRECT_RENDERING
    } else if (gc->isDirect) {
	return GL_TRUE;
#endif
    }
    return __glXIsDirect(dpy, gc->xid);
}

GLXPixmap GLX_PREFIX(glXCreateGLXPixmap)(Display *dpy, XVisualInfo *vis, Pixmap pixmap)
{
    xGLXCreateGLXPixmapReq *req;
    GLXPixmap xid;
    CARD8 opcode;

    opcode = __glXSetupForCommand(dpy);
    if (!opcode) {
	return None;
    }

    /* Send the glXCreateGLXPixmap request */
    LockDisplay(dpy);
    GetReq(GLXCreateGLXPixmap,req);
    req->reqType = opcode;
    req->glxCode = X_GLXCreateGLXPixmap;
    req->screen = vis->screen;
    req->visual = vis->visualid;
    req->pixmap = pixmap;
    req->glxpixmap = xid = XAllocID(dpy);
    UnlockDisplay(dpy);
    SyncHandle();
    return xid;
}

/*
** Destroy the named pixmap
*/
void GLX_PREFIX(glXDestroyGLXPixmap)(Display *dpy, GLXPixmap glxpixmap)
{
    xGLXDestroyGLXPixmapReq *req;
    CARD8 opcode;

    opcode = __glXSetupForCommand(dpy);
    if (!opcode) {
	return;
    }
    
    /* Send the glXDestroyGLXPixmap request */
    LockDisplay(dpy);
    GetReq(GLXDestroyGLXPixmap,req);
    req->reqType = opcode;
    req->glxCode = X_GLXDestroyGLXPixmap;
    req->glxpixmap = glxpixmap;
    UnlockDisplay(dpy);
    SyncHandle();
}

void GLX_PREFIX(glXSwapBuffers)(Display *dpy, GLXDrawable drawable)
{
    xGLXSwapBuffersReq *req;
    GLXContext gc;
    GLXContextTag tag;
    CARD8 opcode;
#ifdef GLX_DIRECT_RENDERING
    __DRIdrawable *pdraw = GetDRIDrawable( dpy, drawable );

    if ( pdraw != NULL ) {
	(*pdraw->swapBuffers)(dpy, pdraw->private);
	return;
    }
#endif

    opcode = __glXSetupForCommand(dpy);
    if (!opcode) {
	return;
    }

    /*
    ** The calling thread may or may not have a current context.  If it
    ** does, send the context tag so the server can do a flush.
    */
    gc = __glXGetCurrentContext();
    if ((gc != NULL) && (dpy == gc->currentDpy) && 
 	((drawable == gc->currentDrawable) || (drawable == gc->currentReadable)) ) {
	tag = gc->currentContextTag;
    } else {
	tag = 0;
    }

    /* Send the glXSwapBuffers request */
    LockDisplay(dpy);
    GetReq(GLXSwapBuffers,req);
    req->reqType = opcode;
    req->glxCode = X_GLXSwapBuffers;
    req->drawable = drawable;
    req->contextTag = tag;
    UnlockDisplay(dpy);
    SyncHandle();
    XFlush(dpy);
}


static int GetConfigData(const __GLXFBConfig *pConfig, int attribute,
			 int *value_return)
{
    switch (attribute) {
      case GLX_USE_GL:
	*value_return = GL_TRUE;
	return Success;
      case GLX_BUFFER_SIZE:
	*value_return =  pConfig->bufferSize;
	return Success;
      case GLX_RGBA:
	*value_return = pConfig->rgba;
	return Success;
      case GLX_RED_SIZE:
	*value_return =  pConfig->redSize;
	return Success;
      case GLX_GREEN_SIZE:
	*value_return =  pConfig->greenSize;
	return Success;
      case GLX_BLUE_SIZE:
	*value_return =  pConfig->blueSize;
	return Success;
      case GLX_ALPHA_SIZE:
	*value_return =  pConfig->alphaSize;
	return Success;
      case GLX_DOUBLEBUFFER:
	*value_return =  pConfig->doubleBuffer;
	return Success;
      case GLX_STEREO:
	*value_return =  pConfig->stereo;
	return Success;
      case GLX_AUX_BUFFERS:
	*value_return =  pConfig->auxBuffers;
	return Success;
      case GLX_DEPTH_SIZE:
	*value_return =  pConfig->depthSize;
	return Success;
      case GLX_STENCIL_SIZE:
	*value_return =  pConfig->stencilSize;
	return Success;
      case GLX_ACCUM_RED_SIZE:
	*value_return =  pConfig->accumRedSize;
	return Success;
      case GLX_ACCUM_GREEN_SIZE:
	*value_return =  pConfig->accumGreenSize;
	return Success;
      case GLX_ACCUM_BLUE_SIZE:
	*value_return =  pConfig->accumBlueSize;
	return Success;
      case GLX_ACCUM_ALPHA_SIZE:
	*value_return =  pConfig->accumAlphaSize;
	return Success;
      case GLX_LEVEL:
	*value_return =  pConfig->level;
	return Success;
      case GLX_TRANSPARENT_TYPE_EXT:
	*value_return = pConfig->transparentPixel;
	return Success;
      case GLX_TRANSPARENT_RED_VALUE_EXT:
	*value_return = pConfig->transparentRed;
	return Success;
      case GLX_TRANSPARENT_GREEN_VALUE_EXT:
	*value_return = pConfig->transparentGreen;
	return Success;
      case GLX_TRANSPARENT_BLUE_VALUE_EXT:
	*value_return = pConfig->transparentBlue;
	return Success;
      case GLX_TRANSPARENT_ALPHA_VALUE_EXT:
	*value_return = pConfig->transparentAlpha;
	return Success;
      case GLX_TRANSPARENT_INDEX_VALUE_EXT:
	*value_return = pConfig->transparentIndex;
	return Success;
      case GLX_X_VISUAL_TYPE_EXT:
	switch(pConfig->class) {
	  case TrueColor:
	    *value_return = GLX_TRUE_COLOR;   break;
	  case DirectColor:
	    *value_return = GLX_DIRECT_COLOR; break;
	  case PseudoColor:
	    *value_return = GLX_PSEUDO_COLOR; break;
	  case StaticColor:
	    *value_return = GLX_STATIC_COLOR; break;
	  case GrayScale:
	    *value_return = GLX_GRAY_SCALE;   break;
	  case StaticGray:
	    *value_return = GLX_STATIC_GRAY;  break;
	  default:
	    *value_return = GLX_NONE;         break;
	}
	return Success;
      case GLX_VISUAL_CAVEAT_EXT:
	*value_return = pConfig->visualRating;
	return Success;
      case GLX_VISUAL_ID:
	*value_return = pConfig->vid;
	return Success;
      case GLX_DRAWABLE_TYPE:
	*value_return = pConfig->drawableType;
	return Success;
      case GLX_RENDER_TYPE:
	*value_return = pConfig->renderType;
	return Success;
      case GLX_X_RENDERABLE:
	*value_return = pConfig->xRenderable;
	return Success;
      case GLX_FBCONFIG_ID:
	*value_return = pConfig->fbconfigID;
	return Success;
      case GLX_MAX_PBUFFER_WIDTH:
	*value_return = pConfig->maxPbufferWidth;
	return Success;
      case GLX_MAX_PBUFFER_HEIGHT:
	*value_return = pConfig->maxPbufferHeight;
	return Success;
      case GLX_MAX_PBUFFER_PIXELS:
	*value_return = pConfig->maxPbufferPixels;
	return Success;
      case GLX_OPTIMAL_PBUFFER_WIDTH_SGIX:
	*value_return = pConfig->optimalPbufferWidth;
	return Success;
      case GLX_OPTIMAL_PBUFFER_HEIGHT_SGIX:
	*value_return = pConfig->optimalPbufferHeight;
	return Success;
      case GLX_SWAP_METHOD_OML:
	*value_return = pConfig->swapMethod;
	return Success;
      case GLX_SAMPLE_BUFFERS_SGIS:
	*value_return = pConfig->sampleBuffers;
	return Success;
      case GLX_SAMPLES_SGIS:
	*value_return = pConfig->samples;
	return Success;

      /* Applications are NOT allowed to query GLX_VISUAL_SELECT_GROUP_SGIX.
       * It is ONLY for communication between the GLX client and the GLX
       * server.
       */
      case GLX_VISUAL_SELECT_GROUP_SGIX:
      default:
	return GLX_BAD_ATTRIBUTE;
    }
}


/*
** Return configuration information for the given display, screen and
** visual combination.
*/
int GLX_PREFIX(glXGetConfig)(Display *dpy, XVisualInfo *vis, int attribute,
		 int *value_return)
{
    __GLXFBConfig *pConfig;
    __GLXscreenConfigs *psc;
    __GLXdisplayPrivate *priv;
    GLint i;

    /* Initialize the extension, if needed */
    priv = __glXInitialize(dpy);
    if (!priv) {
	/* No extension */
	return GLX_NO_EXTENSION;
    }

    /* Check screen number to see if its valid */
    if ((vis->screen < 0) || (vis->screen >= ScreenCount(dpy))) {
	return GLX_BAD_SCREEN;
    }

    /* Check to see if the GL is supported on this screen */
    psc = &priv->screenConfigs[vis->screen];
    pConfig = psc->configs;
    if (!pConfig) {
	/* No support for GL on this screen regardless of visual */
	if (attribute == GLX_USE_GL) {
	    *value_return = GL_FALSE;
	    return Success;
	}
	return GLX_BAD_VISUAL;
    }

    /* Lookup attribute after first finding a match on the visual */
    for (i = psc->numConfigs; --i >= 0; pConfig++) {
	if (pConfig->vid == vis->visualid) {
	    return GetConfigData( pConfig, attribute, value_return );
	}
    }

    /*
    ** If we can't find the config for this visual, this visual is not
    ** supported by the OpenGL implementation on the server.
    */
    if (attribute == GLX_USE_GL) {
	*value_return = GL_FALSE;
	return Success;
    }
    return GLX_BAD_VISUAL;
}

/************************************************************************/

#define MATCH_DONT_CARE( param ) \
	do { \
	    if ( (a-> param != GLX_DONT_CARE) \
		 && (a-> param != b-> param) ) { \
		return False; \
	    } \
	} while ( 0 )

#define MATCH_MINIMUM( param ) \
	do { \
	    if ( (a-> param != GLX_DONT_CARE) \
		 && (a-> param > b-> param) ) { \
		return False; \
	    } \
	} while ( 0 )

#define MATCH_EXACT( param ) \
	do { \
	    if ( a-> param != b-> param) { \
		return False; \
	    } \
	} while ( 0 )

/**
 * Determine if two GLXFBConfigs are compatible.
 *
 * \param a  Application specified config to test.
 * \param b  Server specified config to test against \c a.
 */
static Bool
fbconfigs_compatible( const __GLXFBConfig * const a,
		      const __GLXFBConfig * const b )
{
    MATCH_DONT_CARE( doubleBuffer );
    MATCH_DONT_CARE( class );
    MATCH_DONT_CARE( visualRating );
    MATCH_DONT_CARE( xRenderable );
    MATCH_DONT_CARE( fbconfigID );
    MATCH_DONT_CARE( swapMethod );

    MATCH_MINIMUM( bufferSize );
    MATCH_MINIMUM( auxBuffers );
    MATCH_MINIMUM( redSize );
    MATCH_MINIMUM( greenSize );
    MATCH_MINIMUM( blueSize );
    MATCH_MINIMUM( alphaSize );
    MATCH_MINIMUM( depthSize );
    MATCH_MINIMUM( stencilSize );
    MATCH_MINIMUM( accumRedSize );
    MATCH_MINIMUM( accumGreenSize );
    MATCH_MINIMUM( accumBlueSize );
    MATCH_MINIMUM( accumAlphaSize );
    MATCH_MINIMUM( sampleBuffers );
    MATCH_MINIMUM( maxPbufferWidth );
    MATCH_MINIMUM( maxPbufferHeight );
    MATCH_MINIMUM( maxPbufferPixels );
    MATCH_MINIMUM( samples );

    MATCH_DONT_CARE( stereo );
    MATCH_EXACT( level );

    if ( ((a->drawableType & b->drawableType) == 0)
	 || ((a->renderType & b->renderType) == 0) ) {
	return False;
    }


    /* There is a bug in a few of the XFree86 DDX drivers.  They contain
     * visuals with a "transparent type" of 0 when they really mean GLX_NONE.
     * Technically speaking, it is a bug in the DDX driver, but there is
     * enough of an installed base to work around the problem here.  In any
     * case, 0 is not a valid value of the transparent type, so we'll treat 0 
     * from the app as GLX_DONT_CARE. We'll consider GLX_NONE from the app and
     * 0 from the server to be a match to maintain backward compatibility with
     * the (broken) drivers.
     */

    if ( a->transparentPixel != GLX_DONT_CARE
         && a->transparentPixel != 0 ) {
        if ( a->transparentPixel == GLX_NONE ) {
            if ( b->transparentPixel != GLX_NONE && b->transparentPixel != 0 )
                return False;
        } else {
            MATCH_EXACT( transparentPixel );
        }

	switch ( a->transparentPixel ) {
	  case GLX_TRANSPARENT_RGB:
	    MATCH_DONT_CARE( transparentRed );
	    MATCH_DONT_CARE( transparentGreen );
	    MATCH_DONT_CARE( transparentBlue );
	    MATCH_DONT_CARE( transparentAlpha );
	    break;

	  case GLX_TRANSPARENT_INDEX:
	    MATCH_DONT_CARE( transparentIndex );
	    break;

	  default:
	    break;
	}
    }

    return True;
}


#define PREFER_LARGER(comp) \
    do { \
	if ( ((*a)-> comp) != ((*b)-> comp) ) { \
	    return ((*b)-> comp) - ((*a)-> comp) ; \
	} \
    } while( 0 )

#define PREFER_SMALLER(comp) \
    do { \
	if ( ((*a)-> comp) != ((*b)-> comp) ) { \
	    return ((*a)-> comp) - ((*b)-> comp) ; \
	} \
    } while( 0 )

/**
 * Compare two GLXFBConfigs.  This function is intended to be used as the
 * compare function passed in to qsort.
 * 
 * \returns If \c a is a "better" config, according to the specification of
 *          SGIX_fbconfig, a number less than zero is returned.  If \c b is
 *          better, then a number greater than zero is return.  If both are
 *          equal, zero is returned.
 * \sa qsort, glXChooseVisual, glXChooseFBConfig, glXChooseFBConfigSGIX
 */
static int
fbconfig_compare( const __GLXFBConfig * const * const a,
		  const __GLXFBConfig * const * const b )
{
    /* The order of these comparisons must NOT change.  It is defined by
     * SGIX_fbconfig, SGIX_pbuffer, and ARB_multisample.
     */

    PREFER_SMALLER( visualSelectGroup );
    PREFER_SMALLER( bufferSize );

    if ( ((*a)->doubleBuffer != (*b)->doubleBuffer) ) {
	/* Prefer single-buffer.
	 */
	return ( !(*a)->doubleBuffer ) ? -1 : 1;
    }

    PREFER_SMALLER( auxBuffers );

    PREFER_LARGER( redSize );
    PREFER_LARGER( greenSize );
    PREFER_LARGER( blueSize );
    PREFER_LARGER( alphaSize );
    PREFER_LARGER( stencilSize );
    PREFER_LARGER( accumRedSize );
    PREFER_LARGER( accumGreenSize );
    PREFER_LARGER( accumBlueSize );
    PREFER_LARGER( accumAlphaSize );

    PREFER_SMALLER( sampleBuffers );
    PREFER_SMALLER( samples );

    PREFER_LARGER( maxPbufferWidth );
    PREFER_LARGER( maxPbufferHeight );
    PREFER_LARGER( maxPbufferPixels );

    PREFER_LARGER( drawableType );
    PREFER_LARGER( renderType );

    return 0;
}


/**
 * Selects and sorts a subset of the supplied configs based on the attributes.
 * This function forms to basis of \c glXChooseVisual, \c glXChooseFBConfig,
 * and \c glXChooseFBConfigSGIX.
 * 
 * \param configs   Array of pointers to possible configs.  The elements of
 *                  this array that do not meet the criteria will be set to
 *                  NULL.  The remaining elements will be sorted according to
 *                  the various visual / FBConfig selection rules.
 * \param num_configs  Number of elements in the \c configs array.
 * \param attribList   Attributes used select from \c configs.  This array is
 *                     terminated by a \c None tag.  The array can either take
 *                     the form expected by \c glXChooseVisual (where boolean
 *                     tags do not have a value) or by \c glXChooseFBConfig
 *                     (where every tag has a value).
 * \param fbconfig_style_tags  Selects whether \c attribList is in
 *                             \c glXChooseVisual style or
 *                             \c glXChooseFBConfig style.
 * \returns The number of valid elements left in \c configs.
 * 
 * \sa glXChooseVisual, glXChooseFBConfig, glXChooseFBConfigSGIX
 */
static int
choose_visual( __GLXFBConfig ** configs, int num_configs,
	       const int *attribList, GLboolean fbconfig_style_tags )
{
    __GLXFBConfig    test_config;
    int   base;
    int   i;

    /* This is a fairly direct implementation of the selection method
     * described by GLX_SGIX_fbconfig.  Start by culling out all the
     * configs that are not compatible with the selected parameter
     * list.
     */

    __glXInitializeVisualConfigFromTags( & test_config, 512, 
					 (const INT32 *) attribList,
					 GL_TRUE, fbconfig_style_tags );

    base = 0;
    for ( i = 0 ; i < num_configs ; i++ ) {
	if ( fbconfigs_compatible( & test_config, configs[i] ) ) {
	    configs[ base ] = configs[ i ];
	    base++;
	}
    }

    if ( base == 0 ) {
	return 0;
    }
 
    if ( base < num_configs ) {
	(void) memset( & configs[ base ], 0, 
		       sizeof( void * ) * (num_configs - base) );
    }

    /* After the incompatible configs are removed, the resulting
     * list is sorted according to the rules set out in the various
     * specifications.
     */
    
    qsort( configs, base, sizeof( __GLXFBConfig * ),
	   (int (*)(const void*, const void*)) fbconfig_compare );
    return base;
}




/*
** Return the visual that best matches the template.  Return None if no
** visual matches the template.
*/
XVisualInfo *GLX_PREFIX(glXChooseVisual)(Display *dpy, int screen, int *attribList)
{
    XVisualInfo visualTemplate;
    XVisualInfo *visualList;
    __GLXdisplayPrivate *priv = __glXInitialize(dpy);
    __GLXFBConfig *config_list;
    __GLXFBConfig  test_config;
    const __GLXFBConfig *best_config = NULL;
    int count, i;

    /*
    ** Get a list of all visuals, return if list is empty
    */
    if ( (priv->screenConfigs != NULL)
	 && (screen >= 0) && (screen <= ScreenCount(dpy))
	 && (priv->screenConfigs[screen].numConfigs > 0) ) {
	config_list = priv->screenConfigs[screen].configs;
	count = priv->screenConfigs[screen].numConfigs;
    }
    else {
	return None;
    }

    /*
    ** Build a template from the defaults and the attribute list
    ** Free visual list and return if an unexpected token is encountered
    */
    __glXInitializeVisualConfigFromTags( & test_config, 512, 
					 (const INT32 *) attribList,
					 GL_TRUE, GL_FALSE );

    /*
    ** Eliminate visuals that don't meet minimum requirements
    ** Compute a score for those that do
    ** Remember which visual, if any, got the highest score
    */
    for (i = 0; i < count; i++) {
	if ( fbconfigs_compatible( & test_config, &config_list[i] ) ) {
	    const __GLXFBConfig * const temp = &config_list[i];

	    if ( (best_config == None)
		 || (fbconfig_compare( &temp, &best_config ) > 0) ) {
		best_config = &config_list[i];
	    }
	}
    }

    /*
    ** If no visual is acceptable, return None
    ** Otherwise, create an XVisualInfo list with just the selected X visual
    **   and return this after freeing the original list
    */
    visualList = NULL;
    if (best_config != NULL) {
	visualTemplate.screen = screen;
	visualTemplate.visualid = best_config->vid;
	visualList = XGetVisualInfo( dpy, VisualScreenMask|VisualIDMask,
				     &visualTemplate, &count );
    }

    return visualList;
}

/*
** Query the Server GLX string and cache it in the display private.
** This routine will allocate the necessay space for the string.
*/
char *__glXInternalQueryServerString( Display *dpy, int opcode,
				      int screen, int name )
{
    xGLXQueryServerStringReq *req;
    xGLXQueryServerStringReply reply;
    int length, numbytes, slop;
    char *buf;

    /* Send the glXQueryServerString request */
    LockDisplay(dpy);
    GetReq(GLXQueryServerString,req);
    req->reqType = opcode;
    req->glxCode = X_GLXQueryServerString;
    req->screen = screen;
    req->name = name;
    _XReply(dpy, (xReply*) &reply, 0, False);

    length = reply.length;
    numbytes = reply.n;
    slop = numbytes * __GLX_SIZE_INT8 & 3;
    buf = (char *)Xmalloc(numbytes);
    if (!buf) {
        /* Throw data on the floor */
        _XEatData(dpy, length);
    } else {
        _XRead(dpy, (char *)buf, numbytes);
        if (slop) _XEatData(dpy,4-slop);
    }
    UnlockDisplay(dpy);
    SyncHandle();
    return buf;
}

#define SEPARATOR " "

char *__glXCombineExtensionStrings( const char *cext_string, const char *sext_string )
{
   int clen, slen;
   char *combo_string, *token, *s1;
   const char *s2, *end;

   /*
   ** String can't be longer than min(cstring, sstring)
   ** pull tokens out of shortest string
   ** include space in combo_string for final separator and null terminator
   */
   if ( (clen = strlen( cext_string)) > (slen = strlen( sext_string)) ) {
        combo_string = (char *) Xmalloc( slen + 2 );
	s1 = (char *) Xmalloc( slen + 2 ); strcpy( s1, sext_string );
        s2 = cext_string;
   } else {
        combo_string = (char *) Xmalloc( clen + 2 );
	s1 = (char *) Xmalloc( clen + 2 ); strcpy( s1, cext_string);
        s2 = sext_string;
   }
   if (!combo_string || !s1) {
	if (combo_string) Xfree(combo_string);
	if (s1) Xfree(s1);
        return NULL;
   }
   combo_string[0] = '\0';

   /* Get first extension token */
   token = strtok( s1, SEPARATOR);
   while ( token != NULL ) {

	/*
	** if token in second string then save it
	** beware of extension names which are prefixes of other extension names
	*/
	const char *p = s2;
	end = p + strlen(p);
	while (p < end) {
	    int n = strcspn(p, SEPARATOR);
	    if ((strlen(token) == n) && (strncmp(token, p, n) == 0)) {
		combo_string = strcat( combo_string, token);
		combo_string = strcat( combo_string, SEPARATOR);
	    }
	    p += (n + 1);
	}

        /* Get next extension token */
        token = strtok( NULL, SEPARATOR);
   }
   Xfree(s1);
   return combo_string;
}

const char *GLX_PREFIX(glXQueryExtensionsString)( Display *dpy, int screen )
{
    __GLXFBConfig *pConfig;
    __GLXscreenConfigs *psc;
    __GLXdisplayPrivate *priv;

    /* Initialize the extension, if needed .  This has the added value
       of initializing/allocating the display private */
    priv = __glXInitialize(dpy);
    if (!priv) {
	return NULL;
    }

    /* Check screen number to see if its valid */
    if ((screen < 0) || (screen >= ScreenCount(dpy))) {
	return NULL;
    }

    /* Check to see if the GL is supported on this screen */
    psc = &priv->screenConfigs[screen];
    pConfig = psc->configs;
    if (!pConfig) {
	/* No support for GL on this screen regardless of visual */
	return NULL;
    }
   
    if (!psc->effectiveGLXexts) {
        if (!psc->serverGLXexts) {
	    psc->serverGLXexts = __glXInternalQueryServerString(dpy, priv->majorOpcode,
					  	   screen, GLX_EXTENSIONS);
	}

#ifdef GLX_DIRECT_RENDERING
	psc->effectiveGLXexts = (char *) __glXGetUsableExtensions(psc->serverGLXexts,
								  (priv->driDisplay.private != NULL),
								  priv->minorVersion);
#else
	psc->effectiveGLXexts = (char *) __glXGetUsableExtensions(psc->serverGLXexts,
								  GL_FALSE,
								  priv->minorVersion);
#endif
    }

    return psc->effectiveGLXexts;
}

const char *GLX_PREFIX(glXGetClientString)( Display *dpy, int name )
{
    switch(name) {
	case GLX_VENDOR:
	    return (__glXGLXClientVendorName);
	case GLX_VERSION:
	    return (__glXGLXClientVersion);
	case GLX_EXTENSIONS:
	    return (__glXGetClientExtensions());
	default:
	    return NULL;
    }
}

const char *GLX_PREFIX(glXQueryServerString)( Display *dpy, int screen, int name )
{
    __GLXFBConfig *pConfig;
    __GLXscreenConfigs *psc;
    __GLXdisplayPrivate *priv;

    /* Initialize the extension, if needed .  This has the added value
       of initializing/allocating the display private */
    priv = __glXInitialize(dpy);
    if (!priv) {
	/* No extension */
	return NULL;
    }

    /* Check screen number to see if its valid */
    if ((screen < 0) || (screen >= ScreenCount(dpy))) {
	return NULL;
    }

    /* Check to see if the GL is supported on this screen */
    psc = &priv->screenConfigs[screen];
    pConfig = psc->configs;
    if (!pConfig) {
	/* No support for GL on this screen regardless of visual */
	return NULL;
    }
 
    switch(name) {
	case GLX_VENDOR:
	    if (!priv->serverGLXvendor) {
	 	priv->serverGLXvendor = 
			__glXInternalQueryServerString(dpy, priv->majorOpcode,
					  screen, GLX_VENDOR);
	    }
	    return(priv->serverGLXvendor);
	case GLX_VERSION:
	    if (!priv->serverGLXversion) {
	 	priv->serverGLXversion = 
			__glXInternalQueryServerString(dpy, priv->majorOpcode,
					  screen, GLX_VERSION);
	    }
	    return(priv->serverGLXversion);
	case GLX_EXTENSIONS:
	    if (!psc->serverGLXexts) {
	 	psc->serverGLXexts = 
			__glXInternalQueryServerString(dpy, priv->majorOpcode,
					  screen, GLX_EXTENSIONS);
	    }
	    return(psc->serverGLXexts);
	default:
	    return NULL;
    }
}

void __glXClientInfo (  Display *dpy, int opcode  )
{
    xGLXClientInfoReq *req;
    int size;

    /* Send the glXClientInfo request */
    LockDisplay(dpy);
    GetReq(GLXClientInfo,req);
    req->reqType = opcode;
    req->glxCode = X_GLXClientInfo;
    req->major = GLX_MAJOR_VERSION;
    req->minor = GLX_MINOR_VERSION;

    size = strlen(__glXGLClientExtensions) + 1;
    req->length += (size + 3) >> 2;
    req->numbytes = size;
    Data(dpy, __glXGLClientExtensions, size);

    UnlockDisplay(dpy);
    SyncHandle();
}

/************************************************************************/
/*
** EXT_import_context entry points
*/
/************************************************************************/

Display *glXGetCurrentDisplay(void)
{
    GLXContext gc = __glXGetCurrentContext();
    if (NULL == gc) return NULL;
    return gc->currentDpy;
}


Display *glXGetCurrentDisplayEXT(void)
{
    GLXContext gc = __glXGetCurrentContext();
    if (NULL == gc) return NULL;
    return gc->currentDpy;
}


static int __glXQueryContextInfo(Display *dpy, GLXContext ctx)
{
    xGLXVendorPrivateReq *vpreq;
    xGLXQueryContextInfoEXTReq *req;
    xGLXQueryContextInfoEXTReply reply;
    CARD8 opcode;
    GLuint numValues;
    int retval;

    if (ctx == NULL) {
	return GLX_BAD_CONTEXT;
    }
    opcode = __glXSetupForCommand(dpy);
    if (!opcode) {
	return 0;
    }

    /* Send the glXQueryContextInfoEXT request */
    LockDisplay(dpy);
    GetReqExtra(GLXVendorPrivate,
	sz_xGLXQueryContextInfoEXTReq-sz_xGLXVendorPrivateReq,vpreq);
    req = (xGLXQueryContextInfoEXTReq *)vpreq;
    req->reqType = opcode;
    req->glxCode = X_GLXVendorPrivateWithReply;
    req->vendorCode = X_GLXvop_QueryContextInfoEXT;
    req->context = (unsigned int)(ctx->xid);
    _XReply(dpy, (xReply*) &reply, 0, False);

    numValues = reply.n;
    if (numValues == 0)
	retval = Success;
    else if (numValues > __GLX_MAX_CONTEXT_PROPS)
	retval = 0;
    else
    {
	int *propList, *pProp;
	int nPropListBytes;
	int i;

	nPropListBytes = numValues << 3;
	propList = (int *) Xmalloc(nPropListBytes);
	if (NULL == propList) {
	    retval = 0;
	} else {
	    _XRead(dpy, (char *)propList, nPropListBytes);
	    pProp = propList;
	    for (i=0; i < numValues; i++) {
		switch (*pProp++) {
		case GLX_SHARE_CONTEXT_EXT:
		    ctx->share_xid = *pProp++;
		    break;
		case GLX_VISUAL_ID_EXT:
		    ctx->vid = *pProp++;
		    break;
		case GLX_SCREEN_EXT:
		    ctx->screen = *pProp++;
		    break;
		case GLX_FBCONFIG_ID_SGIX:
		    ctx->fbconfigID = *pProp++;
		    break;
		default:
		    pProp++;
		    continue;
		}
	    }
	    Xfree((char *)propList);
	    retval = Success;
	}
    }
    UnlockDisplay(dpy);
    SyncHandle();
    return retval;
}

int GLX_PREFIX(glXQueryContextInfoEXT)(Display *dpy, GLXContext ctx, 
				int attribute, int *value)
{
    int retVal;

    /* get the information from the server if we don't have it already */
    if (!ctx->isDirect && (ctx->vid == None)) {
	retVal = __glXQueryContextInfo(dpy, ctx);
	if (Success != retVal) return retVal;
    }
    switch (attribute) {
    case GLX_SHARE_CONTEXT_EXT:
	*value = (int)(ctx->share_xid);
	break;
    case GLX_VISUAL_ID_EXT:
	*value = (int)(ctx->vid);
	break;
    case GLX_SCREEN_EXT:
	*value = (int)(ctx->screen);
	break;
    case GLX_FBCONFIG_ID_SGIX:
	*value = (int)(ctx->fbconfigID);
	break;
    default:
	return GLX_BAD_ATTRIBUTE;
    }
    return Success;
}

GLXContextID glXGetContextIDEXT(const GLXContext ctx)
{
    return ctx->xid;
}

GLXContext GLX_PREFIX(glXImportContextEXT)(Display *dpy, GLXContextID contextID)
{
    GLXContext ctx;

    if (contextID == None) {
	return NULL;
    }
    if (__glXIsDirect(dpy, contextID)) {
	return NULL;
    }

    ctx = CreateContext(dpy, NULL, NULL, GL_FALSE, contextID);
    if (NULL != ctx) {
	if (Success != __glXQueryContextInfo(dpy, ctx)) {
	   return NULL;
	}
    }
    return ctx;
}

void GLX_PREFIX(glXFreeContextEXT)(Display *dpy, GLXContext ctx)
{
    DestroyContext(dpy, ctx);
}



/*
 * GLX 1.3 functions - these are just stubs for now!
 */

GLXFBConfig *GLX_PREFIX(glXChooseFBConfig)(Display *dpy, int screen, const int *attribList, int *nitems)
{
    __GLXFBConfig ** config_list;
    int   list_size;


    config_list = (__GLXFBConfig **) 
	GLX_PREFIX(glXGetFBConfigs)( dpy, screen, & list_size );

    if ( (config_list != NULL) && (list_size > 0) ) {
	list_size = choose_visual( config_list, list_size, attribList,
				   GL_TRUE );
	if ( list_size == 0 ) {
	    XFree( config_list );
	    config_list = NULL;
	}
    }

    *nitems = list_size;
    return (GLXFBConfig *) config_list;
}


GLXContext GLX_PREFIX(glXCreateNewContext)(Display *dpy, GLXFBConfig config, int renderType, GLXContext shareList, Bool allowDirect)
{
    xGLXCreateNewContextReq *req;
    GLXContext gc;
#ifdef GLX_DIRECT_RENDERING
    __GLXdisplayPrivate *priv;
#endif
    __GLXFBConfig * fbconfig = (__GLXFBConfig *) config;

    if (!dpy || !fbconfig)
       return NULL;

    gc = AllocateGLXContext(dpy);
    if (!gc)
	return NULL;

#ifdef GLX_DIRECT_RENDERING
    /*
     ** Create the direct rendering context, if requested and
     ** available.
     */
    priv = __glXInitialize(dpy);
    if (allowDirect && priv->driDisplay.private) {
	__GLXscreenConfigs *psc = &priv->screenConfigs[fbconfig->screen];
	if (psc && psc->driScreen.private) {
	    void *shared = (shareList ?
			    shareList->driContext.private : NULL);
	    gc->driContext.private =
		DriverCreateContextWrapper( psc, dpy, NULL, shared,
					    &gc->driContext, fbconfig );
	    if (gc->driContext.private) {
		gc->isDirect = GL_TRUE;
		gc->screen = fbconfig->screen;
		gc->vid = fbconfig->vid;
		gc->fbconfigID = fbconfig->fbconfigID;
	    }
	}
    }
#endif

    /* Send the glXCreateNewContext request */
    LockDisplay(dpy);
    GetReq(GLXCreateNewContext,req);
    req->reqType = gc->majorOpcode;
    req->glxCode = X_GLXCreateNewContext;
    req->context = gc->xid = XAllocID(dpy);
    req->fbconfig = fbconfig->fbconfigID;
    req->screen = fbconfig->screen;
    req->renderType = renderType;
    req->shareList = shareList ? shareList->xid : None;
    req->isDirect = gc->isDirect;
    UnlockDisplay(dpy);
    SyncHandle();
    gc->imported = GL_FALSE;

    return gc;
}


GLXPbuffer GLX_PREFIX(glXCreatePbuffer)(Display *dpy, GLXFBConfig config, const int *attribList)
{
    (void) dpy;
    (void) config;
    (void) attribList;
    return 0;
}


GLXPixmap GLX_PREFIX(glXCreatePixmap)(Display *dpy, GLXFBConfig config, Pixmap pixmap, const int *attribList)
{
    (void) dpy;
    (void) config;
    (void) pixmap;
    (void) attribList;
    return 0;
}


GLXWindow GLX_PREFIX(glXCreateWindow)(Display *dpy, GLXFBConfig config, Window win, const int *attribList)
{
    (void) dpy;
    (void) config;
    (void) win;
    (void) attribList;
    return 0;
}


void GLX_PREFIX(glXDestroyPbuffer)(Display *dpy, GLXPbuffer pbuf)
{
    (void) dpy;
    (void) pbuf;
}


void GLX_PREFIX(glXDestroyPixmap)(Display *dpy, GLXPixmap pixmap)
{
    (void) dpy;
    (void) pixmap;
}


void GLX_PREFIX(glXDestroyWindow)(Display *dpy, GLXWindow window)
{
    (void) dpy;
    (void) window;
}


GLXDrawable GLX_PREFIX(glXGetCurrentReadDrawable)(void)
{
    GLXContext gc = __glXGetCurrentContext();
    return gc->currentReadable;
}


GLXFBConfig *GLX_PREFIX(glXGetFBConfigs)(Display *dpy, int screen, int *nelements)
{
    __GLXdisplayPrivate *priv = __glXInitialize(dpy);
    __GLXFBConfig ** config = NULL;
    int   i;

    if ( (priv->screenConfigs != NULL)
	 && (screen >= 0) && (screen <= ScreenCount(dpy))
	 && (priv->screenConfigs[screen].numConfigs > 0)
	 && (priv->screenConfigs[screen].configs->fbconfigID != ((XID)-1)) ) {
	config = (__GLXFBConfig **) Xmalloc( sizeof(__GLXFBConfig *)
				 * priv->screenConfigs[screen].numConfigs );
	if ( config != NULL ) {
	    *nelements = priv->screenConfigs[screen].numConfigs;
	    for ( i = 0 ; i < *nelements ; i++ ) {
		config[i] = & priv->screenConfigs[screen].configs[i];
	    }
	}
    }
    return (GLXFBConfig *) config;
}


int GLX_PREFIX(glXGetFBConfigAttrib)(Display *dpy, GLXFBConfig config, int attribute, int *value)
{
    __GLXdisplayPrivate *priv = __glXInitialize(dpy);
    __GLXFBConfig * fbconfig = (__GLXFBConfig *) config;
    const int screen_count = ScreenCount(dpy);
    int  i;


    if ( priv->screenConfigs != NULL ) {
	for ( i = 0 ; i < screen_count ; i++ ) {
	    const int numConfigs = priv->screenConfigs[i].numConfigs;
	    if ( ( numConfigs > 0)
		 && (priv->screenConfigs[i].configs->fbconfigID != ((XID)-1))
		 && (fbconfig >= & priv->screenConfigs[i].configs[0])
		 && (fbconfig < & priv->screenConfigs[i].configs[numConfigs]) ) {
		return GetConfigData(fbconfig, attribute, value);
	    }
	}
    }

    return GLXBadFBConfig;
}


void GLX_PREFIX(glXGetSelectedEvent)(Display *dpy, GLXDrawable drawable, unsigned long *mask)
{
    (void) dpy;
    (void) drawable;
    (void) mask;
}


XVisualInfo *GLX_PREFIX(glXGetVisualFromFBConfig)(Display *dpy, GLXFBConfig config)
{
    XVisualInfo visualTemplate;
    __GLXFBConfig * fbconfig = (__GLXFBConfig *) config;
    int  count;

    /*
    ** Get a list of all visuals, return if list is empty
    */
    visualTemplate.visualid = fbconfig->vid;
    return XGetVisualInfo(dpy,VisualIDMask,&visualTemplate,&count);
}


int GLX_PREFIX(glXQueryContext)(Display *dpy, GLXContext ctx, int attribute, int *value)
{
    (void) dpy;
    (void) ctx;
    (void) attribute;
    (void) value;
    return 0;
}


void GLX_PREFIX(glXQueryDrawable)(Display *dpy, GLXDrawable draw, int attribute, unsigned int *value)
{
    (void) dpy;
    (void) draw;
    (void) attribute;
    (void) value;
}


void GLX_PREFIX(glXSelectEvent)(Display *dpy, GLXDrawable drawable, unsigned long mask)
{
    (void) dpy;
    (void) drawable;
    (void) mask;
}


/*
** GLX_SGI_make_current_read
*/
GLXDrawable GLX_PREFIX(glXGetCurrentReadDrawableSGI)(void)
{
    GLXContext gc = __glXGetCurrentContext();
    return gc->currentReadable;
}


/*
** GLX_SGI_swap_control
*/
int GLX_PREFIX(glXSwapIntervalSGI)(int interval)
{
   xGLXVendorPrivateReq *req;
   GLXContext gc = __glXGetCurrentContext();
   Display * dpy;
   CARD32 * interval_ptr;
   CARD8 opcode;

   if ( gc == NULL ) {
      return GLX_BAD_CONTEXT;
   }
   
   if ( interval <= 0 ) {
      return GLX_BAD_VALUE;
   }

#ifdef GLX_DIRECT_RENDERING
   if ( gc->isDirect && __glXExtensionBitIsEnabled( SGI_swap_control_bit ) ) {
      __DRIdrawable *pdraw = GetDRIDrawable( gc->currentDpy,
					     gc->currentDrawable );

      if ( pdraw != NULL ) {
	 pdraw->swap_interval = interval;
	 return 0;
      }
   }
#endif
   dpy = gc->currentDpy;
   opcode = __glXSetupForCommand(dpy);
   if (!opcode) {
      return 0;
   }

   /* Send the glXSwapIntervalSGI request */
   LockDisplay(dpy);
   GetReqExtra(GLXVendorPrivate,sizeof(CARD32),req);
   req->reqType = opcode;
   req->glxCode = X_GLXVendorPrivate;
   req->vendorCode = X_GLXvop_SwapIntervalSGI;
   req->contextTag = gc->currentContextTag;

   interval_ptr = (CARD32 *) req + 1;
   *interval_ptr = interval;

   UnlockDisplay(dpy);
   SyncHandle();
   XFlush(dpy);

   return 0;
}


/*
** GLX_MESA_swap_control
*/
GLint GLX_PREFIX(glXSwapIntervalMESA)(unsigned interval)
{
#ifdef GLX_DIRECT_RENDERING
   GLXContext gc = __glXGetCurrentContext();
   __DRIdrawable *pdraw = GetDRIDrawable( gc->currentDpy,
					  gc->currentDrawable );

   if ( pdraw == NULL ) {
      return GLX_BAD_CONTEXT;
   }
   
   if ( interval < 0 ) {
      return GLX_BAD_VALUE;
   }

   if ( __glXExtensionBitIsEnabled( MESA_swap_control_bit ) ) {
      pdraw->swap_interval = interval;
      return 0;
   }
#else
   (void) interval;
#endif

   return GLX_BAD_CONTEXT;
}
 
GLint GLX_PREFIX(glXGetSwapIntervalMESA)( void )
{
#ifdef GLX_DIRECT_RENDERING
   GLXContext gc = __glXGetCurrentContext();
   __DRIdrawable *pdraw = GetDRIDrawable( gc->currentDpy,
					  gc->currentDrawable );


   if ( pdraw && __glXExtensionBitIsEnabled( MESA_swap_control_bit ) ) {
      return pdraw->swap_interval;
   }
#endif

   return 0;
}


/*
** GLX_MESA_swap_frame_usage
*/

GLint GLX_PREFIX(glXBeginFrameTrackingMESA)(Display *dpy, GLXDrawable drawable)
{
   int   status = GLX_BAD_CONTEXT;
#ifdef GLX_DIRECT_RENDERING
    GLXContext gc = __glXGetCurrentContext();
   __DRIdrawable *pdraw;
   __GLXdisplayPrivate *priv;

   if ( (gc != NULL) && __glXExtensionBitIsEnabled( MESA_swap_frame_usage_bit ) ) {
      priv = __glXInitialize(gc->currentDpy);
      if (priv->driDisplay.private) {
	 __GLXscreenConfigs *psc = &priv->screenConfigs[gc->screen];
	 if (psc && psc->driScreen.private) {
	    /*
	    ** getDrawable returning NULL implies that the drawable is
	    ** not bound to a direct rendering context.
	    */
	    pdraw = (*psc->driScreen.getDrawable)(dpy, drawable,
						  psc->driScreen.private);
	    if (pdraw && pdraw->frameTracking) {
	       status = pdraw->frameTracking( dpy, pdraw->private, GL_TRUE );
	    }
	 }
      }
   }
#else
   (void) dpy;
   (void) drawable;
#endif
   return status;
}

    
GLint GLX_PREFIX(glXEndFrameTrackingMESA)(Display *dpy, GLXDrawable drawable)
{
   int   status = GLX_BAD_CONTEXT;
#ifdef GLX_DIRECT_RENDERING
    GLXContext gc = __glXGetCurrentContext();
   __DRIdrawable *pdraw;
   __GLXdisplayPrivate *priv;

   if ( (gc != NULL) && __glXExtensionBitIsEnabled( MESA_swap_frame_usage_bit ) ) {
      priv = __glXInitialize(gc->currentDpy);
      if (priv->driDisplay.private) {
	 __GLXscreenConfigs *psc = &priv->screenConfigs[gc->screen];
	 if (psc && psc->driScreen.private) {
	    /*
	    ** getDrawable returning NULL implies that the drawable is
	    ** not bound to a direct rendering context.
	    */
	    pdraw = (*psc->driScreen.getDrawable)(dpy, drawable,
						  psc->driScreen.private);
	    if (pdraw && pdraw->frameTracking) {
	       status = pdraw->frameTracking( dpy, pdraw->private, GL_FALSE );
	    }
	 }
      }
   }
#else
   (void) dpy;
   (void) drawable;
#endif
   return status;
}


GLint GLX_PREFIX(glXGetFrameUsageMESA)(Display *dpy, GLXDrawable drawable,
				       GLfloat *usage)
{
   int   status = GLX_BAD_CONTEXT;
#ifdef GLX_DIRECT_RENDERING
   __DRIdrawable *pdraw = GetDRIDrawable( dpy, drawable );

   if ( (pdraw != NULL ) && (pdraw->queryFrameTracking != NULL)
	&& __glXExtensionBitIsEnabled( MESA_swap_frame_usage_bit ) ) {
      int64_t sbc, missedFrames;
      float   lastMissedUsage;

      status = pdraw->queryFrameTracking( dpy, pdraw->private, &sbc,
					  &missedFrames, &lastMissedUsage,
					  usage );
   }
#else
   (void) dpy;
   (void) drawable;
   (void) usage;
#endif
   return status;
}


GLint GLX_PREFIX(glXQueryFrameTrackingMESA)(Display *dpy, GLXDrawable drawable,
					    int64_t *sbc, int64_t *missedFrames,
					    GLfloat *lastMissedUsage)
{
   int   status = GLX_BAD_CONTEXT;
#ifdef GLX_DIRECT_RENDERING
   __DRIdrawable *pdraw = GetDRIDrawable( dpy, drawable );

   if ( (pdraw != NULL ) && (pdraw->queryFrameTracking != NULL)
	&& __glXExtensionBitIsEnabled( MESA_swap_frame_usage_bit ) ) {
      float   usage;

      status = pdraw->queryFrameTracking( dpy, pdraw->private, sbc,
					  missedFrames, lastMissedUsage,
					  & usage );
   }
#else
   (void) dpy;
   (void) drawable;
   (void) sbc;
   (void) missedFrames;
   (void) lastMissedUsage;
#endif
   return status;
}


/*
** GLX_SGI_video_sync
*/
int GLX_PREFIX(glXGetVideoSyncSGI)(unsigned int *count)
{
   /* FIXME: Looking at the GLX_SGI_video_sync spec in the extension registry,
    * FIXME: there should be a GLX encoding for this call.  I can find no
    * FIXME: documentation for the GLX encoding.
    */
#ifdef GLX_DIRECT_RENDERING
   GLXContext gc = __glXGetCurrentContext();
   

   if ( (gc != NULL) && gc->isDirect
	&& __glXExtensionBitIsEnabled( SGI_video_sync_bit ) ) {
      __GLXdisplayPrivate *priv = __glXInitialize(gc->currentDpy);
      if (priv->driDisplay.private) {
	 __GLXscreenConfigs *psc = &priv->screenConfigs[gc->screen];
	 int       ret;
	 int64_t   temp;

	 if (psc && psc->driScreen.private && psc->driScreen.getMSC) {
	    ret = psc->driScreen.getMSC( psc->driScreen.private, & temp );
	    *count = (unsigned) temp;
	    return (ret == 0) ? 0 : GLX_BAD_CONTEXT;
	 }
      }
   }
#else
    (void) count;
#endif
   return GLX_BAD_CONTEXT;
}

int GLX_PREFIX(glXWaitVideoSyncSGI)(int divisor, int remainder, unsigned int *count)
{
#ifdef GLX_DIRECT_RENDERING
   GLXContext gc = __glXGetCurrentContext();
   __DRIdrawable *pdraw = GetDRIDrawable( gc->currentDpy,
					  gc->currentDrawable );

   if ( divisor <= 0 || remainder < 0 )
     return GLX_BAD_VALUE;

   if (pdraw && pdraw->waitForMSC 
       && __glXExtensionBitIsEnabled( SGI_video_sync_bit )) {
      int       ret;
      int64_t   msc;
      int64_t   sbc;

      ret = (*pdraw->waitForMSC)( gc->currentDpy, pdraw->private,
				  0, divisor, remainder,
				  & msc, & sbc );
      *count = (unsigned) msc;
      return (ret == 0) ? 0 : GLX_BAD_CONTEXT;
   }
#else
   (void) count;
#endif
   return GLX_BAD_CONTEXT;
}


/*
** GLX_SGIS_video_source
*/
#if defined(_VL_H)

GLXVideoSourceSGIX GLX_PREFIX(glXCreateGLXVideoSourceSGIX)(Display *dpy, int screen, VLServer server, VLPath path, int nodeClass, VLNode drainNode)
{
   (void) dpy;
   (void) screen;
   (void) server;
   (void) path;
   (void) nodeClass;
   (void) drainNode;
   return 0;
}

void GLX_PREFIX(glXDestroyGLXVideoSourceSGIX)(Display *dpy, GLXVideoSourceSGIX src)
{
   (void) dpy;
   (void) src;
}

#endif


/*
** GLX_SGIX_fbconfig
*/
int GLX_PREFIX(glXGetFBConfigAttribSGIX)(Display *dpy, GLXFBConfigSGIX config, int attribute, int *value)
{
   return GLX_PREFIX(glXGetFBConfigAttrib)( dpy, config, attribute, value );
}

GLXFBConfigSGIX * GLX_PREFIX(glXChooseFBConfigSGIX)(Display *dpy, int screen, int *attrib_list, int *nelements)
{
   return GLX_PREFIX(glXChooseFBConfig)( dpy, screen, attrib_list, nelements );
}

GLXPixmap GLX_PREFIX(glXCreateGLXPixmapWithConfigSGIX)(Display *dpy, GLXFBConfigSGIX config, Pixmap pixmap)
{
    xGLXVendorPrivateReq *vpreq;
    xGLXCreateGLXPixmapWithConfigSGIXReq *req;
    GLXPixmap xid = None;
    CARD8 opcode;
    __GLXFBConfig * fbconfig = (__GLXFBConfig *) config;


    if ( __glXExtensionBitIsEnabled( SGIX_fbconfig_bit ) ) {
	opcode = __glXSetupForCommand(dpy);
	if (!opcode) {
	    return None;
	}

	/* Send the glXCreateGLXPixmapWithConfigSGIX request */
	LockDisplay(dpy);
	GetReqExtra(GLXVendorPrivate,
		    sz_xGLXCreateGLXPixmapWithConfigSGIXReq-sz_xGLXVendorPrivateReq,vpreq);
	req = (xGLXCreateGLXPixmapWithConfigSGIXReq *)vpreq;
	req->reqType = opcode;
	req->vendorCode = X_GLXvop_CreateGLXPixmapWithConfigSGIX;
	req->screen = fbconfig->screen;
	req->fbconfig = fbconfig->fbconfigID;
	req->pixmap = pixmap;
	req->glxpixmap = xid = XAllocID(dpy);
	UnlockDisplay(dpy);
	SyncHandle();
    }

    return xid;
}

GLXContext GLX_PREFIX(glXCreateContextWithConfigSGIX)(Display *dpy, GLXFBConfigSGIX config, int renderType, GLXContext shareList, Bool allowDirect)
{
    xGLXVendorPrivateReq *vpreq;
    xGLXCreateContextWithConfigSGIXReq *req;
    GLXContext gc = NULL;
#ifdef GLX_DIRECT_RENDERING
    __GLXdisplayPrivate *priv;
#endif
    __GLXFBConfig * fbconfig = (__GLXFBConfig *) config;

    if ( __glXExtensionBitIsEnabled( SGIX_fbconfig_bit ) ) {
	if (!dpy || !fbconfig)
	    return NULL;

	gc = AllocateGLXContext(dpy);
	if (!gc)
	    return NULL;

#ifdef GLX_DIRECT_RENDERING
	/*
	** Create the direct rendering context, if requested and
	** available.
	*/
	priv = __glXInitialize(dpy);
	if (allowDirect && priv->driDisplay.private) {
	    __GLXscreenConfigs *psc = &priv->screenConfigs[fbconfig->screen];
	    if (psc && psc->driScreen.private) {
		void *shared = (shareList ?
				shareList->driContext.private : NULL);
		gc->driContext.private =
		    DriverCreateContextWrapper( psc, dpy, NULL, shared,
						&gc->driContext, fbconfig );
		if (gc->driContext.private) {
		    gc->isDirect = GL_TRUE;
		    gc->screen = fbconfig->screen;
		    gc->vid = fbconfig->vid;
		}
	    }
	}
#endif

	/* Send the glXCreateNewContext request */
	LockDisplay(dpy);
	GetReqExtra(GLXVendorPrivate,
		    sz_xGLXCreateContextWithConfigSGIXReq-sz_xGLXVendorPrivateReq,vpreq);
	req = (xGLXCreateContextWithConfigSGIXReq *)vpreq;
	req->reqType = gc->majorOpcode;
	req->vendorCode = X_GLXvop_CreateContextWithConfigSGIX;
	req->context = gc->xid = XAllocID(dpy);
	req->fbconfig = fbconfig->fbconfigID;
	req->screen = fbconfig->screen;
	req->renderType = renderType;
	req->shareList = shareList ? shareList->xid : None;
	req->isDirect = gc->isDirect;
	UnlockDisplay(dpy);
	SyncHandle();
	gc->imported = GL_FALSE;
    }

    return gc;
}

XVisualInfo * GLX_PREFIX(glXGetVisualFromFBConfigSGIX)(Display *dpy, GLXFBConfigSGIX config)
{
    return GLX_PREFIX(glXGetVisualFromFBConfig)(dpy, config);
}

GLXFBConfigSGIX GLX_PREFIX(glXGetFBConfigFromVisualSGIX)(Display *dpy, XVisualInfo *vis)
{
    __GLXdisplayPrivate *priv = __glXInitialize(dpy);
    __GLXFBConfig * configs = NULL;
    const int screen = vis->screen;
    int   i;

    if ( (priv->screenConfigs != NULL)
	 && (screen >= 0) && (screen <= ScreenCount(dpy))
	 && (priv->screenConfigs[screen].numConfigs > 0)
	 && (priv->screenConfigs[screen].configs->fbconfigID != ((XID)-1)) ) {
	configs = priv->screenConfigs[screen].configs;
	for ( i = 0 ; i < priv->screenConfigs[screen].numConfigs ; i++ ) {
	    if ( configs[i].vid == vis->visualid ) {
		return (GLXFBConfigSGIX) & configs[i];
	    }
	}
    }

    return NULL;
}


/*
** GLX_SGIX_pbuffer
*/
GLXPbufferSGIX GLX_PREFIX(glXCreateGLXPbufferSGIX)(Display *dpy, GLXFBConfigSGIX config, unsigned int width, unsigned int height, int *attrib_list)
{
   (void) dpy;
   (void) config;
   (void) width;
   (void) height;
   (void) attrib_list;
   return 0;
}

void GLX_PREFIX(glXDestroyGLXPbufferSGIX)(Display *dpy, GLXPbufferSGIX pbuf)
{
   (void) dpy;
   (void) pbuf;
}

int GLX_PREFIX(glXQueryGLXPbufferSGIX)(Display *dpy, GLXPbufferSGIX pbuf, int attribute, unsigned int *value)
{
   (void) dpy;
   (void) pbuf;
   (void) attribute;
   (void) value;
   return 0;
}

void GLX_PREFIX(glXSelectEventSGIX)(Display *dpy, GLXDrawable drawable, unsigned long mask)
{
   (void) dpy;
   (void) drawable;
   (void) mask;
}

void GLX_PREFIX(glXGetSelectedEventSGIX)(Display *dpy, GLXDrawable drawable, unsigned long *mask)
{
   (void) dpy;
   (void) drawable;
   (void) mask;
}


/*
** GLX_SGI_cushion
*/
void GLX_PREFIX(glXCushionSGI)(Display *dpy, Window win, float cushion)
{
   (void) dpy;
   (void) win;
   (void) cushion;
}


/*
** GLX_SGIX_video_resize
*/
int GLX_PREFIX(glXBindChannelToWindowSGIX)(Display *dpy, int screen, int channel , Window window)
{
   (void) dpy;
   (void) screen;
   (void) channel;
   (void) window;
   return 0;
}

int GLX_PREFIX(glXChannelRectSGIX)(Display *dpy, int screen, int channel, int x, int y, int w, int h)
{
   (void) dpy;
   (void) screen;
   (void) channel;
   (void) x;
   (void) y;
   (void) w;
   (void) h;
   return 0;
}

int GLX_PREFIX(glXQueryChannelRectSGIX)(Display *dpy, int screen, int channel, int *x, int *y, int *w, int *h)
{
   (void) dpy;
   (void) screen;
   (void) channel;
   (void) x;
   (void) y;
   (void) w;
   (void) h;
   return 0;
}

int GLX_PREFIX(glXQueryChannelDeltasSGIX)(Display *dpy, int screen, int channel, int *dx, int *dy, int *dw, int *dh)
{
   (void) dpy;
   (void) screen;
   (void) channel;
   (void) dx;
   (void) dy;
   (void) dw;
   (void) dh;
   return 0;
}

int GLX_PREFIX(glXChannelRectSyncSGIX)(Display *dpy, int screen, int channel, GLenum synctype)
{
   (void) dpy;
   (void) screen;
   (void) channel;
   (void) synctype;
   return 0;
}


#if defined(_DM_BUFFER_H_)

Bool GLX_PREFIX(glXAssociateDMPbufferSGIX)(Display *dpy, GLXPbufferSGIX pbuffer, DMparams *params, DMbuffer dmbuffer)
{
   (void) dpy;
   (void) pbuffer;
   (void) params;
   (void) dmbuffer;
   return False;
}

#endif


/*
** GLX_SGIX_swap_group
*/
void GLX_PREFIX(glXJoinSwapGroupSGIX)(Display *dpy, GLXDrawable drawable, GLXDrawable member)
{
   (void) dpy;
   (void) drawable;
   (void) member;
}


/*
** GLX_SGIX_swap_barrier
*/
void GLX_PREFIX(glXBindSwapBarrierSGIX)(Display *dpy, GLXDrawable drawable, int barrier)
{
   (void) dpy;
   (void) drawable;
   (void) barrier;
}

Bool GLX_PREFIX(glXQueryMaxSwapBarriersSGIX)(Display *dpy, int screen, int *max)
{
   (void) dpy;
   (void) screen;
   (void) max;
   return False;
}


/*
** GLX_SUN_get_transparent_index
*/
Status GLX_PREFIX(glXGetTransparentIndexSUN)(Display *dpy, Window overlay, Window underlay, long *pTransparent)
{
   (void) dpy;
   (void) overlay;
   (void) underlay;
   (void) pTransparent;
   return 0;
}


/*
** GLX_OML_sync_control
*/
Bool GLX_PREFIX(glXGetSyncValuesOML)(Display *dpy, GLXDrawable drawable,
				     int64_t *ust, int64_t *msc, int64_t *sbc)
{
#ifdef GLX_DIRECT_RENDERING
   GLXContext gc = __glXGetCurrentContext();
   __DRIdrawable *pdraw;
   __GLXdisplayPrivate *priv;
   int   ret;

   if ( (gc != NULL) && __glXExtensionBitIsEnabled( OML_sync_control_bit ) ) {
      priv = __glXInitialize(gc->currentDpy);
      if (priv->driDisplay.private) {
	 __GLXscreenConfigs *psc = &priv->screenConfigs[gc->screen];
	 if (psc && psc->driScreen.private && psc->driScreen.getMSC) {
	    /*
	    ** getDrawable returning NULL implies that the drawable is
	    ** not bound to a direct rendering context.
	    */
	    pdraw = (*psc->driScreen.getDrawable)(dpy, drawable,
						  psc->driScreen.private);
	    if (pdraw && pdraw->getSBC) {
	       ret = psc->driScreen.getMSC( psc->driScreen.private, msc );
	       if ( ret != 0 )
		   return False;

	       ret = pdraw->getSBC( dpy, psc->driScreen.private, sbc );
	       if ( ret != 0 )
		   return False;

	       ret = __glXGetUST( ust );
	       if ( ret != 0 )
		   return False;
	    
	       return True;
	    }
	 }
      }
   }
#else
   (void) dpy;
   (void) drawable;
   (void) ust;
   (void) msc;
   (void) sbc;
#endif
   return False;
}


#ifdef GLX_DIRECT_RENDERING
# define V_INTERLACE 0x010
# define V_DBLSCAN   0x020
#endif

Bool GLX_PREFIX(glXGetMscRateOML)(Display * dpy, GLXDrawable drawable,
				  int32_t * numerator, int32_t * denominator)
{
#if defined( GLX_DIRECT_RENDERING )
   XF86VidModeModeLine   mode_line;
   GLXContext gc = __glXGetCurrentContext();
   int   dot_clock;
   unsigned   n;
   unsigned   d;


   if (! XF86VidModeQueryVersion( dpy, & n, & d )
       || ! XF86VidModeGetModeLine( dpy, gc->screen, & dot_clock,
				    & mode_line ) ) {
      return False;
   }

   d = mode_line.vtotal * mode_line.htotal;
   n = dot_clock * 1000;

   if ( (mode_line.flags & V_INTERLACE) ) {
      n *= 2;
   }
   else if ( (mode_line.flags & V_DBLSCAN) ) {
      d *= 2;
   }

   /* The OML_sync_control spec requires that if the refresh rate is a whole
    * number, that the returned numerator be equal to the refresh rate and
    * the denominator be 1.
    */

   if ( (n % d) == 0 ) {
      n /= d;
      d = 1;
   }
   else {
      unsigned   i;
      static const unsigned f[] = { 13, 11, 7, 5, 3, 2, 0 };


      /* This is a poor man's way to reduce a fraction.  It's far from
       * perfect, but it will work well enough for this situation.
       */

      for ( i = 0 ; f[i] != 0 ; i++ ) {
	 while ( ((n % f[i]) == 0) && ((d % f[i]) == 0) ) {
	    d /= f[i];
	    n /= f[i];
	 }
      }
   }

   *numerator = n;
   *denominator = d;

   (void) drawable;
   return True;
#else
   (void) dpy;
   (void) drawable;
   (void) numerator;
   (void) denominator;
   return False;
#endif
}


int64_t GLX_PREFIX(glXSwapBuffersMscOML)(Display *dpy, GLXDrawable drawable,
					 int64_t target_msc,
					 int64_t divisor, int64_t remainder)
{
#ifdef GLX_DIRECT_RENDERING
   __DRIdrawable *pdraw = GetDRIDrawable( dpy, drawable );

   /* The OML_sync_control spec says these should "generate a GLX_BAD_VALUE
    * error", but it also says "It [glXSwapBuffersMscOML] will return a value
    * of -1 if the function failed because of errors detected in the input
    * parameters"
    */
   if ( divisor < 0 || remainder < 0 || target_msc < 0 )
      return -1;
   if ( divisor > 0 && remainder >= divisor )
      return -1;

   if (pdraw && __glXExtensionBitIsEnabled( OML_sync_control_bit )) {
      return (*pdraw->swapBuffersMSC)(dpy, pdraw->private, target_msc,
				      divisor, remainder);
   }
#else
   (void) dpy;
   (void) drawable;
   (void) target_msc;
   (void) divisor;
   (void) remainder;
#endif
   return 0;
}


Bool GLX_PREFIX(glXWaitForMscOML)(Display * dpy, GLXDrawable drawable,
				  int64_t target_msc,
				  int64_t divisor, int64_t remainder,
				  int64_t *ust, int64_t *msc, int64_t *sbc)
{
#ifdef GLX_DIRECT_RENDERING
   __DRIdrawable *pdraw = GetDRIDrawable( dpy, drawable );
   int  ret;

   /* The OML_sync_control spec says these should "generate a GLX_BAD_VALUE
    * error", but the return type in the spec is Bool.
    */
   if ( divisor < 0 || remainder < 0 || target_msc < 0 )
      return False;
   if ( divisor > 0 && remainder >= divisor )
      return False;

   if ( (pdraw != NULL) && (pdraw->waitForMSC != NULL)
	&& __glXExtensionBitIsEnabled( OML_sync_control_bit )) {
      ret = (*pdraw->waitForMSC)( dpy, pdraw->private, target_msc,
				  divisor, remainder, msc, sbc );

      /* __glXGetUST returns zero on success and non-zero on failure.
       * This function returns True on success and False on failure.
       */
      return ( (ret == 0) && (__glXGetUST( ust ) == 0) );
   }
#else
   (void) dpy;
   (void) drawable;
   (void) target_msc;
   (void) divisor;
   (void) remainder;
   (void) ust;
   (void) msc;
   (void) sbc;
#endif
   return False;
}


Bool GLX_PREFIX(glXWaitForSbcOML)(Display * dpy, GLXDrawable drawable,
				  int64_t target_sbc,
				  int64_t *ust, int64_t *msc, int64_t *sbc )
{
#ifdef GLX_DIRECT_RENDERING
   __DRIdrawable *pdraw = GetDRIDrawable( dpy, drawable );
   int  ret;

   /* The OML_sync_control spec says this should "generate a GLX_BAD_VALUE
    * error", but the return type in the spec is Bool.
    */
   if ( target_sbc < 0 )
      return False;

   if ( (pdraw != NULL) && (pdraw->waitForSBC != NULL)
	&& __glXExtensionBitIsEnabled( OML_sync_control_bit )) {
      ret = (*pdraw->waitForSBC)( dpy, pdraw->private, target_sbc, msc, sbc );

      /* __glXGetUST returns zero on success and non-zero on failure.
       * This function returns True on success and False on failure.
       */
      return( (ret == 0) && (__glXGetUST( ust ) == 0) );
   }
#else
   (void) dpy;
   (void) drawable;
   (void) target_sbc;
   (void) ust;
   (void) msc;
   (void) sbc;
#endif
   return False;
}


/*
** Mesa extension stubs.  These will help reduce portability problems.
*/

Bool GLX_PREFIX(glXReleaseBuffersMESA)( Display *dpy, GLXDrawable d )
{
   (void) dpy;
   (void) d;
   return False;
}


GLXPixmap GLX_PREFIX(glXCreateGLXPixmapMESA)( Display *dpy,
                                              XVisualInfo *visual,
                                              Pixmap pixmap, Colormap cmap )
{
   (void) dpy;
   (void) visual;
   (void) pixmap;
   (void) cmap;
   return 0;
}


void GLX_PREFIX(glXCopySubBufferMESA)( Display *dpy, GLXDrawable drawable,
                                       int x, int y, int width, int height )
{
   (void) dpy;
   (void) drawable;
   (void) x;
   (void) y;
   (void) width;
   (void) height;
}


Bool GLX_PREFIX(glXSet3DfxModeMESA)( int mode )
{
   (void) mode;
   return GL_FALSE;
}



/* strdup() is actually not a standard ANSI C or POSIX routine.
 * Irix will not define it if ANSI mode is in effect.
 */
char *
__glXstrdup(const char *str)
{
   char *copy;
   copy = (char *) Xmalloc(strlen(str) + 1);
   if (!copy)
      return NULL;
   strcpy(copy, str);
   return copy;
}

/*
** glXGetProcAddress support
*/

struct name_address_pair {
   const char *Name;
   GLvoid *Address;
   struct name_address_pair *Next;
};

static struct name_address_pair GLX_functions[] = {
   /*** GLX_VERSION_1_0 ***/
   { "glXChooseVisual", (GLvoid *) glXChooseVisual, NULL },
   { "glXCopyContext", (GLvoid *) glXCopyContext, NULL },
   { "glXCreateContext", (GLvoid *) glXCreateContext, NULL },
   { "glXCreateGLXPixmap", (GLvoid *) glXCreateGLXPixmap, NULL },
   { "glXDestroyContext", (GLvoid *) glXDestroyContext, NULL },
   { "glXDestroyGLXPixmap", (GLvoid *) glXDestroyGLXPixmap, NULL },
   { "glXGetConfig", (GLvoid *) glXGetConfig, NULL },
   { "glXGetCurrentContext", (GLvoid *) glXGetCurrentContext, NULL },
   { "glXGetCurrentDrawable", (GLvoid *) glXGetCurrentDrawable, NULL },
   { "glXIsDirect", (GLvoid *) glXIsDirect, NULL },
   { "glXMakeCurrent", (GLvoid *) glXMakeCurrent, NULL },
   { "glXQueryExtension", (GLvoid *) glXQueryExtension, NULL },
   { "glXQueryVersion", (GLvoid *) glXQueryVersion, NULL },
   { "glXSwapBuffers", (GLvoid *) glXSwapBuffers, NULL },
   { "glXUseXFont", (GLvoid *) glXUseXFont, NULL },
   { "glXWaitGL", (GLvoid *) glXWaitGL, NULL },
   { "glXWaitX", (GLvoid *) glXWaitX, NULL },

   /*** GLX_VERSION_1_1 ***/
   { "glXGetClientString", (GLvoid *) glXGetClientString, NULL },
   { "glXQueryExtensionsString", (GLvoid *) glXQueryExtensionsString, NULL },
   { "glXQueryServerString", (GLvoid *) glXQueryServerString, NULL },

   /*** GLX_VERSION_1_2 ***/
   { "glXGetCurrentDisplay", (GLvoid *) glXGetCurrentDisplay, NULL },

   /*** GLX_VERSION_1_3 ***/
   { "glXChooseFBConfig", (GLvoid *) glXChooseFBConfig, NULL },
   { "glXCreateNewContext", (GLvoid *) glXCreateNewContext, NULL },
   { "glXCreatePbuffer", (GLvoid *) glXCreatePbuffer, NULL },
   { "glXCreatePixmap", (GLvoid *) glXCreatePixmap, NULL },
   { "glXCreateWindow", (GLvoid *) glXCreateWindow, NULL },
   { "glXDestroyPbuffer", (GLvoid *) glXDestroyPbuffer, NULL },
   { "glXDestroyPixmap", (GLvoid *) glXDestroyPixmap, NULL },
   { "glXDestroyWindow", (GLvoid *) glXDestroyWindow, NULL },
   { "glXGetCurrentReadDrawable", (GLvoid *) glXGetCurrentReadDrawable, NULL },
   { "glXGetFBConfigAttrib", (GLvoid *) glXGetFBConfigAttrib, NULL },
   { "glXGetFBConfigs", (GLvoid *) glXGetFBConfigs, NULL },
   { "glXGetSelectedEvent", (GLvoid *) glXGetSelectedEvent, NULL },
   { "glXGetVisualFromFBConfig", (GLvoid *) glXGetVisualFromFBConfig, NULL },
   { "glXMakeContextCurrent", (GLvoid *) glXMakeContextCurrent, NULL },
   { "glXQueryContext", (GLvoid *) glXQueryContext, NULL },
   { "glXQueryDrawable", (GLvoid *) glXQueryDrawable, NULL },
   { "glXSelectEvent", (GLvoid *) glXSelectEvent, NULL },

   /*** GLX_SGI_swap_control ***/
   { "glXSwapIntervalSGI", (GLvoid *) glXSwapIntervalSGI, NULL },

   /*** GLX_SGI_video_sync ***/
   { "glXGetVideoSyncSGI", (GLvoid *) glXGetVideoSyncSGI, NULL },
   { "glXWaitVideoSyncSGI", (GLvoid *) glXWaitVideoSyncSGI, NULL },

   /*** GLX_SGI_make_current_read ***/
   { "glXMakeCurrentReadSGI", (GLvoid *) glXMakeCurrentReadSGI, NULL },
   { "glXGetCurrentReadDrawableSGI", (GLvoid *) glXGetCurrentReadDrawableSGI, NULL },

   /*** GLX_SGIX_video_source ***/
#if defined(_VL_H)
   { "glXCreateGLXVideoSourceSGIX", (GLvoid *) glXCreateGLXVideoSourceSGIX, NULL },
   { "glXDestroyGLXVideoSourceSGIX", (GLvoid *) glXDestroyGLXVideoSourceSGIX, NULL },
#endif

   /*** GLX_EXT_import_context ***/
   { "glXFreeContextEXT", (GLvoid *) glXFreeContextEXT, NULL },
   { "glXGetContextIDEXT", (GLvoid *) glXGetContextIDEXT, NULL },
   { "glXGetCurrentDisplayEXT", (GLvoid *) glXGetCurrentDisplayEXT, NULL },
   { "glXImportContextEXT", (GLvoid *) glXImportContextEXT, NULL },
   { "glXQueryContextInfoEXT", (GLvoid *) glXQueryContextInfoEXT, NULL },

   /*** GLX_SGIX_fbconfig ***/
   { "glXGetFBConfigAttribSGIX", (GLvoid *) glXGetFBConfigAttribSGIX, NULL },
   { "glXChooseFBConfigSGIX", (GLvoid *) glXChooseFBConfigSGIX, NULL },
   { "glXCreateGLXPixmapWithConfigSGIX", (GLvoid *) glXCreateGLXPixmapWithConfigSGIX, NULL },
   { "glXCreateContextWithConfigSGIX", (GLvoid *) glXCreateContextWithConfigSGIX, NULL },
   { "glXGetVisualFromFBConfigSGIX", (GLvoid *) glXGetVisualFromFBConfigSGIX, NULL },
   { "glXGetFBConfigFromVisualSGIX", (GLvoid *) glXGetFBConfigFromVisualSGIX, NULL },

   /*** GLX_SGIX_pbuffer ***/
   { "glXCreateGLXPbufferSGIX", (GLvoid *) glXCreateGLXPbufferSGIX, NULL },
   { "glXDestroyGLXPbufferSGIX", (GLvoid *) glXDestroyGLXPbufferSGIX, NULL },
   { "glXQueryGLXPbufferSGIX", (GLvoid *) glXQueryGLXPbufferSGIX, NULL },
   { "glXSelectEventSGIX", (GLvoid *) glXSelectEventSGIX, NULL },
   { "glXGetSelectedEventSGIX", (GLvoid *) glXGetSelectedEventSGIX, NULL },

   /*** GLX_SGI_cushion ***/
   { "glXCushionSGI", (GLvoid *) glXCushionSGI, NULL },

   /*** GLX_SGIX_video_resize ***/
   { "glXBindChannelToWindowSGIX", (GLvoid *) glXBindChannelToWindowSGIX, NULL },
   { "glXChannelRectSGIX", (GLvoid *) glXChannelRectSGIX, NULL },
   { "glXQueryChannelRectSGIX", (GLvoid *) glXQueryChannelRectSGIX, NULL },
   { "glXQueryChannelDeltasSGIX", (GLvoid *) glXQueryChannelDeltasSGIX, NULL },
   { "glXChannelRectSyncSGIX", (GLvoid *) glXChannelRectSyncSGIX, NULL },

   /*** GLX_SGIX_dmbuffer **/
#if defined(_DM_BUFFER_H_)
   { "glXAssociateDMPbufferSGIX", (GLvoid *) glXAssociateDMPbufferSGIX, NULL },
#endif

   /*** GLX_SGIX_swap_group ***/
   { "glXJoinSwapGroupSGIX", (GLvoid *) glXJoinSwapGroupSGIX, NULL },

   /*** GLX_SGIX_swap_barrier ***/
   { "glXBindSwapBarrierSGIX", (GLvoid *) glXBindSwapBarrierSGIX, NULL },
   { "glXQueryMaxSwapBarriersSGIX", (GLvoid *) glXQueryMaxSwapBarriersSGIX, NULL },

   /*** GLX_SUN_get_transparent_index ***/
   { "glXGetTransparentIndexSUN", (GLvoid *) glXGetTransparentIndexSUN, NULL },

   /*** GLX_MESA_copy_sub_buffer ***/
   { "glXCopySubBufferMESA", (GLvoid *) glXCopySubBufferMESA, NULL },

   /*** GLX_MESA_pixmap_colormap ***/
   { "glXCreateGLXPixmapMESA", (GLvoid *) glXCreateGLXPixmapMESA, NULL },

   /*** GLX_MESA_release_buffers ***/
   { "glXReleaseBuffersMESA", (GLvoid *) glXReleaseBuffersMESA, NULL },

   /*** GLX_MESA_set_3dfx_mode ***/
   { "glXSet3DfxModeMESA", (GLvoid *) glXSet3DfxModeMESA, NULL },

   /*** GLX_MESA_swap_control ***/
   { "glXSwapIntervalMESA", (GLvoid *) glXSwapIntervalMESA, NULL },
   { "glXGetSwapIntervalMESA", (GLvoid *) glXGetSwapIntervalMESA, NULL },

   /*** GLX_MESA_swap_frame_usage ***/
   { "glXBeginFrameTrackingMESA", (GLvoid *) glXBeginFrameTrackingMESA, NULL },
   { "glXEndFrameTrackingMESA", (GLvoid *) glXEndFrameTrackingMESA, NULL },
   { "glXGetFrameUsageMESA", (GLvoid *) glXGetFrameUsageMESA, NULL },
   { "glXQueryFrameTrackingMESA", (GLvoid *) glXQueryFrameTrackingMESA, NULL },

   /*** GLX_ARB_get_proc_address ***/
   { "glXGetProcAddressARB", (GLvoid *) glXGetProcAddressARB, NULL },

   /*** GLX 1.4 ***/
   { "glXGetProcAddress", (GLvoid *) glXGetProcAddress, NULL },

   /*** GLX_???_allocate_memory ***/
   { "glXAllocateMemoryNV", (GLvoid *) glXAllocateMemoryNV, NULL },
   { "glXFreeMemoryNV", (GLvoid *) glXFreeMemoryNV, NULL },

   /*** GLX_MESA_agp_pointer ***/
   { "glXGetAGPOffsetMESA", (GLvoid *) glXGetAGPOffsetMESA, NULL },

   /*** GLX_OML_sync_control ***/
   { "glXWaitForSbcOML", (GLvoid *) glXWaitForSbcOML, NULL },
   { "glXWaitForMscOML", (GLvoid *) glXWaitForMscOML, NULL },
   { "glXSwapBuffersMscOML", (GLvoid *) glXSwapBuffersMscOML, NULL },
   { "glXGetMscRateOML", (GLvoid *) glXGetMscRateOML, NULL },
   { "glXGetSyncValuesOML", (GLvoid *) glXGetSyncValuesOML, NULL },

   /***
    *** Internal functions useful to DRI drivers
    *** With this, the DRI drivers shouldn't need dlopen()/dlsym() to
    *** access internal libGL functions which may or may not exist.
    ***/
   { "__glXInitialize", (GLvoid *) __glXInitialize, NULL },
   { "__glXFindDRIScreen", (GLvoid *) __glXFindDRIScreen, NULL },
   { "__glXGetInternalVersion", (GLvoid *) __glXGetInternalVersion, NULL },
   { "__glXRegisterGLXExtensionString", (GLvoid *) __glXRegisterGLXExtensionString, NULL },
   { "__glXRegisterGLXFunction", (GLvoid *) __glXRegisterGLXFunction, NULL },
   { "__glXWindowExists", (GLvoid *) __glXWindowExists, NULL },

   { "__glXEnableExtension", (GLvoid *) __glXEnableExtension, NULL },
   { "__glXDisableExtension", (GLvoid *) __glXDisableExtension, NULL },
   { "__glXAddExtension", (GLvoid *) __glXAddExtension, NULL },

   { "__glXGetUST", (GLvoid *) __glXGetUST, NULL },

   { NULL, NULL, NULL }   /* end of list */
};


static struct name_address_pair *Dynamic_GLX_functions = NULL;


/*
 * Drivers can call this function to append the name of a new GLX
 * extension string to __glXGLXClientExtensions.  Then, when the user
 * calls glXGetClientString() they'll see it listed.
 * This is a companion to __glXRegisterGLXFunction().
 */
void
__glXRegisterGLXExtensionString(const char *extName)
{
   __glXEnableExtension( extName, GL_TRUE );
}


/**
 * DRI drivers should call this function if they want to extend
 * the GLX API.  After registering a new GLX function, the user
 * can query and use it by calling \c glXGetProcAddress.
 * 
 * \param funcName name of new GLX function
 * \param funcAddr pointer to the function
 * \return Address of previously registered function with this name or NULL.
 * 
 * \sa __glXEnableExtension glXGetProcAddress
  */
void *
__glXRegisterGLXFunction(const char *funcName, void *funcAddr)
{
   struct name_address_pair *ext;

   assert(funcName);
   assert(funcName[0] == 'g');
   assert(funcName[1] == 'l');
   assert(funcName[2] == 'X');

   /* look if the function is already registered */
   for (ext = Dynamic_GLX_functions; ext; ext = ext->Next) {
      if (strcmp(ext->Name, funcName) == 0) {
	 /* It's up the caller to use this return value if he wants
	  * to chain-call or wrap the previously registered function.
	  */
         void *prevAddr = ext->Address;
	 ext->Address = funcAddr;
	 return prevAddr;
      }
   }

   /* add new function */
   ext = Xmalloc(sizeof(struct name_address_pair));
   if (!ext)
      return NULL;
   ext->Name = __glXstrdup(funcName);
   if (!ext->Name) {
      Xfree(ext);
      return NULL;
   }
   ext->Address = funcAddr;
   ext->Next = Dynamic_GLX_functions;
   Dynamic_GLX_functions = ext;
   return NULL;
}


static const GLvoid *
get_glx_proc_address(const char *funcName, GLboolean dynamic_only)
{
   const struct name_address_pair *ext;
   GLuint i;

   /* try dynamic functions */
   for (ext = Dynamic_GLX_functions; ext; ext = ext->Next) {
      if (strcmp(ext->Name, funcName) == 0) {
	 return ext->Address;
      }
   }

   /* try static functions */
   if ( ! dynamic_only ) {	
      for (i = 0; GLX_functions[i].Name; i++) {
	 if (strcmp(GLX_functions[i].Name, funcName) == 0)
	     return GLX_functions[i].Address;
      }
   }

   return NULL;
}


#ifndef GLX_BUILT_IN_XMESA
void (*glXGetProcAddressARB(const GLubyte *procName))( void )
{
   typedef void (*gl_function)( void );
   gl_function f;

   f = (gl_function) get_glx_proc_address((const char *) procName, GL_FALSE);
   if (f) {
      return f;
   }
#if defined(GLX_DIRECT_RENDERING)
   else if (procName[0] == 'g' && procName[1] == 'l' && procName[2] == 'X') {
      /* The user might be asking for a glX function that might be
       * dynamically added by a driver.  Call __glXRegisterExtensions()
       * to try to make that happen.
       */
      __glXRegisterExtensions();
      f = (gl_function) get_glx_proc_address((const char *) procName, GL_TRUE);
      return f; /* may be NULL */
   }
#endif
   /* try regular "gl*" functions */
   f = (gl_function) _glapi_get_proc_address((const char *) procName);
   return f;
}

/* GLX 1.4 */
void (*glXGetProcAddress(const GLubyte *procName))( void )
{
   return glXGetProcAddressARB(procName);
}
#endif


/*
 * AGP memory allocation
 */
void *GLX_PREFIX(glXAllocateMemoryNV)(GLsizei size,
				      GLfloat readFrequency,
				      GLfloat writeFrequency,
				      GLfloat priority)
{
   /* This is special - search the list of dynamically-added functions
    * and call the allocator if present.
    * More typically, the user will have gotten a pointer to
    * glXAllocateMemoryNV() via glXGetProcAddress() so we won't be
    * doing this.
    */
   typedef void * (*allocFunc)(GLsizei size, GLfloat readFrequency, GLfloat writeFrequency, GLfloat priority);
   static allocFunc f = (allocFunc) NULL;

   if (!f) {
      f = (allocFunc) get_glx_proc_address( "glXAllocateMemoryNV", GL_TRUE );
   }

   if (f)
      return (*f)(size, readFrequency, writeFrequency, priority);
   return NULL;
}


void GLX_PREFIX(glXFreeMemoryNV)(GLvoid *pointer)
{
   /* This is special - search the list of dynamically-added functions
    * and call the free func if present.
    * More typically, the user will have gotten a pointer to
    * glXFreeMemoryNV() via glXGetProcAddress() so we won't be
    * doing this.
    */
   typedef void * (*freeFunc)(GLvoid *pointer);
   static freeFunc f = (freeFunc) NULL;

   if (!f) {
      f = (freeFunc) get_glx_proc_address( "glXFreeMemoryNV", GL_TRUE );
   }

   if (f)
      (*f)(pointer);
}


GLuint GLX_PREFIX(glXGetAGPOffsetMESA)( const GLvoid *pointer )
{
   /* This is special - search the list of dynamically-added functions
    * and call the free func if present.
    * More typically, the user will have gotten a pointer to
    * glXGetAGPOffsetMESA() via glXGetProcAddress() so we won't be
    * doing this.
    */
   typedef GLuint (*getAGPOffsetFunc)(const GLvoid *pointer);
   static getAGPOffsetFunc f = (getAGPOffsetFunc) NULL;

   if (!f) {
      f = (getAGPOffsetFunc) get_glx_proc_address( "glXGetAGPOffsetMESA",
						   GL_TRUE );
   }

   if (f)
      return (*f)(pointer);
   else
      return ~0;
}



/*
 * Return our version number (YYYYMMDD format).  This might be used by
 * the DRI drivers to determine how new libGL is at runtime.
 */
int __glXGetInternalVersion(void)
{
    /* History:
     * 20021121 - Initial version
     * 20021128 - Added __glXWindowExists() function
     * 20021207 - Added support for dynamic GLX extensions,
     *            GLX_SGI_swap_control, GLX_SGI_video_sync,
     *            GLX_OML_sync_control, and GLX_MESA_swap_control.
     *            Never officially released.  Do NOT test against
     *            this version.  Use 20030317 instead.
     * 20030317 - Added support GLX_SGIX_fbconfig,
     *            GLX_MESA_swap_frame_usage, GLX_OML_swap_method,
     *            GLX_{ARB,SGIS}_multisample, and
     *            GLX_SGIX_visual_select_group.
     * 20030606 - Added support for GLX_SGI_make_current_read.
     */
    return 20030606;
}



static Bool windowExistsFlag;

static int windowExistsErrorHandler(Display *dpy, XErrorEvent *xerr)
{
    if (xerr->error_code == BadWindow) {
        windowExistsFlag = GL_FALSE;
    }
    return 0;
}

/*
 * Utility function useful to DRI drivers.
 */
Bool __glXWindowExists(Display *dpy, GLXDrawable draw)
{
    XWindowAttributes xwa;
    int (*oldXErrorHandler)(Display *, XErrorEvent *);

    XSync(dpy, GL_FALSE);
    windowExistsFlag = GL_TRUE;
    oldXErrorHandler = XSetErrorHandler(windowExistsErrorHandler);
    XGetWindowAttributes(dpy, draw, &xwa); /* dummy request */
    XSetErrorHandler(oldXErrorHandler);
    return windowExistsFlag;
}


/**
 * Get the unadjusted system time (UST).  Currently, the UST is measured in
 * microseconds since Epoc.  The actual resolution of the UST may vary from
 * system to system, and the units may vary from release to release.
 *
 * \param ust Location to store the 64-bit UST
 * \returns Zero on success or a negative errno value on failure.
 */
int __glXGetUST( int64_t * ust )
{
    struct timeval  tv;
    
    if ( ust == NULL ) {
	return -EFAULT;
    }

    if ( gettimeofday( & tv, NULL ) == 0 ) {
	ust[0] = (tv.tv_sec * 1000000) + tv.tv_usec;
	return 0;
    } else {
	return -errno;
    }
}
