#ifndef _GAMMA_VB_H
#define _GAMMA_VB_H

#include "vb.h"
#include "types.h"

typedef struct {
	GLubyte	alpha;
	GLubyte	red;
	GLubyte	green;
	GLubyte	blue;
} gamma_color;

typedef struct {
	GLfloat	red;
	GLfloat	green;
	GLfloat	blue;
} gamma_speccolor;

typedef struct {
	GLfloat		x,y,z,w;
	GLfloat		tt0, ts0;
	gamma_color	color[2];
	gamma_speccolor	specular;
	GLfloat		fog;
} gamma_vertex;

struct gamma_vertex_buffer_t {
	GLvector1ui	clipped_elements;
	gamma_vertex	*verts;
	int		last_virt;
	GLuint		*primitive;
	GLuint		*next_primitive;
	GLuint		size;
};

typedef struct gamma_vertex_buffer_t *GAMMAVertexBufferPtr;

#define GAMMA_DRIVER_DATA(vb)	((GAMMAVertexBufferPtr)((vb)->driver_data))

#define GAMMA_VB_RGBA_BIT		0x01
#define GAMMA_VB_WIN_BIT		0x02
#define GAMMA_VB_TEX_BIT		0x04
#define GAMMA_VB_FOG_BIT		0x08

extern void gammaDDSetupInit(void);
extern void gammaDDTriangleFuncsInit(void);
extern void gammaChooseRasterSetupFunc(GLcontext *);
extern void gammaDDCheckPartialRasterSetup(GLcontext *, struct gl_pipeline_stage *);
extern void gammaDDPartialRasterSetup(struct vertex_buffer *);
extern void gammaDDDoRasterSetup(struct vertex_buffer *);
extern void gammaDDResizeVB(struct vertex_buffer *, GLuint);
extern void gammaDDRegisterVB(struct vertex_buffer *);
extern void gammaDDUnregisterVB(struct vertex_buffer *);

#endif /* !(_GAMMA_VB_H) */
