#ifndef _FXCVA_H_
#define _FXCVA_H_



extern GLboolean fxMergeAndRenderCVA( struct vertex_buffer *VB,
				      struct vertex_buffer *cvaVB );



extern void fxRenderCVAElements( struct vertex_buffer *VB,
				 GLenum mode,
				 GLuint *elts,
				 GLuint n );


extern GLboolean fxCheckCVA( GLcontext *ctx );


extern void fxPrecalcCVA( struct vertex_buffer *VB );



#endif

