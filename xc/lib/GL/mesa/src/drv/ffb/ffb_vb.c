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
#include "stages.h"

#define COL {						\
	GLubyte *col = &(VB->Color[0]->data[i][0]);	\
        FFB_PACK_VERTEX_UBYTE_ARGB_COLOR( v, 0, col );	\
}


#define COL2 {						\
	GLubyte *col0 = &(VB->ColorPtr[0]->data[i][0]);	\
	GLubyte *col1 = &(VB->ColorPtr[1]->data[i][0]);	\
        FFB_PACK_VERTEX_UBYTE_ARGB_COLOR( v, 0, col0 );	\
        FFB_PACK_VERTEX_UBYTE_ARGB_COLOR( v, 1, col1 );	\
}


/* TODO: push all math into a hardware-specific viewport matrix.
 */
#define COORD {						\
	GLfloat *win = VB->ProjectedClipPtr->data[i];	\
	GLfloat tmp;					\
	tmp =     s[0]  * proj[0] + s[12] + ffbxoff;	\
	v->x = FFB_COORD_FROM_FLOAT(tmp);		\
	tmp  = - (s[5]  * proj[1] + s[13]) + ffbyoff;	\
	v->y = FFB_COORD_FROM_FLOAT(tmp);		\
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
	int i;								\
	(void) fmesa; (void) ffbxoff; (void) ffbyoff;			\
									\
	if (0)								\
		fprintf(stderr, #name ": VB(%p) start(%d) end(%d)\n",	\
			VB, start, end);				\
	/* Flush the vertex cache. */					\
	fmesa->vtx_cache[0] = fmesa->vtx_cache[1] =			\
		fmesa->vtx_cache[2] = fmesa->vtx_cache[3] = NULL;	\
									\
	v = &(FFB_DRIVER_DATA(VB)->verts[start]);			\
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
SETUPFUNC(rs_wg,	COORD,COL)



static void rs_invalid(struct vertex_buffer *VB, GLuint start, GLuint end)
{
	fprintf(stderr, "ffbRasterSetup(): invalid setup function\n");
}

typedef void (*setupFunc)(GLcontext *, GLuint, GLuint);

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
	ffbContextPtr fmesa = FFB_CONTEXT(VB->ctx);
	struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
	GLuint ind = 0;

	if (!newinputs) 
		return;

	if (1) {
		setup_func[fmesa->setupindex](ctx, start, count);
	}
	else {
		if (newinputs & VERT_WIN) 
			ind = ~0;
	
		if (newinputs & VERT_RGBA)
			ind |= (FFB_VB_RGBA_BIT|FFB_VB_TWOSIDE_BIT);
		
		ind |= fmesa->setupnewinputs;
		fmesa->setupnewinputs = 0;
		
		ind &= fmesa->setupindex;
		
		if (MESA_VERBOSE)
			ffbPrintSetupFlags("ffb: partial setup function", ind);

		if (ind)
			setup_func[ind](VB, start, count);
	}
}

void ffbChooseVertexState( GLcontext *ctx )
{
	ffbContextPtr fmesa = FFB_CONTEXT(ctx);
	int funcindex;

	/* Currently just one full vertex setup type. */
	funcindex = FFB_VB_WIN_BIT | FFB_VB_RGBA_BIT;

	if (ctx->TriangleCaps & DD_TRI_LIGHT_TWOSIDE)
		funcindex |= FFB_VB_TWOSIDE_BIT;

/*  	FALLBACK( fmesa, FFB_FALLBACK_TEXTURE, ctx->Texture.ReallyEnabled); */

	if (MESA_VERBOSE)
		ffbPrintSetupFlags("ffb: full setup function", funcindex);

	fmesa->setupindex = funcindex;

	ctx->Driver.BuildProjectedVertices = ffbDDBuildVertices;
	ctx->Driver.RenderInterp = _swsetup_RenderInterp;
	ctx->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
}


void ffbInitVB( GLcontext *ctx )
{
	ffbContextPtr fmesa = FFB_CONTEXT(ctx);
	GLuint size = TNL_CONTEXT(ctx)->vb.Size;

	fmesa->verts = (char *)ALIGN_MALLOC(size * sizeof(ffbVert), 32);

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
