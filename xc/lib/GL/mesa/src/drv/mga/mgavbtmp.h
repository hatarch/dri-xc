
static void TAG(emit)( GLcontext *ctx,
		       GLuint start, GLuint end,
		       void *dest,
		       GLuint stride )
{
   mgaContextPtr mmesa = MGA_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLfloat (*tc0)[4], (*tc1)[4], *fog;
   GLubyte (*col)[4], (*spec)[4];
   GLuint t0 = mmesa->tmu_source[0];
   GLuint tc0_stride, tc1_stride, col_stride, spec_stride, fog_stride;
   GLuint tc0_size;
   GLfloat (*proj)[4] = VB->ProjectedClipPtr->data; 
   GLuint proj_stride = VB->ProjectedClipPtr->stride;
   GLfloat *s = mmesa->hw_viewport;
   mgaVertex *v = (mgaVertex *)dest;
   const GLubyte *mask = VB->ClipMask;
   int i;

   if (IND & MGA_TEX0_BIT) {
      tc0_stride = VB->TexCoordPtr[t0]->stride;
      tc0 = VB->TexCoordPtr[t0]->data;
      if (IND & MGA_PTEX_BIT)
	 tc0_size = VB->TexCoordPtr[t0]->size;
   }

   if (IND & MGA_TEX1_BIT) {
      tc1 = VB->TexCoordPtr[1]->data;
      tc1_stride = VB->TexCoordPtr[1]->stride;
   }
   
   if (IND & MGA_RGBA_BIT) {
      col = VB->ColorPtr[0]->data;
      col_stride = VB->ColorPtr[0]->stride;
   }

   if (IND & MGA_SPEC_BIT) {
      spec = VB->SecondaryColorPtr[0]->data;
      spec_stride = VB->SecondaryColorPtr[0]->stride;
   }

   if (IND & MGA_FOG_BIT) {
      fog = VB->FogCoordPtr->data;
      fog_stride = VB->FogCoordPtr->stride;
   }

   if (VB->importable_data) {
      if (start) {
	 proj =  (GLfloat (*)[4])((GLubyte *)proj + start * proj_stride);
	 if (IND & MGA_TEX0_BIT)
	    tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 + start * tc0_stride);
	 if (IND & MGA_TEX1_BIT) 
	    tc1 =  (GLfloat (*)[4])((GLubyte *)tc1 + start * tc1_stride);
	 if (IND & MGA_RGBA_BIT) 
	    STRIDE_4UB(col, start * col_stride);
	 if (IND & MGA_SPEC_BIT) 
	    STRIDE_4UB(spec, start * spec_stride);
	 if (IND & MGA_FOG_BIT) 
	    STRIDE_F(fog, start * fog_stride);
      }

      for (i=start; i < end; i++, v = (mgaVertex *)((GLubyte *)v + stride)) {
	 if (IND & MGA_XYZW_BIT) {
	    if (mask[i] == 0) {
	       v->v.x   = s[0]  * proj[0][0] + s[12];	
	       v->v.y   = s[5]  * proj[0][1] + s[13];	
	       v->v.z   = s[10] * proj[0][2] + s[14];	
	       v->v.oow = proj[0][3];	
	    }
	    proj =  (GLfloat (*)[4])((GLubyte *)proj +  proj_stride);
	 }
	 if (IND & MGA_RGBA_BIT) {
	    v->v.color.blue  = col[0][2];
	    v->v.color.green = col[0][1];
	    v->v.color.red   = col[0][0];
	    v->v.color.alpha = col[0][3];
	    STRIDE_4UB(col, col_stride);
	 }
	 if (IND & MGA_SPEC_BIT) {
	    v->v.specular.red = spec[0][0];
	    v->v.specular.green = spec[0][1];
	    v->v.specular.blue = spec[0][2];
	    STRIDE_4UB(spec, spec_stride);
	 }
	 if (IND & MGA_FOG_BIT) {
	    v->v.specular.alpha = fog[0] * 255.0;
	    STRIDE_F(fog, fog_stride);
	 }
	 if (IND & MGA_TEX0_BIT) {
	    if ((IND & MGA_PTEX_BIT) && tc0_size == 4) {
	       float rhw = 1.0 / tc0[0][3];
	       v->v.oow *= tc0[0][3];
	       v->v.tu0 = tc0[0][0] * rhw;
	       v->v.tv0 = tc0[0][1] * rhw;
	    } 
	    else {
	       *(GLuint *)&v->v.tu0 = *(GLuint *)&tc0[0][0];
	       *(GLuint *)&v->v.tv0 = *(GLuint *)&tc0[0][1];
	    } 
	    tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 +  tc0_stride);
	 }
	 if (IND & MGA_TEX1_BIT) {
	    *(GLuint *)&v->v.tu1 = *(GLuint *)&tc1[0][0];
	    *(GLuint *)&v->v.tv1 = *(GLuint *)&tc1[0][1];
	    tc1 =  (GLfloat (*)[4])((GLubyte *)tc1 +  tc1_stride);
	 }
      }
   }
   else {
      for (i=start; i < end; i++, v = (mgaVertex *)((GLubyte *)v + stride)) {
	 if (IND & MGA_XYZW_BIT) {
	    if (VB->ClipMask[i] == 0) {
	       v->v.x   = s[0]  * proj[i][0] + s[12];	
	       v->v.y   = s[5]  * proj[i][1] + s[13];	
	       v->v.z   = s[10] * proj[i][2] + s[14];	
	       v->v.oow = proj[i][3];	
	    }
	 }

	 if (IND & MGA_RGBA_BIT) {
	    v->v.color.blue  = col[i][2];
	    v->v.color.green = col[i][1];
	    v->v.color.red   = col[i][0];
	    v->v.color.alpha = col[i][3];
	 }
	 if (IND & MGA_SPEC_BIT) {
	    v->v.specular.red   = spec[i][0];
	    v->v.specular.green = spec[i][1];
	    v->v.specular.blue  = spec[i][2];
	 }
	 if (IND & MGA_FOG_BIT) {
	    v->v.specular.alpha = fog[i] * 255.0;
	 }
	 if (IND & MGA_TEX0_BIT) {
	    if ((IND & MGA_PTEX_BIT) && tc0_size == 4) {
	       float rhw = 1.0 / tc0[i][3];
	       v->v.oow *= tc0[i][3];
	       v->v.tu0 = tc0[i][0] * rhw;
	       v->v.tv0 = tc0[i][1] * rhw;
	    } 
	    else {
	       *(GLuint *)&v->v.tu0 = *(GLuint *)&tc0[i][0];
	       *(GLuint *)&v->v.tv0 = *(GLuint *)&tc0[i][1];
	    } 
	 }
	 if (IND & MGA_TEX1_BIT) {
	    *(GLuint *)&v->v.tu1 = *(GLuint *)&tc1[i][0];
	    *(GLuint *)&v->v.tv1 = *(GLuint *)&tc1[i][1];
	 }
      }
   }

   /* Disable use of repair functions
    */
   if (IND & MGA_PTEX_BIT) {
      mmesa->setupnewinputs |= VERT_CLIP;
   }
}


