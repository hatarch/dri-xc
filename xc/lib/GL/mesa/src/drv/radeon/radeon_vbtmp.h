


static void TAG(pv)( GLcontext *ctx,
		     GLuint start, GLuint end,
		     void *dest,
		     GLuint stride )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLfloat (*tc0)[4], (*tc1)[4];
   GLubyte (*col)[4], (*spec)[4];
   GLuint tc0_stride, tc1_stride, col_stride, spec_stride;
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

   if (IND & (RADEON_SPEC_BIT|RADEON_FOG_BIT)) {
      spec = VB->SecondaryColorPtr[0]->data;
      spec_stride = VB->SecondaryColorPtr[0]->stride;
   }

   if (VB->ClipOrMask == 0) {
      ASSERT( start == 0 );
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
	 }
	 if (IND & RADEON_FOG_BIT) {
	    v->v.specular.alpha = spec[0][3];
	 }
	 if (IND & (RADEON_SPEC_BIT|RADEON_FOG_BIT)) {
	    STRIDE_4UB(spec, spec_stride);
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

	 if (IND & RADEON_RGBA_BIT) ASSERT(col_stride == 4);
	 if (IND & RADEON_SPEC_BIT) ASSERT(spec_stride == 4);
	 if (IND & RADEON_FOG_BIT) ASSERT(spec_stride == 4);
	 if (IND & RADEON_TEX0_BIT) ASSERT(tc0_stride == 16);
	 if (IND & RADEON_TEX1_BIT) ASSERT(tc1_stride == 16);

	 if (VB->ClipMask[i] == 0) {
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
	       v->v.specular.alpha = spec[i][3];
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
   }

   if ((IND & RADEON_TEX0_BIT) && VB->TexCoordPtr[0]->size == 4)
   {
      GLfloat *tc = (GLfloat *)((GLubyte *)VB->TexCoordPtr[0]->data + 
				start * tc0_stride);
      v = rmesa->verts + start;
      rmesa->SetupDone &= ~RADEON_XYZW_BIT;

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


#undef IND
#undef TAG
