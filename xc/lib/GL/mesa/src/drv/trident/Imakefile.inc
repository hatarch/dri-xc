XCOMM $XFree86: xc/lib/GL/mesa/src/drv/gamma/Imakefile.inc,v 1.2 2001/05/02 15:06:03 dawes Exp $

#ifndef MesaDrvSrcDir
#define MesaDrvSrcDir $(GLXLIBSRC)/mesa/src/drv
#endif

MESADRVSRCDIR = MesaDrvSrcDir

#ifndef MesaDrvGammaBuildDir
#define MesaDrvGammaBuildDir /**/
#endif
MESADRVTRIDENTBUILDDIR = MesaDrvGammaBuildDir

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
		-I$(XF86DRIVERSRC)/glint \
		-I$(XF86COMSRC) \
		-I$(GLXLIBSRC)/dri/drm \
		-I$(GLXLIBSRC)/include
#endif

MESA_INCLUDES = -I$(MESASRCDIR)/src \
		-I$(MESADRVSRCDIR)/common \
		-I$(MESADRVSRCDIR)/trident
   X_INCLUDES = -I$(XINCLUDESRC) -I$(EXTINCSRC)


    TRIDENTSRCS = $(MESADRVTRIDENTBUILDDIR)trident_context.c \
		$(MESADRVTRIDENTBUILDDIR)trident_dd.c \
		$(MESADRVTRIDENTBUILDDIR)trident_screen.c \
		$(MESADRVTRIDENTBUILDDIR)trident_state.c \
		$(MESADRVTRIDENTBUILDDIR)trident_tris.c \
		$(MESADRVTRIDENTBUILDDIR)trident_vb.c

    TRIDENTOBJS = $(MESADRVTRIDENTBUILDDIR)trident_context.o \
		$(MESADRVTRIDENTBUILDDIR)trident_dd.o \
		$(MESADRVTRIDENTBUILDDIR)trident_screen.o \
		$(MESADRVTRIDENTBUILDDIR)trident_state.o \
		$(MESADRVTRIDENTBUILDDIR)trident_tris.o \
		$(MESADRVTRIDENTBUILDDIR)trident_vb.o

    TRIDENTUOBJS = $(MESADRVTRIDENTBUILDDIR)unshared/trident_context.o \
		$(MESADRVTRIDENTBUILDDIR)unshared/trident_dd.o \
		$(MESADRVTRIDENTBUILDDIR)unshared/trident_screen.o \
		$(MESADRVTRIDENTBUILDDIR)unshared/trident_state.o \
		$(MESADRVTRIDENTBUILDDIR)unshared/trident_tris.o \
		$(MESADRVTRIDENTBUILDDIR)unshared/trident_vb.o

    TRIDENTDOBJS = $(MESADRVTRIDENTBUILDDIR)debugger/trident_context.o \
		$(MESADRVTRIDENTBUILDDIR)debugger/trident_dd.o \
		$(MESADRVTRIDENTBUILDDIR)debugger/trident_screen.o \
		$(MESADRVTRIDENTBUILDDIR)debugger/trident_state.o \
		$(MESADRVTRIDENTBUILDDIR)debugger/trident_tris.o \
		$(MESADRVTRIDENTBUILDDIR)debugger/trident_vb.o

    TRIDENTPOBJS = $(MESADRVTRIDENTBUILDDIR)profiled/trident_context.o \
		$(MESADRVTRIDENTBUILDDIR)profiled/triedent_dd.o \
		$(MESADRVTRIDENTBUILDDIR)profiled/trident_screen.o \
		$(MESADRVTRIDENTBUILDDIR)profiled/trident_state.o \
		$(MESADRVTRIDENTBUILDDIR)profiled/trident_tris.o \
		$(MESADRVTRIDENTBUILDDIR)profiled/trident_vb.o
