
#if (IND & RADEON_FALLBACK_BIT)
#define POINT(a) rmesa->draw_point( rmesa, a )
#define LINE(a,b) rmesa->draw_line( rmesa, a, b )
#define TRI(a,b,c) rmesa->draw_tri( rmesa, a, b, c )
#define QUAD(a,b,c,d) TRI(a,b,d); TRI(b,c,d)
#else
#define POINT(a) radeon_draw_point( rmesa, a )
#define LINE(a,b) radeon_draw_line( rmesa, a, b )
#define TRI(a,b,c) radeon_draw_triangle( rmesa, a, b, c )
#define QUAD(a,b,c,d) radeon_draw_quad( rmesa, a, b, c, d )
#endif

static void TAG(triangle)( GLcontext *ctx, GLuint e0, GLuint e1, GLuint e2 )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT( ctx )->vb;
   GLubyte *radeonverts = (GLubyte *)rmesa->verts;
   radeonVertex *v[3];
   GLfloat offset;
   GLfloat z[3];
   GLenum mode = GL_FILL;
   GLuint facing;
   const GLubyte *ef = VB->EdgeFlag;

/*     fprintf(stderr, "%s %d %d %d\n", __FUNCTION__, e0, e1, e2 ); */

   v[0] = (radeonVertex *)(radeonverts + (e0 << rmesa->vertex_stride_shift));
   v[1] = (radeonVertex *)(radeonverts + (e1 << rmesa->vertex_stride_shift));
   v[2] = (radeonVertex *)(radeonverts + (e2 << rmesa->vertex_stride_shift));

   if (IND & (RADEON_TWOSIDE_BIT | RADEON_OFFSET_BIT | RADEON_UNFILLED_BIT))
   {
      GLfloat ex = v[0]->v.x - v[2]->v.x;
      GLfloat ey = v[0]->v.y - v[2]->v.y;
      GLfloat fx = v[1]->v.x - v[2]->v.x;
      GLfloat fy = v[1]->v.y - v[2]->v.y;
      GLfloat cc = ex*fy - ey*fx;

      if (IND & (RADEON_TWOSIDE_BIT | RADEON_UNFILLED_BIT))
      {
	 /* Use opposite sign to software rasterizer as y is flipped:
	  */
	 facing = ( cc > 0.0 ) ^ ctx->Polygon._FrontBit;

	 if (IND & RADEON_UNFILLED_BIT) {
	    if (facing) {
	       mode = ctx->Polygon.BackMode;
	       if (ctx->Polygon.CullFlag && 
		   ctx->Polygon.CullFaceMode != GL_FRONT) {
		  return;
	       }
	    } else {
	       mode = ctx->Polygon.FrontMode;
	       if (ctx->Polygon.CullFlag &&
		   ctx->Polygon.CullFaceMode != GL_BACK) {
		  return;
	       }
	    }
	 }

	 if ((IND & RADEON_TWOSIDE_BIT) && facing == 1)
	 {
	    GLubyte (*vbcolor)[4] = VB->ColorPtr[1]->data;
	    ASSERT(VB->ColorPtr[1]->stride == 4*sizeof(GLubyte));

	    RADEON_COLOR( v[0], vbcolor[e0] );
	    RADEON_COLOR( v[1], vbcolor[e1] );
	    RADEON_COLOR( v[2], vbcolor[e2] );

	    if (VB->SecondaryColorPtr[1]) {
	       GLubyte (*vbspec)[4] = VB->SecondaryColorPtr[1]->data;
	       ASSERT(VB->SecondaryColorPtr[1]->stride == 4*sizeof(GLubyte));

	       RADEON_SPEC( v[0], vbspec[e0] );
	       RADEON_SPEC( v[1], vbspec[e1] );
	       RADEON_SPEC( v[2], vbspec[e2] );
	    }
	 }
      }


      if (IND & RADEON_OFFSET_BIT)
      {
	 offset = ctx->Polygon.OffsetUnits * 1.0/0x10000;
	 z[0] = v[0]->v.z;
	 z[1] = v[1]->v.z;
	 z[2] = v[2]->v.z;
	 if (cc * cc > 1e-16) {
	    GLfloat ez	= z[0] - z[2];
	    GLfloat fz	= z[1] - z[2];
	    GLfloat a	= ey*fz - ez*fy;
	    GLfloat b	= ez*fx - ex*fz;
	    GLfloat ic	= 1.0 / cc;
	    GLfloat ac	= a * ic;
	    GLfloat bc	= b * ic;
	    if ( ac < 0.0f ) ac = -ac;
	    if ( bc < 0.0f ) bc = -bc;
	    offset += MAX2( ac, bc ) * ctx->Polygon.OffsetFactor;
	 }
      }
   }

   if (mode == GL_POINT) {
      if ((IND & RADEON_OFFSET_BIT) && ctx->Polygon.OffsetPoint) {
	 v[0]->v.z += offset;
	 v[1]->v.z += offset;
	 v[2]->v.z += offset;
      }
      if (rmesa->reduced_primitive != GL_POINTS)
	 radeonRasterPrimitiveChange( ctx, GL_POINTS );
      if (ef[e0]) POINT( (v[0]) );
      if (ef[e1]) POINT( (v[1]) );
      if (ef[e2]) POINT( (v[2]) );
   } else if (mode == GL_LINE) {
      if ((IND & RADEON_OFFSET_BIT) && ctx->Polygon.OffsetLine) {
	 v[0]->v.z += offset;
	 v[1]->v.z += offset;
	 v[2]->v.z += offset;
      }
      if (rmesa->reduced_primitive != GL_LINES)
	 radeonRasterPrimitiveChange( ctx, GL_LINES );
      if (ef[e0]) LINE( (v[0]), (v[1]) ); 
      if (ef[e1]) LINE( (v[1]), (v[2]) ); 
      if (ef[e2]) LINE( (v[2]), (v[0]) ); 
   } else {
      if ((IND & RADEON_OFFSET_BIT) && ctx->Polygon.OffsetFill) {
	 v[0]->v.z += offset;
	 v[1]->v.z += offset;
	 v[2]->v.z += offset;
      }
      if (IND & RADEON_UNFILLED_BIT)
	 if (rmesa->reduced_primitive != GL_TRIANGLES)
	    radeonRasterPrimitiveChange( ctx, GL_TRIANGLES );
      TRI( (v[0]), (v[1]), (v[2]) ); 
   }

   if (IND & RADEON_OFFSET_BIT)
   {
      v[0]->v.z = z[0];
      v[1]->v.z = z[1];
      v[2]->v.z = z[2];
   }

   if ((IND & RADEON_TWOSIDE_BIT) && facing == 1)
   {
      GLubyte (*vbcolor)[4] = VB->ColorPtr[0]->data;
      ASSERT(VB->ColorPtr[0]->stride == 4*sizeof(GLubyte));

      RADEON_COLOR( v[0], vbcolor[e0] );
      RADEON_COLOR( v[1], vbcolor[e1] );
      RADEON_COLOR( v[2], vbcolor[e2] );
	    
      if (VB->SecondaryColorPtr[0]) {
	 GLubyte (*vbspec)[4] = VB->SecondaryColorPtr[0]->data;
	 ASSERT(VB->SecondaryColorPtr[0]->stride == 4*sizeof(GLubyte));

	 RADEON_SPEC( v[0], vbspec[e0] );
	 RADEON_SPEC( v[1], vbspec[e1] );
	 RADEON_SPEC( v[2], vbspec[e2] );
      }
   }
}

