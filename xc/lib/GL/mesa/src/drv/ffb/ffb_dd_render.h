/* $XFree86: $ */

#ifndef _FFB_DD_RENDER_H
#define _FFB_DD_RENDER_H

#include "mtypes.h"

#define _FFB_NEW_RENDERSTATE (_DD_NEW_TRI_UNFILLED |		\
			      _DD_NEW_TRI_LIGHT_TWOSIDE |	\
			      _DD_NEW_TRI_OFFSET)

extern void ffbChooseRenderState(GLcontext *ctx);
			      

#endif /* !(_FFB_DD_RENDER_H) */
