


static void TAG(build_pverts)( GLcontext *ctx,
			       GLuint start, GLuint end,
			       void *dest,
			       GLuint stride )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLfloat (*tc0)[4], (*tc1)[4], *fog;
   GLubyte (*col)[4], (*spec)[4];
   GLuint tc0_stride, tc1_stride, col_stride, spec_stride, fog_stride;
   GLfloat (*proj)[4] = VB->ProjectedClipPtr->data; 
   GLuint proj_stride = VB->ProjectedClipPtr->stride;
   GLfloat *s = imesa->ViewportMatrix.m;
   i810Vertex *v = (i810Vertex *)dest;
   int i;

   if (IND & I810_TEX1_BIT) {
      if (VB->TexCoordPtr[0] == 0)
	 VB->TexCoordPtr[0] = VB->TexCoordPtr[1];
   }

   if (IND & I810_TEX0_BIT) {
      tc0_stride = VB->TexCoordPtr[0]->stride;
      tc0 = VB->TexCoordPtr[0]->data;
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

   if (VB->ClipOrMask == 0) {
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
	    v->v.x   = s[0]  * proj[0][0] + s[12];	
	    v->v.y   = s[5]  * proj[0][1] + s[13];	
	    v->v.z   = s[10] * proj[0][2] + s[14];	
	    v->v.oow = proj[0][3];	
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
	    v->v.tu0 = tc0[0][0];
	    v->v.tv0 = tc0[0][1];
	    tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 +  tc0_stride);
	 }
	 if (IND & I810_TEX1_BIT) {
	    v->v.tu1 = tc1[0][0];
	    v->v.tv1 = tc1[0][1];
	    tc1 =  (GLfloat (*)[4])((GLubyte *)tc1 +  tc1_stride);
	 }
      }
   }
   else {
      for (i=start; i < end; i++, v = (i810Vertex *)((GLubyte *)v + stride)) {

	 if (IND & I810_RGBA_BIT) ASSERT(col_stride == 4);
	 if (IND & I810_SPEC_BIT) ASSERT(spec_stride == 4);
	 if (IND & I810_FOG_BIT) ASSERT(spec_stride == 4);
	 if (IND & I810_TEX0_BIT) ASSERT(tc0_stride == 16);
	 if (IND & I810_TEX1_BIT) ASSERT(tc1_stride == 16);

	 if (VB->ClipMask[i] == 0) {
	    if (IND & I810_WIN_BIT) {
	       v->v.x   = s[0]  * proj[i][0] + s[12];	
	       v->v.y   = s[5]  * proj[i][1] + s[13];	
	       v->v.z   = s[10] * proj[i][2] + s[14];	
	       v->v.oow = proj[i][3];	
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
	       v->v.tu0 = tc0[i][0];
	       v->v.tv0 = tc0[i][1];
	    }
	    if (IND & I810_TEX1_BIT) {
	       v->v.tu1 = tc1[i][0];
	       v->v.tv1 = tc1[i][1];
	    }
	 }
      }
   }

   if ((IND & I810_TEX0_BIT) && VB->TexCoordPtr[0]->size == 4)
   {
      GLfloat *tc = (GLfloat *)((GLubyte *)VB->TexCoordPtr[0]->data + 
				start * tc0_stride);
      v = imesa->verts + start;
      imesa->setupdone &= ~I810_WIN_BIT;

      for (i=start; i < end; i++, v++)	
      {
	 float oow = 1.0 / tc[3];
	 v->v.oow *= tc[3];
	 v->v.tu0 *= oow;
	 v->v.tv0 *= oow;
	 STRIDE_F(tc, tc0_stride);
      }
   }
}


#undef IND
#undef TAG
