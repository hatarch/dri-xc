/* $XFree86: xc/lib/GL/mesa/src/drv/ffb/ffb_vb.c,v 1.2 2000/09/24 13:51:03 alanh Exp $
 *
 * GLX Hardware Device Driver for Sun Creator/Creator3D
 * Copyright (C) 2000 David S. Miller
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * DAVID MILLER, OR ANY OTHER CONTRIBUTORS BE LIABLE FOR ANY CLAIM, 
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR 
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE 
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 *
 *    David S. Miller <davem@redhat.com>
 */

#include "ffb_xmesa.h"
#include "ffb_context.h"
#include "ffb_vb.h"
#include "mem.h"
#include "tnl/t_context.h"
#include "swrast_setup/swrast_setup.h"

#define GET_COLOR(ptr, idx) (((GLfloat (*)[4])((ptr)->Ptr))[idx])

#define COL {						\
	GLfloat *col = GET_COLOR(VB->ColorPtr[0], i);	\
        FFB_PACK_VERTEX_FLOAT_ARGB_COLOR( v, 0, col );	\
}


#define COL2 {						\
	GLfloat *col0 = GET_COLOR(VB->ColorPtr[0], i);	\
	GLfloat *col1 = GET_COLOR(VB->ColorPtr[1], i);	\
        FFB_PACK_VERTEX_FLOAT_ARGB_COLOR( v, 0, col0 );	\
        FFB_PACK_VERTEX_FLOAT_ARGB_COLOR( v, 1, col1 );	\
}


/* TODO: push all math into a hardware-specific viewport matrix.
 */
#define COORD {						\
	GLfloat *proj = VB->ProjectedClipPtr->data[i];	\
	GLfloat tmp;					\
	tmp =     s[0]  * proj[0] + s[12] + ffbxoff;	\
	v->x = FFB_XY_FROM_FLOAT(tmp);		\
	tmp  = - (s[5]  * proj[1] + s[13]) + ffbyoff;	\
	v->y = FFB_XY_FROM_FLOAT(tmp);		\
	tmp  =    s[10] * proj[2] + s[14];		\
	v->z = FFB_Z_FROM_FLOAT(proj[2]);		\
}	

#define NOP

#define SETUPFUNC(name,win,col)						\
static void name(GLcontext *ctx, GLuint start, GLuint end)		\
{									\
	struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;		\
	ffbContextPtr fmesa = FFB_CONTEXT(ctx);				\
	__DRIdrawablePrivate *dPriv = fmesa->driDrawable;		\
	ffb_vertex *v;							\
	GLfloat ffbxoff = dPriv->x - 0.5;				\
	GLfloat ffbyoff = dPriv->h - 0.5 + dPriv->y;			\
        const GLfloat *s = ctx->Viewport._WindowMap.m;			\
	int i;								\
	(void) fmesa; (void) ffbxoff; (void) ffbyoff; (void) s;		\
									\
	if (0)								\
		fprintf(stderr, #name ": VB(%p) start(%d) end(%d)\n",	\
			VB, start, end);				\
	/* Flush the vertex cache. */					\
	fmesa->vtx_cache[0] = fmesa->vtx_cache[1] =			\
		fmesa->vtx_cache[2] = fmesa->vtx_cache[3] = NULL;	\
									\
	v = &(fmesa->verts[start]);					\
									\
	if (VB->ClipOrMask == 0) {					\
		for (i = start; i < end; i++, v++) {			\
			win;						\
			col;						\
		}							\
	} else {							\
		for (i = start; i < end; i++, v++) {			\
			if (VB->ClipMask[i] == 0) {			\
				win;					\
			}						\
			col;						\
		}							\
	}								\
}

SETUPFUNC(rs_w,		COORD,NOP)
SETUPFUNC(rs_g,		NOP,COL)
SETUPFUNC(rs_g2,	NOP,COL2)
SETUPFUNC(rs_wg,	COORD,COL)
SETUPFUNC(rs_wg2,	COORD,COL2)



static void rs_invalid(GLcontext *ctx, GLuint start, GLuint end)
{
	fprintf(stderr, "ffbRasterSetup(): invalid setup function\n");
}

typedef void (*setupFunc)(GLcontext *, GLuint, GLuint);


#define FFB_VB_RGBA_BIT		0x01
#define FFB_VB_WIN_BIT		0x02
#define FFB_VB_TWOSIDE_BIT	0x04

static setupFunc setup_func[8];

