XCOMM $XFree86: xc/lib/GL/mesa/src/drv/s3v/Imakefile.inc,v 1.2 2001/05/02 15:06:03 dawes Exp $

#ifndef MesaDrvSrcDir
#define MesaDrvSrcDir $(GLXLIBSRC)/mesa/src/drv
#endif

MESADRVSRCDIR = MesaDrvSrcDir

#ifndef MesaDrvGammaBuildDir
#define MesaDrvGammaBuildDir /**/
#endif
MESADRVS3VBUILDDIR = MesaDrvGammaBuildDir

#if Malloc0ReturnsNull
ALLOC_DEFINES = -DMALLOC_0_RETURNS_NULL
#endif

#if BuildXF86DRI
  DRI_DEFINES = GlxDefines -DX_BYTE_ORDER=ByteOrder
 DRI_INCLUDES = -I$(GLXLIBSRC)/dri \
		-I$(GLXLIBSRC)/glx \
		-I$(INCLUDESRC) \
		-I$(INCLUDESRC)/GL \
		-I$(SERVERSRC)/GL/dri \
		-I$(XF86OSSRC) \
		-I$(XF86DRIVERSRC)/s3virge \
		-I$(XF86COMSRC) \
		-I$(GLXLIBSRC)/dri/drm \
		-I$(GLXLIBSRC)/include \
		-I$(XTOP)/include
#endif

MESA_INCLUDES = -I$(MESASRCDIR)/src \
		-I$(MESADRVSRCDIR)/common \
		-I$(MESADRVSRCDIR)/s3v
   X_INCLUDES = -I$(XINCLUDESRC) -I$(EXTINCSRC)


    S3VSRCS = $(MESADRVS3VBUILDDIR)s3v_context.c \
		$(MESADRVS3VBUILDDIR)s3v_dd.c \
		$(MESADRVS3VBUILDDIR)s3v_inithw.c \
		$(MESADRVS3VBUILDDIR)s3v_lock.c \
		$(MESADRVS3VBUILDDIR)s3v_render.c \
		$(MESADRVS3VBUILDDIR)s3v_screen.c \
		$(MESADRVS3VBUILDDIR)s3v_span.c \
		$(MESADRVS3VBUILDDIR)s3v_state.c \
		$(MESADRVS3VBUILDDIR)s3v_tex.c \
		$(MESADRVS3VBUILDDIR)s3v_texmem.c \
		$(MESADRVS3VBUILDDIR)s3v_texstate.c \
		$(MESADRVS3VBUILDDIR)s3v_tris.c \
		$(MESADRVS3VBUILDDIR)s3v_vb.c \
		$(MESADRVS3VBUILDDIR)s3v_xmesa.c

    S3VOBJS = $(MESADRVS3VBUILDDIR)s3v_context.o \
		$(MESADRVS3VBUILDDIR)s3v_dd.o \
		$(MESADRVS3VBUILDDIR)s3v_inithw.o \
		$(MESADRVS3VBUILDDIR)s3v_lock.o \
		$(MESADRVS3VBUILDDIR)s3v_render.o \
		$(MESADRVS3VBUILDDIR)s3v_screen.o \
		$(MESADRVS3VBUILDDIR)s3v_span.o \
		$(MESADRVS3VBUILDDIR)s3v_state.o \
		$(MESADRVS3VBUILDDIR)s3v_tex.o \
		$(MESADRVS3VBUILDDIR)s3v_texmem.o \
		$(MESADRVS3VBUILDDIR)s3v_texstate.o \
		$(MESADRVS3VBUILDDIR)s3v_tris.o \
		$(MESADRVS3VBUILDDIR)s3v_vb.o \
		$(MESADRVS3VBUILDDIR)s3v_xmesa.o

    S3VUOBJS = $(MESADRVS3VBUILDDIR)unshared/s3v_context.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_dd.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_inithw.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_lock.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_render.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_screen.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_span.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_state.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_tex.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_texmem.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_texstate.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_tris.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_vb.o \
		$(MESADRVS3VBUILDDIR)unshared/s3v_xmesa.o

    S3VDOBJS = $(MESADRVS3VBUILDDIR)debugger/s3v_context.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_dd.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_inithw.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_lock.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_render.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_screen.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_span.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_state.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_tex.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_texmem.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_texstate.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_tris.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_vb.o \
		$(MESADRVS3VBUILDDIR)debugger/s3v_xmesa.o

    S3VPOBJS = $(MESADRVS3VBUILDDIR)profiled/s3v_context.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_dd.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_inithw.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_lock.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_render.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_screen.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_span.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_state.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_tex.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_texmem.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_texstate.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_tris.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_vb.o \
		$(MESADRVS3VBUILDDIR)profiled/s3v_xmesa.o

#ifdef NeedToLinkMesaSrc
LinkSourceFile(s3v_gl.c, $(MESADRVSRCDIR)/s3v)
LinkSourceFile(s3v_xmesa.c, $(MESADRVSRCDIR)/s3v)
LinkSourceFile(s3v_init.c, $(MESADRVSRCDIR)/s3v)
LinkSourceFile(s3v_matrix.c, $(MESADRVSRCDIR)/s3v)
LinkSourceFile(s3v_inithw.c, $(MESADRVSRCDIR)/s3v)
LinkSourceFile(s3v_texture.c, $(MESADRVSRCDIR)/s3v)
LinkSourceFile(s3v_dlist.c, $(MESADRVSRCDIR)/s3v)
#endif
