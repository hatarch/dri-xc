/* $XFree86: xc/lib/GL/mesa/src/drv/ffb/ffb_pointtmp.h,v 1.2 2000/12/05 21:18:33 dawes Exp $ */

static __inline void TAG(ffb_draw_point)(GLcontext *ctx, ffb_vertex *tmp )
{
	ffbContextPtr fmesa = FFB_CONTEXT(ctx);
	ffb_fbcPtr ffb = fmesa->regs;
#if (IND & FFB_POINT_BIG_BIT)
	GLuint sz = FFB_XY_FROM_FLOAT(ctx->Point.Size * 0.5f);
#endif

#if !(IND & FFB_POINT_BIG_BIT)
#if (IND & FFB_POINT_AA_BIT)
	FFBFifo(fmesa, 4);
			
	ffb->fg = FFB_PACK_CONST_UBYTE_ARGB_COLOR( tmp->color[0] );
	ffb->z = tmp->z;
	ffb->y = tmp->y + 0x8000;
	ffb->x = tmp->x + 0x8000;
#else
	FFBFifo(fmesa, 4);
	ffb->fg = FFB_PACK_CONST_UBYTE_ARGB_COLOR( tmp->color[0] );
	ffb->constz = Z_FROM_MESA(FFB_Z_TO_FLOAT( tmp->z ));
	ffb->bh = tmp->y >> 16;
	ffb->bw = tmp->x >> 16;
#endif
#else /* FFB_POINT_BIG_BIT */
	/* Doing big points via triangles. */
	FFBFifo(fmesa, 10);
	ffb->fg = FFB_PACK_CONST_UBYTE_ARGB_COLOR( tmp->color[0] );
	ffb->constz = Z_FROM_MESA(FFB_Z_TO_FLOAT( tmp->z ));

	/* The vertex sequence using isolated triangles would
	 * be:
	 *	Vertex0: VX - sz, VY - sz	RXF/RYF
	 *	Vertex1: VX + sz, VY - sz	DOXF/DOYF
	 *	Vertex2: VX + sz, VY + sz	DOXF/DOYF
	 *	Vertex3: VX + sz, VY + sz	RXF/RYF
	 *	Vertex4: VX - sz, VY + sz	DOXF/DOYF
	 *	Vertex5: VX - sz, VY - sz	DOXF/DOYF
	 *
	 * Using star chaining we can optimize this into a
	 * four vertex sequence, as follows:
	 *
	 *	Vertex0: VX - sz, VY - sz	RXF/RYF
	 *	Vertex1: VX + sz, VY - sz	DOXF/DOYF
	 *	Vertex2: VX + sz, VY + sz	DOXF/DOYF
	 *	Vertex3: VX - sz, VY + sz	DMXF/DMYF
	 */

	/* Vertex0: VX - sz, VY - sz, RXF/RYF */
	ffb->ryf = tmp->y - sz;
	ffb->rxf = tmp->x - sz;

	/* Vertex1: VX + sz, VY - sz, DOXF/DOYF */
	ffb->y = tmp->y - sz;
	ffb->x = tmp->x + sz;

	/* Vertex2: VX + sz, VY + sz, DOXF/DOYF */
	ffb->y = tmp->y + sz;
	ffb->x = tmp->x + sz;

	/* Vertex3: VX - sz, VY + sz, DMXF/DMYF */
	ffb->dmyf = tmp->y + sz;
	ffb->dmxf = tmp->x - sz;
#endif /* !(FFB_POINT_BIG_BIT) */

	fmesa->ffbScreen->rp_active = 1;
}


static void TAG(init)(void)
{
	ffb_point_tab[IND] = TAG(ffb_draw_point);
}

#undef IND
#undef TAG
