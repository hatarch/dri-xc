

#if (IND & (RADEON_TEX0_BIT|RADEON_SPEC_BIT|RADEON_FOG_BIT|RADEON_TEX1_BIT))

static void TAG(emit)( GLcontext *ctx,
		       GLuint start, GLuint end,
		       void *dest,
		       GLuint stride )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLfloat (*tc0)[4], (*tc1)[4], *fog;
   GLubyte (*col)[4], (*spec)[4];
   GLuint tc0_stride, tc1_stride, col_stride, spec_stride, fog_stride;
   GLfloat (*clip)[4] = VB->ProjectedClipPtr->data; 
   GLuint clip_stride = VB->ProjectedClipPtr->stride;
   radeonVertex *v = (radeonVertex *)dest;
   int i;

   if (IND & RADEON_TEX1_BIT) {
      if (VB->TexCoordPtr[0] == 0)
	 VB->TexCoordPtr[0] = VB->TexCoordPtr[1];
   }

   if (IND & RADEON_TEX0_BIT) {
      tc0_stride = VB->TexCoordPtr[0]->stride;
      tc0 = VB->TexCoordPtr[0]->data;
   }

   if (IND & RADEON_TEX1_BIT) {
      tc1 = VB->TexCoordPtr[1]->data;
      tc1_stride = VB->TexCoordPtr[1]->stride;
   }
   
   if (IND & RADEON_RGBA_BIT) {
      col = VB->ColorPtr[0]->data;
      col_stride = VB->ColorPtr[0]->stride;
   }

   if (IND & RADEON_SPEC_BIT) {
      spec = VB->SecondaryColorPtr[0]->data;
      spec_stride = VB->SecondaryColorPtr[0]->stride;
   }

   if (IND & RADEON_FOG_BIT) {
      fog = VB->FogCoordPtr->data;
      fog_stride = VB->FogCoordPtr->stride;
   }


   if (VB->importable_data) {
      /* May have nonstandard strides:
       */
      for (i=start; i < end; i++, v = (radeonVertex *)((GLubyte *)v + stride)) {
	 if (IND & RADEON_XYZW_BIT) {
	    v->v.x   = clip[0][0];	
	    v->v.y   = clip[0][1];	
	    v->v.z   = clip[0][2];	
	    v->v.rhw = clip[0][3];	
	    clip =  (GLfloat (*)[4])((GLubyte *)clip +  clip_stride);
	 }
	 if (IND & RADEON_RGBA_BIT) {
	    *(GLuint *)&v->v.color = *(GLuint *)col;
	    STRIDE_4UB(col, col_stride);
	 }
	 if (IND & RADEON_SPEC_BIT) {
	    v->v.specular.red = spec[0][0];
	    v->v.specular.green = spec[0][1];
	    v->v.specular.blue = spec[0][2];
	    STRIDE_4UB(spec, spec_stride);
	 }
	 if (IND & RADEON_FOG_BIT) {
	    v->v.specular.alpha = fog[0] * 255.0;
	    STRIDE_F(fog, fog_stride);
	 }
	 if (IND & RADEON_TEX0_BIT) {
	    v->v.tu0 = tc0[0][0];
	    v->v.tv0 = tc0[0][1];
	    tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 +  tc0_stride);
	 }
	 if (IND & RADEON_TEX1_BIT) {
	    v->v.tu1 = tc1[0][0];
	    v->v.tv1 = tc1[0][1];
	    tc1 =  (GLfloat (*)[4])((GLubyte *)tc1 +  tc1_stride);
	 }
      }
   }
   else {
      for (i=start; i < end; i++, v = (radeonVertex *)((GLubyte *)v + stride)) {
	 if (IND & RADEON_XYZW_BIT) {
	    v->v.x   = clip[i][0];	
	    v->v.y   = clip[i][1];	
	    v->v.z   = clip[i][2];	
	    v->v.rhw = clip[i][3];	
	 }
	 if (IND & RADEON_RGBA_BIT) {
	    *(GLuint *)&v->v.color = *(GLuint *)&col[i];
	 }
	 if (IND & RADEON_SPEC_BIT) {
	    v->v.specular.red   = spec[i][0];
	    v->v.specular.green = spec[i][1];
	    v->v.specular.blue  = spec[i][2];
	 }
	 if (IND & RADEON_FOG_BIT) {
	    v->v.specular.alpha = fog[i] * 255.0;
	 }
	 if (IND & RADEON_TEX0_BIT) {
	    v->v.tu0 = tc0[i][0];
	    v->v.tv0 = tc0[i][1];
	 }
	 if (IND & RADEON_TEX1_BIT) {
	    v->v.tu1 = tc1[i][0];
	    v->v.tv1 = tc1[i][1];
	 }
      }
   }

   /* Hack.  Need a better handling of projective textures.
    */
   if ((IND & RADEON_TEX0_BIT) && VB->TexCoordPtr[0]->size == 4)
   {
      GLfloat *tc = (GLfloat *)((GLubyte *)VB->TexCoordPtr[0]->data + 
				start * tc0_stride);
      v = rmesa->verts + start;
      rmesa->SetupDone &= ~RADEON_XYZW_BIT;
 
      ctx->Driver.RenderInterp = 0;
      ctx->Driver.RenderCopyPV = 0;

      for (i=start; i < end; i++, v++)	
      {
	 float rhw = 1.0 / tc[3];
	 v->v.rhw *= tc[3];
	 v->v.tu0 *= rhw;
	 v->v.tv0 *= rhw;
	 STRIDE_F(tc, tc0_stride);
      }
   }
}

