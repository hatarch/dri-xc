
#if (IND & (RADEON_TEX0_BIT|RADEON_SPEC_BIT|RADEON_FOG_BIT|RADEON_TEX1_BIT))

static void TAG(emit)( GLcontext *ctx,
		       GLuint start, GLuint end,
		       void *dest,
		       GLuint stride )
{
/*     radeonContextPtr rmesa = RADEON_CONTEXT( ctx ); */
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLfloat (*tc0)[4], (*tc1)[4], *fog;
   GLubyte (*col)[4], (*spec)[4];
   GLuint tc0_stride, tc1_stride, col_stride, spec_stride, fog_stride;
   GLuint tc0_size, tc1_size;
   GLfloat (*clip)[4] = VB->ProjectedClipPtr->data; 
   GLuint clip_stride = VB->ProjectedClipPtr->stride;
   radeonVertex *v = (radeonVertex *)dest;
   int i;

/*     fprintf(stderr, "%s\n", __FUNCTION__); */

   if (IND & RADEON_TEX0_BIT) {
      tc0_stride = VB->TexCoordPtr[0]->stride;
      tc0 = VB->TexCoordPtr[0]->data;
      if (IND & RADEON_PTEX_BIT)
	 tc0_size = VB->TexCoordPtr[0]->size;
   }

   if (IND & RADEON_TEX1_BIT) {
      tc1 = VB->TexCoordPtr[1]->data;
      tc1_stride = VB->TexCoordPtr[1]->stride;
      if (IND & RADEON_PTEX_BIT)
	 tc1_size = VB->TexCoordPtr[1]->size;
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
      if (start) {
	 clip =  (GLfloat (*)[4])((GLubyte *)clip + start * clip_stride);
	 if (IND & RADEON_TEX0_BIT)
	    tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 + start * tc0_stride);
	 if (IND & RADEON_TEX1_BIT) 
	    tc1 =  (GLfloat (*)[4])((GLubyte *)tc1 + start * tc1_stride);
	 if (IND & RADEON_RGBA_BIT) 
	    STRIDE_4UB(col, start * col_stride);
	 if (IND & RADEON_SPEC_BIT) 
	    STRIDE_4UB(spec, start * spec_stride);
	 if (IND & RADEON_FOG_BIT) 
	    STRIDE_F(fog, start * fog_stride);
      }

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
	    if (IND & RADEON_PTEX_BIT) {
	       v->pv.tu0 = tc0[0][0];
	       v->pv.tv0 = tc0[0][1];
	       v->pv.tq0 = 1.0;
	       if (tc0_size == 4) 
		  v->pv.tq0 = tc0[0][3];
	    } 
	    else {
	       v->v.tu0 = tc0[0][0];
	       v->v.tv0 = tc0[0][1];
	    } 
	    tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 +  tc0_stride);
	 }
	 if (IND & RADEON_TEX1_BIT) {
	    if (IND & RADEON_PTEX_BIT) {
	       v->pv.tu1 = tc1[0][0];
	       v->pv.tv1 = tc1[0][1];
	       v->pv.tq1 = 1.0;
	       if (tc1_size == 4) 
		  v->pv.tq1 = tc1[0][3];
	    } 
	    else if (IND & RADEON_RGBA_BIT) {
	       v->v.tu1 = tc1[0][0];
	       v->v.tv1 = tc1[0][1];
	    }
	    tc1 =  (GLfloat (*)[4])((GLubyte *)tc1 +  tc1_stride);
	 } 
	 else if (IND & RADEON_PTEX_BIT) {
	    v->pv.tq1 = 0.0;	/* must be valid float to avoid culling? */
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
	    if (IND & RADEON_PTEX_BIT) {
	       v->pv.tu0 = tc0[i][0];
	       v->pv.tv0 = tc0[i][1];
	       v->pv.tq0 = 1.0;
	       if (tc0_size == 4) 
		  v->pv.tq0 = tc0[i][3];
	    } 
	    else {
	       v->v.tu0 = tc0[i][0];
	       v->v.tv0 = tc0[i][1];
	    }
	 }
	 if (IND & RADEON_TEX1_BIT) {
	    if (IND & RADEON_PTEX_BIT) {
	       v->pv.tu1 = tc1[i][0];
	       v->pv.tv1 = tc1[i][1];
	       v->pv.tq1 = 1.0;
	       if (tc1_size == 4) 
		  v->pv.tq1 = tc1[i][3];
	    } 
	    else {
	       v->v.tu1 = tc1[i][0];
	       v->v.tv1 = tc1[i][1];
	    }
	 }
	 else if (IND & RADEON_PTEX_BIT) {
	    v->pv.tq1 = 0.0;	/* must be valid float to avoid culling? */
	 }
      }
   }
}
#else 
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

   ASSERT(rmesa->SetupIndex == (RADEON_XYZW_BIT|RADEON_RGBA_BIT));
   ASSERT(stride == 4);

   /* Pack what's left into a 4-dword vertex.  Color is in a different
    * place, and there is no 'w' coordinate.  
    */
   if (VB->importable_data) {
      if (start) {
	 clip =  (GLfloat (*)[4])((GLubyte *)clip + start * clip_stride);
	 STRIDE_4UB(col, start * col_stride);
      }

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
#endif

#if (IND & RADEON_XYZW_BIT) && (IND & RADEON_RGBA_BIT)

static GLboolean TAG(check_tex_sizes)( GLcontext *ctx )
{
   if (IND & RADEON_PTEX_BIT)
      return GL_TRUE;
   
   if (IND & RADEON_TEX0_BIT) {
      struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;

      if (IND & RADEON_TEX1_BIT) {
	 if (VB->TexCoordPtr[0] == 0)
	    VB->TexCoordPtr[0] = VB->TexCoordPtr[1];
	 
	 if (VB->TexCoordPtr[1]->size == 4)
	    return GL_FALSE;
      }

      if (VB->TexCoordPtr[0]->size == 4)
	 return GL_FALSE;
   }

   return GL_TRUE;
}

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

/*     fprintf(stderr, "%s\n", __FUNCTION__); */
   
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
	 if (IND & RADEON_PTEX_BIT) 
	    INTERP_F( t, dst->pv.tq0, out->pv.tq0, in->pv.tq0 );
      }
      if (IND & RADEON_TEX1_BIT) {
	 if (IND & RADEON_PTEX_BIT) {
	    INTERP_F( t, dst->pv.tu1, out->pv.tu1, in->pv.tu1 );
	    INTERP_F( t, dst->pv.tv1, out->pv.tv1, in->pv.tv1 );
	    INTERP_F( t, dst->pv.tq1, out->pv.tq1, in->pv.tq1 );
	 } else {
	    INTERP_F( t, dst->v.tu1, out->v.tu1, in->v.tu1 );
	    INTERP_F( t, dst->v.tv1, out->v.tv1, in->v.tv1 );
	 }
      }
      else if (IND & RADEON_PTEX_BIT) {
	 dst->pv.tq0 = 0.0;	/* must be a valid float */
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
   setup_tab[IND].check_tex_sizes = TAG(check_tex_sizes);
   setup_tab[IND].interp = TAG(interp);
   
   if (IND & RADEON_SPEC_BIT)
      setup_tab[IND].copy_pv = copy_pv_rgba4_spec5;
   else if (IND & (RADEON_TEX1_BIT|RADEON_TEX0_BIT|RADEON_FOG_BIT))
      setup_tab[IND].copy_pv = copy_pv_rgba4;
   else
      setup_tab[IND].copy_pv = copy_pv_rgba3;
#endif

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
      if (IND & RADEON_PTEX_BIT) {
	 setup_tab[IND].vc_format = RADEON_PROJ_TEX_VERTEX_FORMAT;
	 setup_tab[IND].vertsize = 12;
	 setup_tab[IND].vertex_stride_shift = 6; 
      }
      else {
	 setup_tab[IND].vc_format = RADEON_TEX1_VERTEX_FORMAT;
	 setup_tab[IND].vertsize = 10;
	 setup_tab[IND].vertex_stride_shift = 6; 
      }
   } 
   else if (IND & RADEON_TEX0_BIT) {
      if (IND & RADEON_PTEX_BIT) {
	 setup_tab[IND].vc_format = RADEON_PROJ_TEX_VERTEX_FORMAT;
	 setup_tab[IND].vertsize = 12;
	 setup_tab[IND].vertex_stride_shift = 6; 
      } else {
	 setup_tab[IND].vc_format = RADEON_TEX0_VERTEX_FORMAT;
	 setup_tab[IND].vertsize = 8;
	 setup_tab[IND].vertex_stride_shift = 5; 
      }
   }
}


#undef IND
#undef TAG
