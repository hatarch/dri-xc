#include "gamma_context.h"
#include "gamma_vb.h"
#include "mem.h"
#include "mmath.h"
#include "stages.h"

#define COL {							\
	GLubyte *col = &(VB->Color[0]->data[i][0]);		\
	v->color[0].alpha = col[3];	\
	v->color[0].red   = col[0];	\
	v->color[0].green = col[1];	\
	v->color[0].blue  = col[2];	\
}

#define COORD {					\
	GLfloat *win = VB->Win.data[i];		\
	v->w = win[3]; \
	v->x = (GLfloat)(win[0]/gmesa->driScreen->fbWidth) + gammaxoff;	\
	v->y = (GLfloat)(win[1]/gmesa->driScreen->fbHeight) + gammayoff;\
	v->z = (GLfloat)(win[2] * gmesa->depth_scale);	\
}	

#define TEX0								\
do {									\
   v->ts0 = tc0[i][0];					\
   v->tt0 = tc0[i][1];					\
} while (0)

#define TEX0_4								\
do {									\
   if ( VB->TexCoordPtr[0]->size == 4 ) {				\
      GLfloat (*tc)[4] = VB->TexCoordPtr[0]->data;			\
      v = &(GAMMA_DRIVER_DATA(VB)->verts[start]);			\
      for ( i = start ; i < end ; i++, v++ ) {				\
	 float oow = 1.0 / tc[i][3];					\
	 v->w *= tc[i][3];						\
	 v->ts0 *= oow;						\
	 v->tt0 *= oow;						\
      }									\
   }									\
} while (0)

#define NOP

#define SETUPFUNC(name,win,col,tex0,tex0_4)				\
static void name(struct vertex_buffer *VB, GLuint start, GLuint end)	\
{									\
	gammaContextPtr gmesa = GAMMA_CONTEXT(VB->ctx);			\
	gamma_vertex *v;						\
   	GLfloat (*tc0)[4];						\
	GLfloat gammaxoff = 0.0;					\
	GLfloat gammayoff = 0.0;					\
	int i;								\
	(void) gmesa; (void) gammaxoff; (void) gammayoff;		\
									\
	if (0)								\
		fprintf(stderr, #name ": VB(%p) start(%d) end(%d)\n",	\
			VB, start, end);				\
	gl_import_client_data(VB, VB->ctx->RenderFlags,			\
			      (VB->ClipOrMask				\
			       ? VEC_WRITABLE | VEC_GOOD_STRIDE		\
			       : VEC_GOOD_STRIDE));			\
									\
   	tc0 = VB->TexCoordPtr[0]->data;					\
									\
	v = &(GAMMA_DRIVER_DATA(VB)->verts[start]);			\
									\
	if (VB->ClipOrMask == 0) {					\
		for (i = start; i < end; i++, v++) {			\
			win;						\
			col;						\
			tex0;						\
		}							\
	} else {							\
		for (i = start; i < end; i++, v++) {			\
			if (VB->ClipMask[i] == 0) {			\
				win;					\
				tex0;					\
			}						\
			col;						\
		}							\
	}								\
	tex0_4;								\
}

SETUPFUNC(rs_w,		COORD,NOP,NOP,NOP)
SETUPFUNC(rs_wg,	COORD,COL,NOP,NOP)
SETUPFUNC(rs_g,		NOP,COL,NOP,NOP)
SETUPFUNC(rs_wt0,	COORD,NOP,TEX0,TEX0_4)
SETUPFUNC(rs_wgt0,	COORD,COL,TEX0,TEX0_4)
SETUPFUNC(rs_gt0,	NOP,COL,TEX0,TEX0_4)

static void rs_invalid(struct vertex_buffer *VB, GLuint start, GLuint end)
{
	fprintf(stderr, "gammaRasterSetup(): invalid setup function\n");
}

typedef void (*setupFunc)(struct vertex_buffer *, GLuint, GLuint);

static setupFunc setup_func[10];

void gammaDDSetupInit(void)
{
	int i;

	for (i = 0; i < 10; i++)
		setup_func[i] = rs_invalid;

	setup_func[GAMMA_VB_WIN_BIT]					= rs_w;
	setup_func[GAMMA_VB_RGBA_BIT]					= rs_g;
	setup_func[GAMMA_VB_WIN_BIT|GAMMA_VB_RGBA_BIT]			= rs_wg;
	setup_func[GAMMA_VB_WIN_BIT|GAMMA_VB_TEX_BIT]			= rs_wt0;
	setup_func[GAMMA_VB_RGBA_BIT|GAMMA_VB_TEX_BIT]			= rs_gt0;
	setup_func[GAMMA_VB_WIN_BIT|GAMMA_VB_RGBA_BIT|GAMMA_VB_TEX_BIT]	= rs_wgt0;
}

static void gammaPrintSetupFlags(char *msg, GLuint flags)
{
	fprintf(stderr, "%s: %x %s%s%s\n",
		msg, flags,
		(flags & GAMMA_VB_WIN_BIT)	? " xyz,"  : "",
		(flags & GAMMA_VB_RGBA_BIT)	? " rgba," : "");
}

void gammaDDChooseRasterSetupFunc(GLcontext *ctx)
{
	gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
	int funcindex;

	/* Currently just one full vertex setup type. */
	funcindex = GAMMA_VB_WIN_BIT | GAMMA_VB_RGBA_BIT;

   	if ( ctx->Texture.ReallyEnabled & ENABLE_TEX0 )
      		funcindex |= GAMMA_VB_TEX_BIT;

	if (MESA_VERBOSE)
		gammaPrintSetupFlags("gamma: full setup function", funcindex);

	gmesa->SetupIndex = funcindex;
	ctx->Driver.RasterSetup = setup_func[funcindex];
}

