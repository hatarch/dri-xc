/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __TDFX_PIPELINE_H__
#define __TDFX_PIPELINE_H__

#ifdef GLX_DIRECT_RENDERING

#include "context.h"

extern GLboolean tdfxDDBuildPrecalcPipeline( GLcontext *ctx );
extern GLuint tdfxDDRegisterPipelineStages( struct gl_pipeline_stage *out,
					    const struct gl_pipeline_stage *in,
					    GLuint nr );

extern void tdfxDDFastPathInit( void );
extern void tdfxDDFastPath( struct vertex_buffer *VB );

#endif
#endif
