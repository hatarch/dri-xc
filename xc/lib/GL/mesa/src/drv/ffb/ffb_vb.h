/* $XFree86: xc/lib/GL/mesa/src/drv/ffb/ffb_vb.h,v 1.1 2000/06/20 05:08:40 dawes Exp $ */

#ifndef _FFB_VB_H
#define _FFB_VB_H

#include "mtypes.h"
#include "tnl/t_context.h"
#include "swrast/swrast.h"


#define FFB_COLOR_FROM_UBYTE(VAL) (((((GLuint)(VAL)) + 1) & (255 << 1)) << (30 - 8))
#define FFB_UBYTE_FROM_COLOR(VAL) (((VAL >> (30-8)) - 1) & 255)
#define FFB_Z_FROM_FLOAT(VAL)	  ((GLint)((VAL) * 1073741824.0f))
#define FFB_Z_TO_FLOAT(VAL)	  (((GLfloat)(VAL)) * 1.0/1073741824.0f)
#define FFB_XY_FROM_FLOAT(VAL)	  ((GLuint)((VAL) * 65536.0f))
#define FFB_XY_TO_FLOAT(VAL)	  (((GLfloat)(VAL)) * 1.0/65536.0f)

#define FFB_PACK_CONST_UBYTE_ARGB_COLOR(C) 		\
        ((FFB_UBYTE_FROM_COLOR(C.alpha) << 0) |	\
         (FFB_UBYTE_FROM_COLOR(C.red)   << 8) |	\
         (FFB_UBYTE_FROM_COLOR(C.green) << 16) |	\
         (FFB_UBYTE_FROM_COLOR(C.blue)  << 24))


/* FIX ME: Need to clamp colors to 0..1 (use UNCLAMPED_COLOR_TO_UBYTE_COLOR)
 */
#define FFB_COLOR_FROM_UNCLAMPED_FLOAT(f) FFB_COLOR_FROM_UBYTE((GLubyte)(f*255.0))

#define FFB_PACK_VERTEX_FLOAT_ARGB_COLOR(v, n, col) 		\
	v->color[n].alpha = FFB_COLOR_FROM_UNCLAMPED_FLOAT(col[3]);	\
	v->color[n].red   = FFB_COLOR_FROM_UNCLAMPED_FLOAT(col[0]);	\
	v->color[n].green = FFB_COLOR_FROM_UNCLAMPED_FLOAT(col[1]);	\
	v->color[n].blue  = FFB_COLOR_FROM_UNCLAMPED_FLOAT(col[2]);	\


#define _FFB_NEW_VERTEX (_DD_NEW_TRI_LIGHT_TWOSIDE)

extern void ffbDDSetupInit(void);
extern void ffbChooseVertexState(GLcontext *);
extern void ffbInitVB( GLcontext *ctx );
extern void ffbFreeVB( GLcontext *ctx );
extern void ffb_translate_vertex( GLcontext *ctx, const ffb_vertex *src,
				  SWvertex *dst );

#endif /* !(_FFB_VB_H) */