#if (IND & MGA_XYZW_BIT) && (IND & MGA_RGBA_BIT)

/* Can only do ptex for unit 0, and only in single-texture modes.  If
 * unit 1 is enabled and either unit has size 4, fallback until next
 * _NEW_TEXTURE statechange.  
 */
static GLboolean TAG(check_tex_sizes)( GLcontext *ctx )
{
   if (IND & MGA_PTEX_BIT) {
      return GL_TRUE;
   }
   
   if (IND & MGA_TEX0_BIT) {
      mgaContextPtr mmesa = MGA_CONTEXT(ctx);
      GLuint t0 = mmesa->tmu_source[0];
      
      struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
      if (IND & MGA_TEX1_BIT) {
	 if (VB->TexCoordPtr[1]->size == 4) {
	    FALLBACK( MGA_CONTEXT(ctx), MGA_FALLBACK_TEXTURE, GL_TRUE );
	    return GL_FALSE;
	 }
/*  	 if (VB->TexCoordPtr[0] == 0) */
/*  	    VB->TexCoordPtr[0] = VB->TexCoordPtr[1]; */
      }
      if (VB->TexCoordPtr[t0]->size == 4) {
	 if (IND & MGA_TEX1_BIT) 
	    FALLBACK( MGA_CONTEXT(ctx), MGA_FALLBACK_TEXTURE, GL_TRUE );
	 return GL_FALSE;
      }
   }

   return GL_TRUE;
}

