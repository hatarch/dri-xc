/* $XFree86$ */

static void TAG(emit)(GLcontext *ctx, GLuint start, GLuint end)
{
	ffbContextPtr fmesa = FFB_CONTEXT(ctx);
	struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
#if (IND & (FFB_VB_RGBA_BIT))
	GLfloat (*col0)[4];
	GLuint col0_stride;
#if (IND & (FFB_VB_TWOSIDE_BIT))
	GLfloat (*col1)[4];
	GLuint col1_stride;
#endif
#endif
#if (IND & FFB_VB_XYZ_BIT)
	GLfloat (*proj)[4] = VB->ProjectedClipPtr->data;
	GLuint proj_stride = VB->ProjectedClipPtr->stride;
	const GLubyte *mask = VB->ClipMask;
#endif
	ffb_vertex *v = &fmesa->verts[start];
	int i;

#ifdef VB_DEBUG
	fprintf(stderr, "FFB: ffb_emit ["
#if (IND & (FFB_VB_XYZ_BIT))
		" XYZ"
#endif
#if (IND & (FFB_VB_RGBA_BIT))
		" RGBA"
#endif
#if (IND & (FFB_VB_TWOSIDE_BIT))
		" TWOSIDE"
#endif
		"] start(%d) end(%d) import(%d)\n",
		start, end,
		VB->importable_data);
#endif

#if (IND & (FFB_VB_RGBA_BIT))
	if (VB->ColorPtr[0]->Type != GL_FLOAT)
		ffbImportColors(fmesa, ctx, 0);
#if (IND & (FFB_VB_TWOSIDE_BIT))
	if (VB->ColorPtr[1]->Type != GL_FLOAT)
		ffbImportColors(fmesa, ctx, 1);
#endif
	col0 = (GLfloat (*)[4]) VB->ColorPtr[0]->Ptr;
	col0_stride = VB->ColorPtr[0]->StrideB;
#if (IND & (FFB_VB_TWOSIDE_BIT))
	col1 = (GLfloat (*)[4]) VB->ColorPtr[1]->Ptr;
	col1_stride = VB->ColorPtr[1]->StrideB;
#endif
#endif

	if (VB->importable_data) {
		if (start) {
#if (IND & (FFB_VB_XYZ_BIT))
			proj = (GLfloat (*)[4])((GLubyte *)proj + start * proj_stride);
#endif
#if (IND & (FFB_VB_RGBA_BIT))
			col0 = (GLfloat (*)[4])((GLubyte *)col0 + start * col0_stride);
#if (IND & (FFB_VB_TWOSIDE_BIT))
			col1 = (GLfloat (*)[4])((GLubyte *)col1 + start * col1_stride);
#endif
#endif
		}
		for (i = start; i < end; i++, v++) {
#if (IND & (FFB_VB_XYZ_BIT))
			if (mask[i] == 0) {
				v->x = proj[0][0];
				v->y = proj[0][1];
				v->z = proj[0][2];
			}
			proj = (GLfloat (*)[4])((GLubyte *)proj + proj_stride);
#endif
#if (IND & (FFB_VB_RGBA_BIT))
			FFB_PACK_VERTEX_FLOAT_ARGB_COLOR(v, 0, col0[0]);
			col0 = (GLfloat (*)[4])((GLubyte *)col0 + col0_stride);
#if (IND & (FFB_VB_TWOSIDE_BIT))
			FFB_PACK_VERTEX_FLOAT_ARGB_COLOR(v, 1, col1[0]);
			col1 = (GLfloat (*)[4])((GLubyte *)col1 + col1_stride);
#endif
#endif
		}
	} else {
		for (i = start; i < end; i++, v++) {
#if (IND & (FFB_VB_XYZ_BIT))
			if (mask[i] == 0) {
				v->x = proj[i][0];
				v->y = proj[i][1];
				v->z = proj[i][2];
			}
#endif
#if (IND & (FFB_VB_RGBA_BIT))
			FFB_PACK_VERTEX_FLOAT_ARGB_COLOR(v, 0, col0[i]);
#if (IND & (FFB_VB_TWOSIDE_BIT))
			FFB_PACK_VERTEX_FLOAT_ARGB_COLOR(v, 1, col1[i]);
#endif
#endif
		}
	}
}

