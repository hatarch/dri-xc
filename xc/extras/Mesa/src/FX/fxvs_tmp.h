
#if (IND & (SETUP_XY|SETUP_W|SETUP_Z))
#define V1 VARS_XY
#define I1 , INCR_XY
#else
#define V1
#define I1
#endif

#if (IND & SETUP_XY)
#define S1 DO_SETUP_XY
#else
#define S1
#endif

#if (IND & SETUP_W)
#define S2 S1 DO_SETUP_W
#define V2 V1 VARS_W
#else
#define S2 S1
#define V2 V1
#endif

#if (IND & SETUP_Z)
#define S3 S2 DO_SETUP_Z
#else
#define S3 S2
#endif

#if (IND & SETUP_RGBA)
#define V4 V2 VARS_RGBA
#define S4 S3 DO_SETUP_RGBA
#define I4 I1 , INCR_RGBA
#else
#define V4 V2
#define S4 S3
#define I4 I1
#endif

#if (IND & SETUP_TMU0)
#define V5 V4 VARS_TMU0
#define S5 S4 DO_SETUP_TMU0
#define I5 I4 , INCR_TMU0
#define F5    FIXUP_TMU0
#else
#define V5 V4
#define S5 S4
#define I5 I4
#define F5
#endif

#if (IND & SETUP_TMU1)
#define V6 V5 VARS_TMU1
#define S6 S5 DO_SETUP_TMU1
#define I6 I5 , INCR_TMU1
#define F6 F5 FIXUP_TMU1
#else
#define V6 V5
#define S6 S5
#define I6 I5
#define F6 F5
#endif

#if (IND & SETUP_TMU0) && (IND & SETUP_TMU1)
#define F7 FIXUP_TMU01
#else
#define F7 F6
#endif

#define VARS V6
#define DO_SETUP S6
#define INCR I6
#define FIXUP F7

static void NAME(struct vertex_buffer *VB, GLuint start, GLuint end)
{
   GLcontext *ctx = VB->ctx;
   fxMesaContext fxMesa = (fxMesaContext)ctx->DriverCtx;

   if (fxMesa->new_state) 
      fxSetupFXUnits( ctx );

   {
      const float snapper = (3L<<18);
      fxVertex *gWin = FX_DRIVER_DATA(VB)->verts;
      GLfloat *v = gWin[start].f;
      GLfloat *vend = gWin[end].f;
      VARS;

      (void) gWin;
      (void) fxMesa;
      (void) snapper;

      if (VB->ClipOrMask) {
	 GLubyte *clipmask = &VB->ClipMask[start];
	 for (;v!=vend;v+=16,clipmask++ INCR) {
	    if (*clipmask == 0) {
	       DO_SETUP;
	    }
	 }
      } else 
	 for (;v!=vend;v+=16 INCR) {
	    DO_SETUP;
	 }

      /* rare - I hope */
      FIXUP;
   }
}


#undef V1
#undef V2
#undef V3
#undef V4
#undef V5
#undef V6
#undef VARS

#undef S1
#undef S2
#undef S3
#undef S4
#undef S5
#undef S6
#undef DO_SETUP

#undef I1
#undef I4
#undef I5
#undef I6
#undef INCR

#undef F5
#undef F6
#undef F7
#undef FIXUP


#undef IND
#undef NAME

