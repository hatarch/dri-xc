#include "trident_context.h"
#include "tnl/tnl.h"
#include "tnl/t_context.h"
#include "tnl/t_pipeline.h"


extern void tridentBuildVertices( GLcontext *ctx, 
			 GLuint start, 
			 GLuint count,
			 GLuint newinputs );
#define TRIDENT_RGBA_BIT 2

static void tridentRenderPrimitive( GLcontext *ctx, GLenum prim )
{
}

static void tridentRunPipeline( GLcontext *ctx )
{
   tridentChooseVertexState( ctx );

   _tnl_run_pipeline( ctx );
}

static void tridentRenderStart( GLcontext *ctx )
{
   tridentCheckTexSizes( ctx );
}

static void tridentRenderFinish( GLcontext *ctx )
{
}

static void tridentResetLineStipple( GLcontext *ctx )
{
}

void tridentDDInitTriFuncs( GLcontext *ctx )
{
   TNLcontext *tnl = TNL_CONTEXT(ctx);

   tnl->Driver.RunPipeline = tridentRunPipeline;
   tnl->Driver.Render.Start = tridentRenderStart;
   tnl->Driver.Render.Finish = tridentRenderFinish; 
   tnl->Driver.Render.PrimitiveNotify = tridentRenderPrimitive;
   tnl->Driver.Render.ResetLineStipple = tridentResetLineStipple;
   tnl->Driver.Render.BuildVertices = tridentBuildVertices;
}
