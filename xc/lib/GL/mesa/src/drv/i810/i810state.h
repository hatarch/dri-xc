#ifndef _I810_STATE_H
#define _I810_STATE_H

#include "i810context.h"

extern void i810DDInitState( GLcontext *ctx );
extern void i810DDInitStateFuncs( GLcontext *ctx );
extern void i810DDRenderPrimitive( GLcontext *ctx, GLenum prim );


#endif