static void TAG(quad)( GLcontext *ctx,
		       GLuint e0, GLuint e1, GLuint e2, GLuint e3 )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT( ctx )->vb;
   GLubyte *radeonverts = (GLubyte *)rmesa->verts;
   radeonVertex *v[4];
   GLfloat offset;
   GLfloat z[4];
   GLenum mode = GL_FILL;
   GLuint facing;
   const GLubyte *ef = VB->EdgeFlag;

   v[0] = (radeonVertex *)(radeonverts + (e0 << rmesa->vertex_stride_shift));
   v[1] = (radeonVertex *)(radeonverts + (e1 << rmesa->vertex_stride_shift));
   v[2] = (radeonVertex *)(radeonverts + (e2 << rmesa->vertex_stride_shift));
   v[3] = (radeonVertex *)(radeonverts + (e3 << rmesa->vertex_stride_shift));

   if (IND & (RADEON_TWOSIDE_BIT | RADEON_OFFSET_BIT | RADEON_UNFILLED_BIT))
   {
      GLfloat ex = v[2]->v.x - v[0]->v.x;
      GLfloat ey = v[2]->v.y - v[0]->v.y;
      GLfloat fx = v[3]->v.x - v[1]->v.x;
      GLfloat fy = v[3]->v.y - v[1]->v.y;
      GLfloat cc = ex*fy - ey*fx;

      if (IND & (RADEON_TWOSIDE_BIT | RADEON_UNFILLED_BIT))
      {
	 facing = ( cc > 0.0 ) ^ ctx->Polygon._FrontBit;

	 if (IND & RADEON_UNFILLED_BIT) {
	    if (facing) {
	       mode = ctx->Polygon.BackMode;
	       if (ctx->Polygon.CullFlag && 
		   ctx->Polygon.CullFaceMode != GL_FRONT) {
		  return;
	       }
	    } else {
	       mode = ctx->Polygon.FrontMode;
	       if (ctx->Polygon.CullFlag &&
		   ctx->Polygon.CullFaceMode != GL_BACK) {
		  return;
	       }
	    }
	 }

	 if ((IND & RADEON_TWOSIDE_BIT) && facing == 1)
	 {
	    GLubyte (*vbcolor)[4] = VB->ColorPtr[1]->data;

	    RADEON_COLOR( v[0], vbcolor[e0] );
	    RADEON_COLOR( v[1], vbcolor[e1] );
	    RADEON_COLOR( v[2], vbcolor[e2] );
	    RADEON_COLOR( v[3], vbcolor[e3] );

	    if (VB->SecondaryColorPtr[facing]) {
	       GLubyte (*vbspec)[4] = VB->SecondaryColorPtr[1]->data;
	       ASSERT(VB->SecondaryColorPtr[1]->stride == 4*sizeof(GLubyte));

	       RADEON_SPEC( v[0], vbspec[e0] );
	       RADEON_SPEC( v[1], vbspec[e1] );
	       RADEON_SPEC( v[2], vbspec[e2] );
	       RADEON_SPEC( v[3], vbspec[e3] );
	    }
	 }
      }


      if (IND & RADEON_OFFSET_BIT)
      {
	 offset = ctx->Polygon.OffsetUnits * 1.0/0x10000;
	 z[0] = v[0]->v.z;
	 z[1] = v[1]->v.z;
	 z[2] = v[2]->v.z;
	 z[3] = v[3]->v.z;
	 if (cc * cc > 1e-16) {
	    GLfloat ez = v[2]->v.z - v[0]->v.z;
	    GLfloat fz = v[3]->v.z - v[1]->v.z;
	    GLfloat a	= ey*fz - ez*fy;
	    GLfloat b	= ez*fx - ex*fz;
	    GLfloat ic	= 1.0 / cc;
	    GLfloat ac	= a * ic;
	    GLfloat bc	= b * ic;
	    if ( ac < 0.0f ) ac = -ac;
	    if ( bc < 0.0f ) bc = -bc;
	    offset += MAX2( ac, bc ) * ctx->Polygon.OffsetFactor;
	 }
      }
   }

   if (mode == GL_POINT) {
      GLuint *tmp = VB->Elts;
      VB->Elts = 0;
      if ((IND & RADEON_OFFSET_BIT) && ctx->Polygon.OffsetPoint) {
	 v[0]->v.z += offset;
	 v[1]->v.z += offset;
	 v[2]->v.z += offset;
	 v[3]->v.z += offset;
      }
      if (rmesa->reduced_primitive != GL_POINTS)
	 radeonRasterPrimitiveChange( ctx, GL_POINTS );
      if (ef[e0]) POINT( (v[0]) );
      if (ef[e1]) POINT( (v[1]) );
      if (ef[e2]) POINT( (v[2]) );
      if (ef[e3]) POINT( (v[3]) );
      VB->Elts = tmp;
   } else if (mode == GL_LINE) {
      if ((IND & RADEON_OFFSET_BIT) && ctx->Polygon.OffsetLine) {
	 v[0]->v.z += offset;
	 v[1]->v.z += offset;
	 v[2]->v.z += offset;
	 v[3]->v.z += offset;
      }
      if (rmesa->reduced_primitive != GL_LINES)
	 radeonRasterPrimitiveChange( ctx, GL_LINES );
      if (ef[e0]) LINE( (v[0]), (v[1]) ); 
      if (ef[e1]) LINE( (v[1]), (v[2]) ); 
      if (ef[e2]) LINE( (v[2]), (v[3]) ); 
      if (ef[e3]) LINE( (v[3]), (v[0]) ); 
   } else {
      if ((IND & RADEON_OFFSET_BIT) && ctx->Polygon.OffsetFill) {
	 v[0]->v.z += offset;
	 v[1]->v.z += offset;
	 v[2]->v.z += offset;
	 v[3]->v.z += offset;
      }
      if (IND & RADEON_UNFILLED_BIT)
	 if (rmesa->reduced_primitive != GL_TRIANGLES)
	    radeonRasterPrimitiveChange( ctx, GL_TRIANGLES );
      QUAD( (v[0]), (v[1]), (v[2]), (v[3]) ); 
   }

   if (IND & RADEON_OFFSET_BIT)
   {
      v[0]->v.z = z[0];
      v[1]->v.z = z[1];
      v[2]->v.z = z[2];
      v[3]->v.z = z[3];
   }   

   if ((IND & RADEON_TWOSIDE_BIT) && facing == 1)
   {
      GLubyte (*vbcolor)[4] = VB->ColorPtr[0]->data;

      RADEON_COLOR( v[0], vbcolor[e0] );
      RADEON_COLOR( v[1], vbcolor[e1] );
      RADEON_COLOR( v[2], vbcolor[e2] );
      RADEON_COLOR( v[3], vbcolor[e3] );

      if (VB->SecondaryColorPtr[facing]) {
	 GLubyte (*vbspec)[4] = VB->SecondaryColorPtr[0]->data;
	 ASSERT(VB->SecondaryColorPtr[0]->stride == 4*sizeof(GLubyte));

	 RADEON_SPEC( v[0], vbspec[e0] );
	 RADEON_SPEC( v[1], vbspec[e1] );
	 RADEON_SPEC( v[2], vbspec[e2] );
	 RADEON_SPEC( v[3], vbspec[e3] );
      }
   }
}