#else 
#if (IND & RADEON_XYZW_BIT)
static void TAG(emit)( GLcontext *ctx, GLuint start, GLuint end,
		       void *dest, GLuint stride )
{
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte (*col)[4] = VB->ColorPtr[0]->data;
   GLuint col_stride = VB->ColorPtr[0]->stride;
   GLfloat (*clip)[4] = VB->ProjectedClipPtr->data; 
   GLuint clip_stride = VB->ProjectedClipPtr->stride;
   GLfloat *v = (GLfloat *)dest;
   int i;

   /* Pack what's left into a 4-dword vertex.  Color is in a different
    * place, and there is no 'w' coordinate.  
    */
   if (VB->importable_data) {
      for (i=start; i < end; i++, v+=4) {
	 v[0] = clip[0][0];	
	 v[1] = clip[0][1];	
	 v[2] = clip[0][2];	
	 clip =  (GLfloat (*)[4])((GLubyte *)clip +  clip_stride);
	 *(GLuint *)&v[3] = *(GLuint *)col;
	 STRIDE_4UB( col, col_stride );
      }
   }
   else {
      for (i=start; i < end; i++, v+=4) {
	 v[0] = clip[i][0];	
	 v[1] = clip[i][1];	
	 v[2] = clip[i][2];	
	 *(GLuint *)&v[3] = *(GLuint *)&col[i];
      }
   }
}
#else
static void TAG(emit)( GLcontext *ctx, GLuint start, GLuint end,
		       void *dest, GLuint stride )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte (*col)[4] = VB->ColorPtr[0]->data;
   GLuint col_stride = VB->ColorPtr[0]->stride;
   GLfloat *v = (GLfloat *)dest;
   int i;

   ASSERT(IND == RADEON_RGBA_BIT);

   if (start)
      STRIDE_4UB(col, col_stride * start);

   /* Need to figure out where color is:
    */
   if (rmesa->SetupIndex == 0)
      v += 3;			/* color in v[3] */
   else
      v += 4;			/* color in v[4] */

   for (i=start; i < end; i++, v+=4) {
      *(GLuint *)v = *(GLuint *)col;
      STRIDE_4UB( col, col_stride );
   }
}
#endif
#endif