void gammaDDCheckPartialRasterSetup(GLcontext *ctx, struct gl_pipeline_stage *d)
{
	gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
	GLuint tmp = gmesa->SetupDone;

	d->type = 0;
	gmesa->SetupDone = 0;

	if ((ctx->Array.Summary & VERT_OBJ_ANY) == 0)
		return;

	if (ctx->IndirectTriangles)
		return;

	gmesa->SetupDone = tmp;
}

void gammaDDPartialRasterSetup(struct vertex_buffer *VB)
{
	gammaContextPtr gmesa = GAMMA_CONTEXT(VB->ctx);
	GLuint new = VB->pipeline->new_outputs;
	GLuint available = VB->pipeline->outputs;
	GLuint ind = 0;

#if 0
	ind = GAMMA_VB_WIN_BIT | GAMMA_VB_RGBA_BIT;

#else
	if (new & VERT_WIN) {
		new = available;
		ind |= GAMMA_VB_WIN_BIT;
	}

	if (new & VERT_RGBA)
		ind |= GAMMA_VB_RGBA_BIT;

	if (new & VERT_TEX0_ANY)
		ind |= GAMMA_VB_TEX_BIT;

	gmesa->SetupDone &= ~ind;
	ind &= gmesa->SetupIndex;
	gmesa->SetupDone |= ind;
#endif

	if (MESA_VERBOSE)
		gammaPrintSetupFlags("gamma: partial setup function", ind);

	if (ind)
		setup_func[ind](VB, VB->Start, VB->Count);
}

void gammaDDDoRasterSetup(struct vertex_buffer *VB)
{
	GLcontext *ctx = VB->ctx;

	if (VB->Type == VB_CVA_PRECALC)
		gammaDDPartialRasterSetup(VB);
	else if (ctx->Driver.RasterSetup)
		ctx->Driver.RasterSetup(VB, VB->CopyStart, VB->Count);
}

void gammaDDResizeVB(struct vertex_buffer *VB, GLuint size)
{
	GAMMAVertexBufferPtr mvb = GAMMA_DRIVER_DATA(VB);

	while (mvb->size < size)
		mvb->size *= 2;

	free(mvb->verts);
	mvb->verts = (gamma_vertex *)malloc(sizeof(gamma_vertex) * mvb->size);
	if (!mvb->verts) {
		fprintf(stderr, "gamma-glx: out of memory !\n");
		exit(1);
	}

	gl_vector1ui_free(&mvb->clipped_elements);
	gl_vector1ui_alloc(&mvb->clipped_elements, VEC_WRITABLE, mvb->size, 32);
	if (!mvb->clipped_elements.start) {
		fprintf(stderr, "gamma-glx: out of memory !\n");
		exit(1);
	}

	ALIGN_FREE(VB->ClipMask);
	VB->ClipMask = (GLubyte *) ALIGN_MALLOC(sizeof(GLubyte) * mvb->size, 4);
	if (!VB->ClipMask) {
		fprintf(stderr, "gamma-glx: out of memory !\n");
		exit(1);
	}

	if (VB->Type == VB_IMMEDIATE) {
		free(mvb->primitive);
		free(mvb->next_primitive);
		mvb->primitive = (GLuint *)malloc(sizeof(GLuint) * mvb->size);
		mvb->next_primitive = (GLuint *)malloc(sizeof(GLuint) * mvb->size);
		if (!mvb->primitive || !mvb->next_primitive) {
			fprintf(stderr, "gamma-glx: out of memory !\n");
			exit(1);
		}
	}
}

void gammaDDRegisterVB(struct vertex_buffer *VB)
{
	GAMMAVertexBufferPtr mvb;

	mvb = (GAMMAVertexBufferPtr) calloc(1, sizeof(*mvb));
	if (!mvb) {
		fprintf(stderr, "gamma-glx: out of memory !\n");
		exit(1);
	}
	mvb->size = VB->Size * 2;
	mvb->verts = (gamma_vertex *) malloc(sizeof(gamma_vertex) * mvb->size);
	if (!mvb->verts) {
		fprintf(stderr, "gamma-glx: out of memory !\n");
		exit(1);
	}

	gl_vector1ui_alloc(&mvb->clipped_elements, VEC_WRITABLE, mvb->size, 32);
	if (!mvb->clipped_elements.start) {
		fprintf(stderr, "gamma-glx: out of memory !\n");
		exit(1);
	}

	ALIGN_FREE(VB->ClipMask);
	VB->ClipMask = (GLubyte *) ALIGN_MALLOC(sizeof(GLubyte) * mvb->size, 4);
	if (!VB->ClipMask) {
		fprintf(stderr, "gamma-glx: out of memory !\n");
		exit(1);
	}

	mvb->primitive = (GLuint *)malloc(sizeof(GLuint) * mvb->size);
	mvb->next_primitive = (GLuint *)malloc(sizeof(GLuint) * mvb->size);
	if (!mvb->primitive || !mvb->next_primitive) {
		fprintf(stderr, "gamma-glx: out of memory !\n");
		exit(1);
	}

	VB->driver_data = mvb;
}

void gammaDDUnregisterVB(struct vertex_buffer *VB)
{
	GAMMAVertexBufferPtr mvb = GAMMA_DRIVER_DATA(VB);

	if (mvb) {
		if (mvb->verts)
			free(mvb->verts);
		if (mvb->primitive)
			free(mvb->primitive);
		if (mvb->next_primitive)
			free(mvb->next_primitive);
		gl_vector1ui_free(&mvb->clipped_elements);
		free(mvb);
		VB->driver_data = 0;
	}
}
