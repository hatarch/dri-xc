/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __TDFX_TRIS_H__
#define __TDFX_TRIS_H__

#ifdef GLX_DIRECT_RENDERING

#include "tdfx_vb.h"
#include "tdfx_render.h"

extern void tdfxDDChooseRenderState( GLcontext *ctx );
extern void tdfxDDTriangleFuncsInit( void );


#define TDFX_FLAT_BIT		0x01
#define TDFX_OFFSET_BIT		0x02
#define TDFX_TWOSIDE_BIT	0x04
#define TDFX_CLIPRECT_BIT	0x10
#define TDFX_FALLBACK_BIT	0x20
#define TDFX_MAX_TRIFUNC        0x40


static __inline void tdfx_draw_triangle( tdfxContextPtr fxMesa,
					 tdfxVertex *v0,
					 tdfxVertex *v1,
					 tdfxVertex *v2 )
{
   grDrawTriangle( v0, v1, v2 );
}


static __inline void tdfx_draw_point( tdfxContextPtr fxMesa,
				      tdfxVertex *tmp, float sz )
{
   if ( sz <= 1.0 )
      grDrawPoint( tmp );
   else
   {
      tdfxVertex verts[4];

      verts[0] = *tmp;
      verts[1] = *tmp;
      verts[2] = *tmp;
      verts[3] = *tmp;

      verts[0].v.x = tmp->v.x - sz;
      verts[0].v.y = tmp->v.y - sz;

      verts[1].v.x = tmp->v.x + sz;
      verts[1].v.y = tmp->v.y - sz;

      verts[2].v.x = tmp->v.x + sz;
      verts[2].v.y = tmp->v.y + sz;

      verts[3].v.x = tmp->v.x - sz;
      verts[3].v.y = tmp->v.y + sz;

      grDrawVertexArrayContiguous( GR_TRIANGLE_FAN, 4, verts,
				   sizeof(tdfxVertex) );
   }
}


static __inline void tdfx_draw_line( tdfxContextPtr fxMesa,
				     const tdfxVertex *tmp0,
				     const tdfxVertex *tmp1,
				     float width )
{
   if ( width <= 1.0 )
   {
      grDrawLine( tmp0, tmp1 );
   }
   else
   {
      tdfxVertex verts[4];
      float dx, dy, ix, iy;

      dx = tmp0->v.x - tmp1->v.x;
      dy = tmp0->v.y - tmp1->v.y;

      if (dx * dx > dy * dy) {
	 iy = width * .5;
	 ix = 0;
      } else {
	 iy = 0;
	 ix = width * .5;
      }

      verts[0] = *tmp0;
      verts[1] = *tmp0;
      verts[2] = *tmp1;
      verts[3] = *tmp1;

      verts[0].v.x = tmp0->v.x - ix;
      verts[0].v.y = tmp0->v.y - iy;

      verts[1].v.x = tmp0->v.x + ix;
      verts[1].v.y = tmp0->v.y + iy;

      verts[2].v.x = tmp1->v.x + ix;
      verts[2].v.y = tmp1->v.y + iy;

      verts[3].v.x = tmp1->v.x - ix;
      verts[3].v.y = tmp1->v.y - iy;

      grDrawVertexArrayContiguous( GR_TRIANGLE_FAN, 4, verts, 
				   sizeof(tdfxVertex) );
   }
}

void tdfxDDToggleTriCliprects( GLcontext *ctx );


#endif /* GLX_DIRECT_RENDERING */

#endif /* __TDFX_TRIS_H__ */