#if (IND & RADEON_XYZW_BIT) && (IND & RADEON_RGBA_BIT)
static void TAG(interp)( GLcontext *ctx,
			 GLfloat t, 
			 GLuint edst, GLuint eout, GLuint ein,
			 GLboolean force_boundary )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte *radeonverts = (GLubyte *)rmesa->verts;
   GLuint shift = rmesa->vertex_stride_shift;
   const GLfloat *dstclip = VB->ClipPtr->data[edst];
   GLfloat oow = 1.0 / dstclip[3];

   radeonVertex *dst = (radeonVertex *)(radeonverts + (edst << shift));
   radeonVertex *in  = (radeonVertex *)(radeonverts + (eout << shift));
   radeonVertex *out = (radeonVertex *)(radeonverts + (ein << shift));

   dst->v.x   = dstclip[0] * oow;	
   dst->v.y   = dstclip[1] * oow;	
   dst->v.z   = dstclip[2] * oow;	

   if (IND & (RADEON_TEX1_BIT|RADEON_TEX0_BIT|RADEON_SPEC_BIT|RADEON_FOG_BIT)) {
      dst->v.rhw = oow;	
   
      INTERP_UB( t, dst->ub4[4][0], out->ub4[4][0], in->ub4[4][0] );
      INTERP_UB( t, dst->ub4[4][1], out->ub4[4][1], in->ub4[4][1] );
      INTERP_UB( t, dst->ub4[4][2], out->ub4[4][2], in->ub4[4][2] );
      INTERP_UB( t, dst->ub4[4][3], out->ub4[4][3], in->ub4[4][3] );

      if (IND & RADEON_SPEC_BIT) {
	 INTERP_UB( t, dst->ub4[5][0], out->ub4[5][0], in->ub4[5][0] );
	 INTERP_UB( t, dst->ub4[5][1], out->ub4[5][1], in->ub4[5][1] );
	 INTERP_UB( t, dst->ub4[5][2], out->ub4[5][2], in->ub4[5][2] );
      }
      if (IND & RADEON_FOG_BIT) {
	 INTERP_UB( t, dst->ub4[5][3], out->ub4[5][3], in->ub4[5][3] );
      }
      if (IND & RADEON_TEX0_BIT) {
	 INTERP_F( t, dst->v.tu0, out->v.tu0, in->v.tu0 );
	 INTERP_F( t, dst->v.tv0, out->v.tv0, in->v.tv0 );
      }
      if (IND & RADEON_TEX1_BIT) {
	 INTERP_F( t, dst->v.tu1, out->v.tu1, in->v.tu1 );
	 INTERP_F( t, dst->v.tv1, out->v.tv1, in->v.tv1 );
      }
   } else {
      /* 4-dword vertex.  Color is in v[3] and there is no oow coordinate.
       */
      INTERP_UB( t, dst->ub4[3][0], out->ub4[3][0], in->ub4[3][0] );
      INTERP_UB( t, dst->ub4[3][1], out->ub4[3][1], in->ub4[3][1] );
      INTERP_UB( t, dst->ub4[3][2], out->ub4[3][2], in->ub4[3][2] );
      INTERP_UB( t, dst->ub4[3][3], out->ub4[3][3], in->ub4[3][3] );
   }
}
#endif


static void TAG(init)( void )
{
   setup_tab[IND].emit = TAG(emit);
   
#if ((IND & RADEON_XYZW_BIT) && (IND & RADEON_RGBA_BIT))
   setup_tab[IND].interp = TAG(interp);
   
   if (IND & RADEON_SPEC_BIT)
      setup_tab[IND].copy_pv = copy_pv_rgba4_spec5;
   else if (IND & (RADEON_TEX1_BIT|RADEON_TEX0_BIT|RADEON_FOG_BIT))
      setup_tab[IND].copy_pv = copy_pv_rgba4;
   else
      setup_tab[IND].copy_pv = copy_pv_rgba3;

   setup_tab[IND].vc_format = RADEON_TINY_VERTEX_FORMAT;
   setup_tab[IND].vertsize = 4;
   setup_tab[IND].vertex_stride_shift = 4; 
   
   if (IND & RADEON_SPEC_BIT) {
      setup_tab[IND].vc_format = RADEON_NOTEX_VERTEX_FORMAT;
      setup_tab[IND].vertsize = 6;
      setup_tab[IND].vertex_stride_shift = 5; 
   }
   if (IND & RADEON_FOG_BIT) {
      setup_tab[IND].vc_format = RADEON_NOTEX_VERTEX_FORMAT;
      setup_tab[IND].vertsize = 6;
      setup_tab[IND].vertex_stride_shift = 5;
   }
   if (IND & RADEON_TEX1_BIT) {
      setup_tab[IND].vc_format = RADEON_TEX1_VERTEX_FORMAT;
      setup_tab[IND].vertsize = 10;
      setup_tab[IND].vertex_stride_shift = 6; 
   } 
   else if (IND & RADEON_TEX0_BIT) {
      setup_tab[IND].vc_format = RADEON_TEX0_VERTEX_FORMAT;
      setup_tab[IND].vertsize = 8;
      setup_tab[IND].vertex_stride_shift = 5; 
   }
#endif
}


#undef IND
#undef TAG