#if !(IND & MGA_PTEX_BIT)
static void TAG(interp)( GLcontext *ctx,
			 GLfloat t, 
			 GLuint edst, GLuint eout, GLuint ein,
			 GLboolean force_boundary )
{
   mgaContextPtr mmesa = MGA_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte *mgaverts = (GLubyte *)mmesa->verts;
   GLuint shift = mmesa->vertex_stride_shift;
   const GLfloat *dstclip = VB->ClipPtr->data[edst];
   GLfloat *s = mmesa->hw_viewport;
   GLfloat oow = 1.0 / dstclip[3];

   mgaVertex *dst = (mgaVertex *)(mgaverts + (edst << shift));
   mgaVertex *in  = (mgaVertex *)(mgaverts + (eout << shift));
   mgaVertex *out = (mgaVertex *)(mgaverts + (ein << shift));

   dst->f[0]   = s[0]  * oow * dstclip[0] + s[12];	
   dst->f[1]   = s[5]  * oow * dstclip[1] + s[13];	
   dst->f[2]   = s[10] * oow * dstclip[2] + s[14];	
   dst->f[3] = oow;	

   if (IND & MGA_RGBA_BIT) {
      INTERP_UB( t, dst->ub4[4][0], out->ub4[4][0], in->ub4[4][0] );
      INTERP_UB( t, dst->ub4[4][1], out->ub4[4][1], in->ub4[4][1] );
      INTERP_UB( t, dst->ub4[4][2], out->ub4[4][2], in->ub4[4][2] );
      INTERP_UB( t, dst->ub4[4][3], out->ub4[4][3], in->ub4[4][3] );
   }

   if (IND & MGA_SPEC_BIT) {
      INTERP_UB( t, dst->ub4[5][0], out->ub4[5][0], in->ub4[5][0] );
      INTERP_UB( t, dst->ub4[5][1], out->ub4[5][1], in->ub4[5][1] );
      INTERP_UB( t, dst->ub4[5][2], out->ub4[5][2], in->ub4[5][2] );
   }

   if (IND & MGA_FOG_BIT) {
      INTERP_UB( t, dst->ub4[5][3], out->ub4[5][3], in->ub4[5][3] );
   }

   if (IND & MGA_TEX0_BIT) {
      INTERP_F( t, dst->v.tu0, out->v.tu0, in->v.tu0 );
      INTERP_F( t, dst->v.tv0, out->v.tv0, in->v.tv0 );
   }

   if (IND & MGA_TEX1_BIT) {
      INTERP_F( t, dst->v.tu1, out->v.tu1, in->v.tu1 );
      INTERP_F( t, dst->v.tv1, out->v.tv1, in->v.tv1 );
   }
}
#endif
#endif


static void TAG(init)( void )
{
   setup_tab[IND].emit = TAG(emit);
   
#if ((IND & MGA_XYZW_BIT) && (IND & MGA_RGBA_BIT))
   setup_tab[IND].check_tex_sizes = TAG(check_tex_sizes);

#if (IND & MGA_PTEX_BIT) 
   setup_tab[IND].interp = _swsetup_RenderInterp;
   setup_tab[IND].copy_pv = _swsetup_RenderCopyPV;
#else
   setup_tab[IND].interp = TAG(interp);
   if (IND & MGA_SPEC_BIT)
      setup_tab[IND].copy_pv = copy_pv_rgba4_spec5;
   else
      setup_tab[IND].copy_pv = copy_pv_rgba4;
#endif

   setup_tab[IND].vc_format = MGA_VFMT_T0;
   setup_tab[IND].vertsize = 8;
   setup_tab[IND].vertex_stride_shift = 5; 
   
   if (IND & MGA_TEX1_BIT) {
      setup_tab[IND].vc_format = MGA_VFMT_T0T1;
      setup_tab[IND].vertsize = 10;
      setup_tab[IND].vertex_stride_shift = 6; 
   } 
   else if (IND & MGA_TEX0_BIT) {
      setup_tab[IND].vc_format = MGA_VFMT_T0;
      setup_tab[IND].vertsize = 8;
      setup_tab[IND].vertex_stride_shift = 5; 
   }
#endif
}

#undef IND
#undef TAG
