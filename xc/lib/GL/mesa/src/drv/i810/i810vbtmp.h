
#if (IND & (I810_TEX0_BIT|I810_SPEC_BIT|I810_FOG_BIT|I810_TEX1_BIT))

static void TAG(emit)( GLcontext *ctx,
		       GLuint start, GLuint end,
		       void *dest,
		       GLuint stride )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLfloat (*tc0)[4], (*tc1)[4], *fog;
   GLubyte (*col)[4], (*spec)[4];
   GLuint tc0_stride, tc1_stride, col_stride, spec_stride, fog_stride;
   GLuint tc0_size;
   GLfloat (*proj)[4] = VB->ProjectedClipPtr->data; 
   GLuint proj_stride = VB->ProjectedClipPtr->stride;
   GLfloat *s = imesa->ViewportMatrix.m;
   i810Vertex *v = (i810Vertex *)dest;
   const GLubyte *mask = VB->ClipMask;
   int i;

   if (IND & I810_TEX0_BIT) {
      tc0_stride = VB->TexCoordPtr[0]->stride;
      tc0 = VB->TexCoordPtr[0]->data;
      if (IND & I810_PTEX_BIT)
	 tc0_size = VB->TexCoordPtr[0]->size;
   }

   if (IND & I810_TEX1_BIT) {
      tc1 = VB->TexCoordPtr[1]->data;
      tc1_stride = VB->TexCoordPtr[1]->stride;
   }
   
   if (IND & I810_RGBA_BIT) {
      col = VB->ColorPtr[0]->data;
      col_stride = VB->ColorPtr[0]->stride;
   }

   if (IND & I810_SPEC_BIT) {
      spec = VB->SecondaryColorPtr[0]->data;
      spec_stride = VB->SecondaryColorPtr[0]->stride;
   }

   if (IND & I810_FOG_BIT) {
      fog = VB->FogCoordPtr->data;
      fog_stride = VB->FogCoordPtr->stride;
   }

   if (VB->importable_data) {
      if (start) {
	 proj =  (GLfloat (*)[4])((GLubyte *)proj + start * proj_stride);
	 if (IND & I810_TEX0_BIT)
	    tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 + start * tc0_stride);
	 if (IND & I810_TEX1_BIT) 
	    tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 + start * tc0_stride);
	 if (IND & I810_RGBA_BIT) 
	    STRIDE_4UB(col, start * col_stride);
	 if (IND & I810_SPEC_BIT) 
	    STRIDE_4UB(spec, start * spec_stride);
	 if (IND & I810_FOG_BIT) 
	    STRIDE_F(fog, start * fog_stride);
      }

      for (i=start; i < end; i++, v = (i810Vertex *)((GLubyte *)v + stride)) {
	 if (IND & I810_WIN_BIT) {
	    if (mask[i] == 0) {
	       v->v.x   = s[0]  * proj[0][0] + s[12];	
	       v->v.y   = s[5]  * proj[0][1] + s[13];	
	       v->v.z   = s[10] * proj[0][2] + s[14];	
	       v->v.oow = proj[0][3];	
	    }
	    proj =  (GLfloat (*)[4])((GLubyte *)proj +  proj_stride);
	 }
	 if (IND & I810_RGBA_BIT) {
	    v->v.color.blue  = col[0][2];
	    v->v.color.green = col[0][1];
	    v->v.color.red   = col[0][0];
	    v->v.color.alpha = col[0][3];
	    STRIDE_4UB(col, col_stride);
	 }
	 if (IND & I810_SPEC_BIT) {
	    v->v.specular.red = spec[0][0];
	    v->v.specular.green = spec[0][1];
	    v->v.specular.blue = spec[0][2];
	    STRIDE_4UB(spec, spec_stride);
	 }
	 if (IND & I810_FOG_BIT) {
	    v->v.specular.alpha = fog[0] * 255.0;
	    STRIDE_F(fog, fog_stride);
	 }
	 if (IND & I810_TEX0_BIT) {
	    if ((IND & I810_PTEX_BIT) && tc0_size == 4) {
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
	 if (IND & I810_TEX1_BIT) {
	    *(GLuint *)&v->v.tu1 = *(GLuint *)&tc1[0][0];
	    *(GLuint *)&v->v.tv1 = *(GLuint *)&tc1[0][1];
	    tc1 =  (GLfloat (*)[4])((GLubyte *)tc1 +  tc1_stride);
	 }
      }
   }
   else {
      for (i=start; i < end; i++, v = (i810Vertex *)((GLubyte *)v + stride)) {
	 if (IND & I810_WIN_BIT) {
	    if (VB->ClipMask[i] == 0) {
	       v->v.x   = s[0]  * proj[i][0] + s[12];	
	       v->v.y   = s[5]  * proj[i][1] + s[13];	
	       v->v.z   = s[10] * proj[i][2] + s[14];	
	       v->v.oow = proj[i][3];	
	    }
	 }

	 if (IND & I810_RGBA_BIT) {
	    v->v.color.blue  = col[i][2];
	    v->v.color.green = col[i][1];
	    v->v.color.red   = col[i][0];
	    v->v.color.alpha = col[i][3];
	 }
	 if (IND & I810_SPEC_BIT) {
	    v->v.specular.red   = spec[i][0];
	    v->v.specular.green = spec[i][1];
	    v->v.specular.blue  = spec[i][2];
	 }
	 if (IND & I810_FOG_BIT) {
	    v->v.specular.alpha = fog[i] * 255.0;
	 }
	 if (IND & I810_TEX0_BIT) {
	    if ((IND & I810_PTEX_BIT) && tc0_size == 4) {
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
	 if (IND & I810_TEX1_BIT) {
	    *(GLuint *)&v->v.tu1 = *(GLuint *)&tc1[i][0];
	    *(GLuint *)&v->v.tv1 = *(GLuint *)&tc1[i][1];
	 }
      }
   }

   /* Disable use of repair functions
    */
   if (IND & I810_PTEX_BIT) {
      imesa->SetupNewInputs |= VERT_CLIP;
   }
}

#else 
#if (IND & I810_WIN_BIT)
static void TAG(emit)( GLcontext *ctx, GLuint start, GLuint end,
		       void *dest, GLuint stride )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte (*col)[4] = VB->ColorPtr[0]->data;
   GLuint col_stride = VB->ColorPtr[0]->stride;
   GLfloat (*proj)[4] = VB->ProjectedClipPtr->data; 
   GLuint proj_stride = VB->ProjectedClipPtr->stride;
   GLfloat *s = imesa->ViewportMatrix.m;
   GLfloat *v = (GLfloat *)dest;
   int i;

   if (VB->importable_data) {
      if (start) {
	 proj = (GLfloat (*)[4])((GLubyte *)proj +  proj_stride * start);
	 STRIDE_4UB(col, col_stride * start);
      }
      
      for (i=start; i < end; i++, v+=4) {
	 if (VB->ClipMask[i] == 0) {
	    v[0]   = s[0]  * proj[0][0] + s[12];	
	    v[1]   = s[5]  * proj[0][1] + s[13];	
	    v[2]   = s[10] * proj[0][2] + s[14];	
	 }
	 proj =  (GLfloat (*)[4])((GLubyte *)proj +  proj_stride);
	 {
	    GLubyte *b = (GLubyte *)&v[3];
	    b[0] = col[0][2];
	    b[1] = col[0][1];
	    b[2] = col[0][0];
	    b[3] = col[0][3];
	    STRIDE_4UB(col, col_stride);
	 }
      }
   }
   else {
      for (i=start; i < end; i++, v+=4) {
	 if (VB->ClipMask[i] == 0) {
	    v[0]   = s[0]  * proj[i][0] + s[12];	
	    v[1]   = s[5]  * proj[i][1] + s[13];	
	    v[2]   = s[10] * proj[i][2] + s[14];	
	 }
	 {
	    GLubyte *b = (GLubyte *)&v[3];
	    b[0] = col[i][2];
	    b[1] = col[i][1];
	    b[2] = col[i][0];
	    b[3] = col[i][3];
	 }
      }
   }
}
#else
static void TAG(emit)( GLcontext *ctx, GLuint start, GLuint end,
		       void *dest, GLuint stride )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte (*col)[4] = VB->ColorPtr[0]->data;
   GLuint col_stride = VB->ColorPtr[0]->stride;
   GLfloat *v = (GLfloat *)dest;
   int i;

   ASSERT(IND == I810_RGBA_BIT);

   if (start)
      STRIDE_4UB(col, col_stride * start);

   /* Need to figure out where color is:
    */
   if (imesa->setupindex == 0)
      v += 3;			/* color in v[3] */
   else
      v += 4;			/* color in v[4] */

   for (i=start; i < end; i++, STRIDE_F(v, stride)) {
      *(GLuint *)v = *(GLuint *)col;
      STRIDE_4UB( col, col_stride );
   }
}