static void TAG(line)( GLcontext *ctx, GLuint v0, GLuint v1 )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLubyte *radeonverts = (GLubyte *)rmesa->verts;
   radeonVertex *v[2];

   v[0] = (radeonVertex *)(radeonverts + (v0 << rmesa->vertex_stride_shift));
   v[1] = (radeonVertex *)(radeonverts + (v1 << rmesa->vertex_stride_shift));

   LINE( v[0], v[1] );
}


static void TAG(points)( GLcontext *ctx, GLuint first, GLuint last )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT( ctx )->vb;
   GLubyte *radeonverts = (GLubyte *)rmesa->verts;
   const GLuint shift = rmesa->vertex_stride_shift;

   int i;

   if (VB->Elts == 0) {
      for ( i = first ; i <= last ; i++ ) {
	 if ( VB->ClipMask[i] == 0 ) {
	    radeonVertex *v = (radeonVertex *)(radeonverts + (i << shift));
	    POINT( v );
	 }
      }
   } else {
      for ( i = first ; i <= last ; i++ ) {
	 GLuint e = VB->Elts[i];
	 if ( VB->ClipMask[e] == 0 ) {
	    radeonVertex *v = (radeonVertex *)(radeonverts + (e << shift));
	    POINT( v );
	 }
      }
   }
}


static void TAG(init)( void )
{
   rast_tab[IND].triangle	 = TAG(triangle);
   rast_tab[IND].quad		 = TAG(quad);
   rast_tab[IND].line    	 = TAG(line);
   rast_tab[IND].points		 = TAG(points);
}

#undef QUAD
#undef TRI
#undef LINE
#undef POINT
#undef IND
#undef TAG