static void TAG(interp)(GLcontext *ctx, GLfloat t,
			GLuint edst, GLuint eout, GLuint ein,
			GLboolean force_boundary)
{
#if (IND & (FFB_VB_XYZ_BIT | FFB_VB_RGBA_BIT))
	ffbContextPtr fmesa = FFB_CONTEXT(ctx);
#endif
#if (IND & (FFB_VB_XYZ_BIT))
	struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
	const GLfloat *dstclip = VB->ClipPtr->data[edst];
	GLfloat oow = 1.0 / dstclip[3];
#endif
#if (IND & (FFB_VB_RGBA_BIT))
	GLfloat outTmp, inTmp, dstTmp;
#endif
#if (IND & (FFB_VB_XYZ_BIT | FFB_VB_RGBA_BIT))
	ffb_vertex *dst = &fmesa->verts[edst];
#endif
#if (IND & (FFB_VB_RGBA_BIT))
	ffb_vertex *in = &fmesa->verts[eout];
	ffb_vertex *out = &fmesa->verts[ein];
#endif

#ifdef VB_DEBUG
	fprintf(stderr, "FFB: ffb_interp ["
#if (IND & (FFB_VB_XYZ_BIT))
		" XYZ"
#endif
#if (IND & (FFB_VB_RGBA_BIT))
		" RGBA"
#endif
#if (IND & (FFB_VB_TWOSIDE_BIT))
		" TWOSIDE"
#endif
		"] edst(%d) eout(%d) ein(%d)\n",
		edst, eout, ein);
#endif

#if (IND & (FFB_VB_XYZ_BIT))
	dst->x = dstclip[0] * oow;
	dst->y = dstclip[1] * oow;
	dst->z = dstclip[2] * oow;
#endif

#if (IND & (FFB_VB_RGBA_BIT))
	/* XXX This interpolation would be simpler if we held the
	 * XXX colors in float format until actual rendering just
	 * XXX like we do now with XYZ. -DaveM
	 */

	outTmp = FFB_2_30_FIXED_TO_FLOAT(out->color[0].alpha);
	inTmp  = FFB_2_30_FIXED_TO_FLOAT(in->color[0].alpha);
	INTERP_F(t, dstTmp, outTmp, inTmp);
	dst->color[0].alpha = FFB_2_30_FLOAT_TO_FIXED(dstTmp);

	outTmp = FFB_2_30_FIXED_TO_FLOAT(out->color[0].red);
	inTmp  = FFB_2_30_FIXED_TO_FLOAT(in->color[0].red);
	INTERP_F(t, dstTmp, outTmp, inTmp);
	dst->color[0].red = FFB_2_30_FLOAT_TO_FIXED(dstTmp);

	outTmp = FFB_2_30_FIXED_TO_FLOAT(out->color[0].green);
	inTmp  = FFB_2_30_FIXED_TO_FLOAT(in->color[0].green);
	INTERP_F(t, dstTmp, outTmp, inTmp);
	dst->color[0].green = FFB_2_30_FLOAT_TO_FIXED(dstTmp);

	outTmp = FFB_2_30_FIXED_TO_FLOAT(out->color[0].blue);
	inTmp  = FFB_2_30_FIXED_TO_FLOAT(in->color[0].blue);
	INTERP_F(t, dstTmp, outTmp, inTmp);
	dst->color[0].blue = FFB_2_30_FLOAT_TO_FIXED(dstTmp);

#if (IND & (FFB_VB_TWOSIDE_BIT))
	outTmp = FFB_2_30_FIXED_TO_FLOAT(out->color[1].alpha);
	inTmp  = FFB_2_30_FIXED_TO_FLOAT(in->color[1].alpha);
	INTERP_F(t, dstTmp, outTmp, inTmp);
	dst->color[1].alpha = FFB_2_30_FLOAT_TO_FIXED(dstTmp);

	outTmp = FFB_2_30_FIXED_TO_FLOAT(out->color[1].red);
	inTmp  = FFB_2_30_FIXED_TO_FLOAT(in->color[1].red);
	INTERP_F(t, dstTmp, outTmp, inTmp);
	dst->color[1].red = FFB_2_30_FLOAT_TO_FIXED(dstTmp);

	outTmp = FFB_2_30_FIXED_TO_FLOAT(out->color[1].green);
	inTmp  = FFB_2_30_FIXED_TO_FLOAT(in->color[1].green);
	INTERP_F(t, dstTmp, outTmp, inTmp);
	dst->color[1].green = FFB_2_30_FLOAT_TO_FIXED(dstTmp);

	outTmp = FFB_2_30_FIXED_TO_FLOAT(out->color[1].blue);
	inTmp  = FFB_2_30_FIXED_TO_FLOAT(in->color[1].blue);
	INTERP_F(t, dstTmp, outTmp, inTmp);
	dst->color[1].blue = FFB_2_30_FLOAT_TO_FIXED(dstTmp);
#endif
#endif
}

static void TAG(init)(void)
{
	setup_tab[IND].emit = TAG(emit);
	setup_tab[IND].interp = TAG(interp);
}

#undef IND
#undef TAG
