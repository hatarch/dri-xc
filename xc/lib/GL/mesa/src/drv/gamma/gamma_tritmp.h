static void TAG(gamma_line)(GLcontext *ctx, GLuint e0, GLuint e1, GLuint pv)
{
    gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
    struct vertex_buffer *VB = ctx->VB;
    gamma_vertex *gammaVB = GAMMA_DRIVER_DATA(VB)->verts;
    const gamma_vertex *v0 = &gammaVB[e0];
    const gamma_vertex *v1 = &gammaVB[e1];
    CARD32 vBegin;
    CARD32 vColor;

    vBegin = gmesa->Begin | B_PrimType_Lines;

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, Begin, vBegin);

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v0->color[0].alpha << 24) |
	     (v0->color[0].blue  << 16) |
	     (v0->color[0].green <<  8) |
	     (v0->color[0].red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v0->color[0].blue  << 16) |
	     (v0->color[0].green <<  8) |
	     (v0->color[0].red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v0->tt0);
    WRITEF(gmesa->buf, Ts2, v0->ts0);
#endif

    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v0->z);
    WRITEF(gmesa->buf, Vy, v0->y);
    WRITEF(gmesa->buf, Vx3, v0->x);

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v1->color[0].alpha << 24) |
	     (v1->color[0].blue  << 16) |
	     (v1->color[0].green <<  8) |
	     (v1->color[0].red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v1->color[0].blue  << 16) |
	     (v1->color[0].green <<  8) |
	     (v1->color[0].red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v1->tt0);
    WRITEF(gmesa->buf, Ts2, v1->ts0);
#endif

    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v1->z);
    WRITEF(gmesa->buf, Vy, v1->y);
    WRITEF(gmesa->buf, Vx3, v1->x);

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, End, 0);
}

static void TAG(gamma_triangle)(GLcontext *ctx, GLuint e0, GLuint e1, GLuint e2, GLuint pv)
{
    gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
    struct vertex_buffer *VB = ctx->VB;
    gamma_vertex *gammaVB = GAMMA_DRIVER_DATA(VB)->verts;
    const gamma_vertex *v0 = &gammaVB[e0];
    const gamma_vertex *v1 = &gammaVB[e1];
    const gamma_vertex *v2 = &gammaVB[e2];
    CARD32 vBegin;
    CARD32 vColor;

    vBegin = gmesa->Begin | B_PrimType_Triangles;

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, Begin, vBegin);

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v0->color[0].alpha << 24) |
	     (v0->color[0].blue  << 16) |
	     (v0->color[0].green <<  8) |
	     (v0->color[0].red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v0->color[0].blue  << 16) |
	     (v0->color[0].green <<  8) |
	     (v0->color[0].red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v0->tt0);
    WRITEF(gmesa->buf, Ts2, v0->ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v0->z);
    WRITEF(gmesa->buf, Vy, v0->y);
    WRITEF(gmesa->buf, Vx3, v0->x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v0->z, v0->y, v0->x);
#endif

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v1->color[0].alpha << 24) |
	     (v1->color[0].blue  << 16) |
	     (v1->color[0].green <<  8) |
	     (v1->color[0].red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v1->color[0].blue  << 16) |
	     (v1->color[0].green <<  8) |
	     (v1->color[0].red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v1->tt0);
    WRITEF(gmesa->buf, Ts2, v1->ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v1->z);
    WRITEF(gmesa->buf, Vy, v1->y);
    WRITEF(gmesa->buf, Vx3, v1->x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v1->z, v1->y, v1->x);
#endif

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v2->color[0].alpha << 24) |
	     (v2->color[0].blue  << 16) |
	     (v2->color[0].green <<  8) |
	     (v2->color[0].red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v2->color[0].blue  << 16) |
	     (v2->color[0].green <<  8) |
	     (v2->color[0].red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v2->tt0);
    WRITEF(gmesa->buf, Ts2, v2->ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v2->z);
    WRITEF(gmesa->buf, Vy, v2->y);
    WRITEF(gmesa->buf, Vx3, v2->x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v2->z, v2->y, v2->x);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, End, 0);
}

static void TAG(gamma_quad)(GLcontext *ctx, GLuint e0, GLuint e1, GLuint e2, GLuint e3, GLuint pv)
{
    gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
    struct vertex_buffer *VB = ctx->VB;
    gamma_vertex *gammaVB = GAMMA_DRIVER_DATA(VB)->verts;
    const gamma_vertex *v0 = &gammaVB[e0];
    const gamma_vertex *v1 = &gammaVB[e1];
    const gamma_vertex *v2 = &gammaVB[e2];
    const gamma_vertex *v3 = &gammaVB[e3];
    CARD32 vBegin;
    CARD32 vColor;

    vBegin = gmesa->Begin | B_PrimType_Quads;

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, Begin, vBegin);

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v0->color[0].alpha << 24) |
	     (v0->color[0].blue  << 16) |
	     (v0->color[0].green <<  8) |
	     (v0->color[0].red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v0->color[0].blue  << 16) |
	     (v0->color[0].green <<  8) |
	     (v0->color[0].red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v0->tt0);
    WRITEF(gmesa->buf, Ts2, v0->ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v0->z);
    WRITEF(gmesa->buf, Vy, v0->y);
    WRITEF(gmesa->buf, Vx3, v0->x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v0->z, v0->y, v0->x);
#endif

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v1->color[0].alpha << 24) |
	     (v1->color[0].blue  << 16) |
	     (v1->color[0].green <<  8) |
	     (v1->color[0].red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v1->color[0].blue  << 16) |
	     (v1->color[0].green <<  8) |
	     (v1->color[0].red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v1->tt0);
    WRITEF(gmesa->buf, Ts2, v1->ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v1->z);
    WRITEF(gmesa->buf, Vy, v1->y);
    WRITEF(gmesa->buf, Vx3, v1->x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v1->z, v1->y, v1->x);
#endif

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v2->color[0].alpha << 24) |
	     (v2->color[0].blue  << 16) |
	     (v2->color[0].green <<  8) |
	     (v2->color[0].red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v2->color[0].blue  << 16) |
	     (v2->color[0].green <<  8) |
	     (v2->color[0].red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v2->tt0);
    WRITEF(gmesa->buf, Ts2, v2->ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v2->z);
    WRITEF(gmesa->buf, Vy, v2->y);
    WRITEF(gmesa->buf, Vx3, v2->x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v2->z, v2->y, v2->x);
#endif

#if (IND & GAMMA_TRI_ALPHA_BIT)
    vColor = (v3->color[0].alpha << 24) |
	     (v3->color[0].blue  << 16) |
	     (v3->color[0].green <<  8) |
	     (v3->color[0].red   <<  0);
#else
    vColor = (0xff               << 24) |
	     (v3->color[0].blue  << 16) |
	     (v3->color[0].green <<  8) |
	     (v3->color[0].red   <<  0);
#endif

    CHECK_DMA_BUFFER(gmesa, 1);
    WRITE(gmesa->buf, PackedColor4, vColor);

#if (IND & GAMMA_TRI_TEX_BIT)
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEF(gmesa->buf, Tt2, v3->tt0);
    WRITEF(gmesa->buf, Ts2, v3->ts0);
#endif

#if 1
    CHECK_DMA_BUFFER(gmesa, 3);
    WRITEF(gmesa->buf, Vz, v3->z);
    WRITEF(gmesa->buf, Vy, v3->y);
    WRITEF(gmesa->buf, Vx3, v3->x);
#else
    CHECK_DMA_BUFFER(gmesa, 2);
    WRITEV(gmesa->buf, v3->z, v3->y, v3->x);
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