#endif
#endif

#if (IND & I810_WIN_BIT) && (IND & I810_RGBA_BIT)

/* Can only do ptex for unit 0, and only in single-texture modes.  If
 * unit 1 is enabled and either unit has size 4, fallback until next
 * _NEW_TEXTURE statechange.  
 */
static GLboolean TAG(check_tex_sizes)( GLcontext *ctx )
{
   if (IND & I810_PTEX_BIT) {
      return GL_TRUE;
   }
   
   if (IND & I810_TEX0_BIT) {
      struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
      if (IND & I810_TEX1_BIT) {
	 if (VB->TexCoordPtr[1]->size == 4) {
	    FALLBACK( I810_CONTEXT(ctx), I810_FALLBACK_TEXTURE, GL_TRUE );
	    return GL_FALSE;
	 }
	 if (VB->TexCoordPtr[0] == 0)
	    VB->TexCoordPtr[0] = VB->TexCoordPtr[1];
      }
      if (VB->TexCoordPtr[0]->size == 4) {
	 if (IND & I810_TEX1_BIT) 
	    FALLBACK( I810_CONTEXT(ctx), I810_FALLBACK_TEXTURE, GL_TRUE );
	 return GL_FALSE;
      }
   }

   return GL_TRUE;
}

#if !(IND & I810_PTEX_BIT)
static void TAG(interp)( GLcontext *ctx,
			 GLfloat t, 
			 GLuint edst, GLuint eout, GLuint ein,
			 GLboolean force_boundary )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte *i810verts = (GLubyte *)imesa->verts;
   GLuint shift = imesa->vertex_stride_shift;
   const GLfloat *dstclip = VB->ClipPtr->data[edst];
   GLfloat *s = imesa->ViewportMatrix.m;
   GLfloat oow = 1.0 / dstclip[3];

   i810Vertex *dst = (i810Vertex *)(i810verts + (edst << shift));
   i810Vertex *in  = (i810Vertex *)(i810verts + (eout << shift));
   i810Vertex *out = (i810Vertex *)(i810verts + (ein << shift));

   dst->f[0]   = s[0]  * oow * dstclip[0] + s[12];	
   dst->f[1]   = s[5]  * oow * dstclip[1] + s[13];	
   dst->f[2]   = s[10] * oow * dstclip[2] + s[14];	

   if (IND & (I810_TEX1_BIT|I810_TEX0_BIT|I810_SPEC_BIT|I810_FOG_BIT)) {
      dst->f[3] = oow;	

      if (IND & I810_RGBA_BIT) {
	 INTERP_UB( t, dst->ub4[4][0], out->ub4[4][0], in->ub4[4][0] );
	 INTERP_UB( t, dst->ub4[4][1], out->ub4[4][1], in->ub4[4][1] );
	 INTERP_UB( t, dst->ub4[4][2], out->ub4[4][2], in->ub4[4][2] );
	 INTERP_UB( t, dst->ub4[4][3], out->ub4[4][3], in->ub4[4][3] );
      }

      if (IND & I810_SPEC_BIT) {
	 INTERP_UB( t, dst->ub4[5][0], out->ub4[5][0], in->ub4[5][0] );
	 INTERP_UB( t, dst->ub4[5][1], out->ub4[5][1], in->ub4[5][1] );
	 INTERP_UB( t, dst->ub4[5][2], out->ub4[5][2], in->ub4[5][2] );
      }

      if (IND & I810_FOG_BIT) {
	 INTERP_UB( t, dst->ub4[5][3], out->ub4[5][3], in->ub4[5][3] );
      }

      if (IND & I810_TEX0_BIT) {
	 INTERP_F( t, dst->v.tu0, out->v.tu0, in->v.tu0 );
	 INTERP_F( t, dst->v.tv0, out->v.tv0, in->v.tv0 );
      }
      if (IND & I810_TEX1_BIT) {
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
#endif


static void TAG(init)( void )
{
   setup_tab[IND].emit = TAG(emit);
   
#if ((IND & I810_WIN_BIT) && (IND & I810_RGBA_BIT))
   setup_tab[IND].check_tex_sizes = TAG(check_tex_sizes);

#if (IND & I810_PTEX_BIT) 
   setup_tab[IND].interp = _swsetup_RenderInterp;
   setup_tab[IND].copy_pv = _swsetup_RenderCopyPV;
#else
   setup_tab[IND].interp = TAG(interp);
   if (IND & I810_SPEC_BIT)
      setup_tab[IND].copy_pv = copy_pv_rgba4_spec5;
   else if (IND & (I810_TEX1_BIT|I810_TEX0_BIT|I810_FOG_BIT))
      setup_tab[IND].copy_pv = copy_pv_rgba4;
   else
      setup_tab[IND].copy_pv = copy_pv_rgba3;
#endif

   setup_tab[IND].vc_format = I810_VFMT_TINY;
   setup_tab[IND].vertsize = 4;
   setup_tab[IND].vertex_stride_shift = 4; 
   
   if (IND & I810_SPEC_BIT) {
      setup_tab[IND].vc_format = I810_VFMT_NOTEX;
      setup_tab[IND].vertsize = 6;
      setup_tab[IND].vertex_stride_shift = 5; 
   }
   if (IND & I810_FOG_BIT) {
      setup_tab[IND].vc_format = I810_VFMT_NOTEX;
      setup_tab[IND].vertsize = 6;
      setup_tab[IND].vertex_stride_shift = 5;
   }
   if (IND & I810_TEX1_BIT) {
      setup_tab[IND].vc_format = I810_VFMT_T0T1;
      setup_tab[IND].vertsize = 10;
      setup_tab[IND].vertex_stride_shift = 6; 
   } 
   else if (IND & I810_TEX0_BIT) {
      setup_tab[IND].vc_format = I810_VFMT_T0;
      setup_tab[IND].vertsize = 8;
      setup_tab[IND].vertex_stride_shift = 5; 
   }
#endif
}

#undef IND
#undef TAG
