static void TAG(gamma_line)(GLcontext *ctx, 
			    const gamma_vertex *v0, 
			    const gamma_vertex *v1 )
{
    gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
    CARD32 vBegin;
    CARD32 vColor;

    vBegin = gmesa->Begin | B_PrimType_Lines;

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, Begin, vBegin);

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v0->v.color.alpha << 24) |
	     (v0->v.color.blue  << 16) |
	     (v0->v.color.green <<  8) |
	     (v0->v.color.red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v0->v.color.blue  << 16) |
	     (v0->v.color.green <<  8) |
	     (v0->v.color.red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v0->v.tt0);
    WRITEF(gmesa->buf, Ts2, v0->v.ts0);
#endif

    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v0->v.z);
    WRITEF(gmesa->buf, Vy, v0->v.y);
    WRITEF(gmesa->buf, Vx3, v0->v.x);

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v1->v.color.alpha << 24) |
	     (v1->v.color.blue  << 16) |
	     (v1->v.color.green <<  8) |
	     (v1->v.color.red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v1->v.color.blue  << 16) |
	     (v1->v.color.green <<  8) |
	     (v1->v.color.red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v1->v.tt0);
    WRITEF(gmesa->buf, Ts2, v1->v.ts0);
#endif

    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v1->v.z);
    WRITEF(gmesa->buf, Vy, v1->v.y);
    WRITEF(gmesa->buf, Vx3, v1->v.x);

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, End, 0);
}

static void TAG(gamma_triangle)(GLcontext *ctx,
				const gamma_vertex *v0,
				const gamma_vertex *v1, 
				const gamma_vertex *v2 )
{
    gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
    CARD32 vBegin;
    CARD32 vColor;

    vBegin = gmesa->Begin | B_PrimType_Triangles;

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, Begin, vBegin);

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v0->v.color.alpha << 24) |
	     (v0->v.color.blue  << 16) |
	     (v0->v.color.green <<  8) |
	     (v0->v.color.red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v0->v.color.blue  << 16) |
	     (v0->v.color.green <<  8) |
	     (v0->v.color.red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v0->v.tt0);
    WRITEF(gmesa->buf, Ts2, v0->v.ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v0->v.z);
    WRITEF(gmesa->buf, Vy, v0->v.y);
    WRITEF(gmesa->buf, Vx3, v0->v.x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v0->v.z, v0->v.y, v0->v.x);
#endif

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v1->v.color.alpha << 24) |
	     (v1->v.color.blue  << 16) |
	     (v1->v.color.green <<  8) |
	     (v1->v.color.red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v1->v.color.blue  << 16) |
	     (v1->v.color.green <<  8) |
	     (v1->v.color.red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v1->v.tt0);
    WRITEF(gmesa->buf, Ts2, v1->v.ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v1->v.z);
    WRITEF(gmesa->buf, Vy, v1->v.y);
    WRITEF(gmesa->buf, Vx3, v1->v.x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v1->v.z, v1->v.y, v1->v.x);
#endif

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v2->v.color.alpha << 24) |
	     (v2->v.color.blue  << 16) |
	     (v2->v.color.green <<  8) |
	     (v2->v.color.red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v2->v.color.blue  << 16) |
	     (v2->v.color.green <<  8) |
	     (v2->v.color.red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v2->v.tt0);
    WRITEF(gmesa->buf, Ts2, v2->v.ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v2->v.z);
    WRITEF(gmesa->buf, Vy, v2->v.y);
    WRITEF(gmesa->buf, Vx3, v2->v.x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v2->v.z, v2->v.y, v2->v.x);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, End, 0);
}

static void TAG(gamma_quad)(GLcontext *ctx, 
			    const gamma_vertex *v0,
			    const gamma_vertex *v1,
			    const gamma_vertex *v2,
			    const gamma_vertex *v3 )
{
    gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
    CARD32 vBegin;
    CARD32 vColor;

    vBegin = gmesa->Begin | B_PrimType_Quads;

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, Begin, vBegin);

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v0->v.color.alpha << 24) |
	     (v0->v.color.blue  << 16) |
	     (v0->v.color.green <<  8) |
	     (v0->v.color.red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v0->v.color.blue  << 16) |
	     (v0->v.color.green <<  8) |
	     (v0->v.color.red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v0->v.tt0);
    WRITEF(gmesa->buf, Ts2, v0->v.ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v0->v.z);
    WRITEF(gmesa->buf, Vy, v0->v.y);
    WRITEF(gmesa->buf, Vx3, v0->v.x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v0->v.z, v0->v.y, v0->v.x);
#endif

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v1->v.color.alpha << 24) |
	     (v1->v.color.blue  << 16) |
	     (v1->v.color.green <<  8) |
	     (v1->v.color.red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v1->v.color.blue  << 16) |
	     (v1->v.color.green <<  8) |
	     (v1->v.color.red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v1->v.tt0);
    WRITEF(gmesa->buf, Ts2, v1->v.ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v1->v.z);
    WRITEF(gmesa->buf, Vy, v1->v.y);
    WRITEF(gmesa->buf, Vx3, v1->v.x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v1->v.z, v1->v.y, v1->v.x);
#endif

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v2->v.color.alpha << 24) |
	     (v2->v.color.blue  << 16) |
	     (v2->v.color.green <<  8) |
	     (v2->v.color.red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v2->v.color.blue  << 16) |
	     (v2->v.color.green <<  8) |
	     (v2->v.color.red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v2->v.tt0);
    WRITEF(gmesa->buf, Ts2, v2->v.ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v2->v.z);
    WRITEF(gmesa->buf, Vy, v2->v.y);
    WRITEF(gmesa->buf, Vx3, v2->v.x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v2->v.z, v2->v.y, v2->v.x);
#endif

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v3->v.color.alpha << 24) |
	     (v3->v.color.blue  << 16) |
	     (v3->v.color.green <<  8) |
	     (v3->v.color.red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v3->v.color.blue  << 16) |
	     (v3->v.color.green <<  8) |
	     (v3->v.color.red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v3->v.tt0);
    WRITEF(gmesa->buf, Ts2, v3->v.ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v3->v.z);
    WRITEF(gmesa->buf, Vy, v3->v.y);
    WRITEF(gmesa->buf, Vx3, v3->v.x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v3->v.z, v3->v.y, v3->v.x);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, End, 0);
}

static void TAG(init)(void)
{
	gamma_line_tab[IND]	= TAG(gamma_line);
	gamma_tri_tab[IND]	= TAG(gamma_triangle);
	gamma_quad_tab[IND]	= TAG(gamma_quad);
}

#undef IND
#undef TAG