static void init_setup_tab(void)
{
	int i;

	for (i = 0; i < 4; i++)
		setup_func[i] = rs_invalid;

	setup_func[FFB_VB_WIN_BIT]					= rs_w;
	setup_func[FFB_VB_RGBA_BIT]					= rs_g;
	setup_func[FFB_VB_RGBA_BIT|FFB_VB_TWOSIDE_BIT]			= rs_g2;
	setup_func[FFB_VB_WIN_BIT|FFB_VB_RGBA_BIT]			= rs_wg;
	setup_func[FFB_VB_WIN_BIT|FFB_VB_RGBA_BIT|FFB_VB_TWOSIDE_BIT]	= rs_wg2;
}

static void ffbPrintSetupFlags(char *msg, GLuint flags)
{
	fprintf(stderr, "%s: %x %s%s%s\n",
		msg, flags,
		(flags & FFB_VB_WIN_BIT)	? " xyz,"  : "",
		(flags & FFB_VB_TWOSIDE_BIT)	? " twoside,"  : "",
		(flags & FFB_VB_RGBA_BIT)	? " rgba," : "");
}

static void ffbDDBuildVertices( GLcontext *ctx, GLuint start, GLuint count, 
				GLuint newinputs )
{
	ffbContextPtr fmesa = FFB_CONTEXT(ctx);
	GLuint ind = 0;

	if (!newinputs) 
		return;

	if (1) {
		setup_func[fmesa->setupindex](ctx, start, count);
	}
	else {
		if (newinputs & VERT_CLIP) 
			ind = ~0;
	
		if (newinputs & VERT_RGBA)
			ind |= (FFB_VB_RGBA_BIT|FFB_VB_TWOSIDE_BIT);
		
		ind |= fmesa->setupnewinputs;
		fmesa->setupnewinputs = 0;
		
		ind &= fmesa->setupindex;
		
		if (MESA_VERBOSE)
			ffbPrintSetupFlags("ffb: partial setup function", ind);

		if (ind)
			setup_func[ind](ctx, start, count);
	}
}

void ffbChooseVertexState( GLcontext *ctx )
{
 	TNLcontext *tnl = TNL_CONTEXT(ctx);
	ffbContextPtr fmesa = FFB_CONTEXT(ctx);
	int funcindex;

	/* Currently just one full vertex setup type. */
	funcindex = FFB_VB_WIN_BIT | FFB_VB_RGBA_BIT;

	if (ctx->_TriangleCaps & DD_TRI_LIGHT_TWOSIDE)
		funcindex |= FFB_VB_TWOSIDE_BIT;

	if (MESA_VERBOSE)
		ffbPrintSetupFlags("ffb: full setup function", funcindex);

	fmesa->setupindex = funcindex;

	tnl->Driver.BuildProjectedVertices = ffbDDBuildVertices;
	tnl->Driver.RenderInterp = _swsetup_RenderInterp;
	tnl->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
}


void ffb_translate_vertex( GLcontext *ctx, const ffb_vertex *src,
			   SWvertex *dst )
{
	ffbContextPtr fmesa = FFB_CONTEXT(ctx);
	__DRIdrawablePrivate *dPriv = fmesa->driDrawable;
	GLfloat ffbxoff = dPriv->x - 0.5;
	GLfloat ffbyoff = dPriv->h - 0.5 + dPriv->y;

	dst->win[0] =   FFB_XY_TO_FLOAT(src->x) - ffbxoff;
	dst->win[1] =   - FFB_XY_TO_FLOAT(src->y) + ffbyoff;
	dst->win[2] =   FFB_Z_TO_FLOAT(src->z);
	dst->win[3] =   1.0;
      
	dst->color[0] = FFB_COLOR_FROM_UBYTE(src->color[0].red);
	dst->color[1] = FFB_COLOR_FROM_UBYTE(src->color[0].green);
	dst->color[2] = FFB_COLOR_FROM_UBYTE(src->color[0].blue);
	dst->color[3] = FFB_COLOR_FROM_UBYTE(src->color[0].alpha);
}

void ffbInitVB( GLcontext *ctx )
{
	ffbContextPtr fmesa = FFB_CONTEXT(ctx);
	GLuint size = TNL_CONTEXT(ctx)->vb.Size;

	fmesa->verts = (ffb_vertex *)ALIGN_MALLOC(size * sizeof(ffb_vertex), 32);

	{
		static int firsttime = 1;
		if (firsttime) {
			init_setup_tab();
			firsttime = 0;
		}
	}
}


void ffbFreeVB( GLcontext *ctx )
{
	ffbContextPtr fmesa = FFB_CONTEXT(ctx);
	if (fmesa->verts) {
		ALIGN_FREE(fmesa->verts);
		fmesa->verts = 0;
	}
}
