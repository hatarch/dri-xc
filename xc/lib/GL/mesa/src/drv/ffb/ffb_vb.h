/* $XFree86: xc/lib/GL/mesa/src/drv/ffb/ffb_vb.h,v 1.1 2000/06/20 05:08:40 dawes Exp $ */

#ifndef _FFB_VB_H
#define _FFB_VB_H

#include "mtypes.h"
#include "macros.h"
#include "mmath.h"
#include "tnl/t_context.h"
#include "swrast/swrast.h"


#if defined(USE_SPARC_ASM) && defined(__GNUC__) && defined(__sparc__)
static __inline__ int iround(float f)
{
	int r;
	__asm__ ("fstoi %1, %0" : "=r" (r) : "f" (f));
	return r;
}
#define FFB_IROUND(X)	iround(X)
#else
#define FFB_IROUND(X)	IROUND(X)
#endif

#define FFB_2_30_FIXED_SCALE		1073741824.0f
#define FFB_2_30_FLOAT_TO_FIXED(X)	(FFB_IROUND((X) * FFB_2_30_FIXED_SCALE))
#define FFB_2_30_FIXED_TO_FLOAT(X)	(((GLfloat)(X)) * 1.0f / FFB_2_30_FIXED_SCALE)

#define FFB_16_16_FIXED_SCALE		65536.0f
#define FFB_16_16_FLOAT_TO_FIXED(X)	(FFB_IROUND((X) * FFB_16_16_FIXED_SCALE))
#define FFB_16_16_FIXED_TO_FLOAT(X)	(((GLfloat)(X)) * 1.0f / FFB_16_16_FIXED_SCALE)

#define FFB_Z_FROM_FLOAT(VAL)	  FFB_2_30_FLOAT_TO_FIXED(VAL)
#define FFB_Z_TO_FLOAT(VAL)	  FFB_2_30_FIXED_TO_FLOAT(VAL)
#define FFB_XY_FROM_FLOAT(VAL)	  FFB_16_16_FLOAT_TO_FIXED(VAL)
#define FFB_XY_TO_FLOAT(VAL)	  FFB_16_16_FIXED_TO_FLOAT(VAL)

#define FFB_UBYTE_FROM_COLOR(VAL) (((GLuint)(FFB_2_30_FIXED_TO_FLOAT(VAL) * 255.0)))

#define FFB_PACK_CONST_UBYTE_ARGB_COLOR(C) 		\
        ((FFB_UBYTE_FROM_COLOR(C.alpha) << 24) |	\
         (FFB_UBYTE_FROM_COLOR(C.blue)  << 16) |	\
         (FFB_UBYTE_FROM_COLOR(C.green) <<  8) |	\
         (FFB_UBYTE_FROM_COLOR(C.red)   <<  0))

#define FFB_COLOR_FROM_UNCLAMPED_FLOAT(VAL) FFB_2_30_FLOAT_TO_FIXED(CLAMP((VAL), 0.0f, 1.0f))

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

#endif /* !(_FFB_VB_H) */
