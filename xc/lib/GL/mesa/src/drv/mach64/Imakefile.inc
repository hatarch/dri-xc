XCOMM $XFree86: xc/lib/GL/mesa/src/drv/mach64/Imakefile.inc,v 1.3 2001/05/02 15:06:04 dawes Exp $

#ifndef MesaDrvSrcDir
#define MesaDrvSrcDir $(GLXLIBSRC)/mesa/src/drv
#endif

MESADRVSRCDIR = MesaDrvSrcDir

#ifndef MesaDrvMACH64BuildDir
#define MesaDrvMACH64BuildDir /**/
#endif
MESADRVMACH64BUILDDIR = MesaDrvMACH64BuildDir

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
		-I$(XF86DRIVERSRC)/ati \
		-I$(XF86COMSRC) \
		-I$(GLXLIBSRC)/dri/drm \
		-I$(GLXLIBSRC)/include
#endif

MESA_INCLUDES = -I$(MESASRCDIR)/src \
		-I$(MESADRVSRCDIR)/common \
		-I$(MESADRVSRCDIR)/mach64
   X_INCLUDES = -I$(XINCLUDESRC) -I$(EXTINCSRC)

     MACH64SRCS = $(MESADRVMACH64BUILDDIR)mach64_context.c \
		$(MESADRVMACH64BUILDDIR)mach64_dd.c \
		$(MESADRVMACH64BUILDDIR)mach64_ioctl.c \
		$(MESADRVMACH64BUILDDIR)mach64_lock.c \
                $(MESADRVMACH64BUILDDIR)mach64_screen.c \
		$(MESADRVMACH64BUILDDIR)mach64_span.c \
		$(MESADRVMACH64BUILDDIR)mach64_state.c \
		$(MESADRVMACH64BUILDDIR)mach64_tex.c \
		$(MESADRVMACH64BUILDDIR)mach64_texmem.c \
		$(MESADRVMACH64BUILDDIR)mach64_texstate.c \
		$(MESADRVMACH64BUILDDIR)mach64_tris.c \
		$(MESADRVMACH64BUILDDIR)mach64_vb.c

     MACH64OBJS = $(MESADRVMACH64BUILDDIR)mach64_context.o \
		$(MESADRVMACH64BUILDDIR)mach64_dd.o \
		$(MESADRVMACH64BUILDDIR)mach64_ioctl.o \
		$(MESADRVMACH64BUILDDIR)mach64_lock.o \
                $(MESADRVMACH64BUILDDIR)mach64_screen.o \
		$(MESADRVMACH64BUILDDIR)mach64_span.o \
		$(MESADRVMACH64BUILDDIR)mach64_state.o \
		$(MESADRVMACH64BUILDDIR)mach64_tex.o \
		$(MESADRVMACH64BUILDDIR)mach64_texmem.o \
		$(MESADRVMACH64BUILDDIR)mach64_texstate.o \
		$(MESADRVMACH64BUILDDIR)mach64_tris.o \
		$(MESADRVMACH64BUILDDIR)mach64_vb.o

     MACH64UOBJS = $(MESADRVMACH64BUILDDIR)unshared/mach64_context.o \
		$(MESADRVMACH64BUILDDIR)unshared/mach64_dd.o \
		$(MESADRVMACH64BUILDDIR)unshared/mach64_ioctl.o \
		$(MESADRVMACH64BUILDDIR)unshared/mach64_lock.o \
                $(MESADRVMACH64BUILDDIR)unshared/mach64_screen.o \
		$(MESADRVMACH64BUILDDIR)unshared/mach64_span.o \
		$(MESADRVMACH64BUILDDIR)unshared/mach64_state.o \
		$(MESADRVMACH64BUILDDIR)unshared/mach64_tex.o \
		$(MESADRVMACH64BUILDDIR)unshared/mach64_texmem.o \
		$(MESADRVMACH64BUILDDIR)unshared/mach64_texstate.o \
		$(MESADRVMACH64BUILDDIR)unshared/mach64_tris.o \
		$(MESADRVMACH64BUILDDIR)unshared/mach64_vb.o

     MACH64DOBJS = $(MESADRVMACH64BUILDDIR)debugger/mach64_context.o \
		$(MESADRVMACH64BUILDDIR)debugger/mach64_dd.o \
		$(MESADRVMACH64BUILDDIR)debugger/mach64_ioctl.o \
		$(MESADRVMACH64BUILDDIR)debugger/mach64_lock.o \
                $(MESADRVMACH64BUILDDIR)debugger/mach64_screen.o \
		$(MESADRVMACH64BUILDDIR)debugger/mach64_span.o \
		$(MESADRVMACH64BUILDDIR)debugger/mach64_state.o \
		$(MESADRVMACH64BUILDDIR)debugger/mach64_tex.o \
		$(MESADRVMACH64BUILDDIR)debugger/mach64_texmem.o \
		$(MESADRVMACH64BUILDDIR)debugger/mach64_texstate.o \
		$(MESADRVMACH64BUILDDIR)debugger/mach64_tris.o \
		$(MESADRVMACH64BUILDDIR)debugger/mach64_vb.o

     MACH64POBJS = $(MESADRVMACH64BUILDDIR)profiled/mach64_context.o \
		$(MESADRVMACH64BUILDDIR)profiled/mach64_dd.o \
		$(MESADRVMACH64BUILDDIR)profiled/mach64_ioctl.o \
		$(MESADRVMACH64BUILDDIR)profiled/mach64_lock.o \
                $(MESADRVMACH64BUILDDIR)profiled/mach64_screen.o \
		$(MESADRVMACH64BUILDDIR)profiled/mach64_span.o \
		$(MESADRVMACH64BUILDDIR)profiled/mach64_state.o \
		$(MESADRVMACH64BUILDDIR)profiled/mach64_tex.o \
		$(MESADRVMACH64BUILDDIR)profiled/mach64_texmem.o \
		$(MESADRVMACH64BUILDDIR)profiled/mach64_texstate.o \
		$(MESADRVMACH64BUILDDIR)profiled/mach64_tris.o \
		$(MESADRVMACH64BUILDDIR)profiled/mach64_vb.o

#ifdef NeedToLinkMesaSrc
LinkSourceFile(mach64_context.c, $(MESADRVSRCDIR)/mach64)
LinkSourceFile(mach64_dd.c, $(MESADRVSRCDIR)/mach64)
LinkSourceFile(mach64_ioctl.c, $(MESADRVSRCDIR)/mach64)
LinkSourceFile(mach64_lock.c, $(MESADRVSRCDIR)/mach64)
LinkSourceFile(mach64_screen.c, $(MESADRVSRCDIR)/mach64)
LinkSourceFile(mach64_span.c, $(MESADRVSRCDIR)/mach64)
LinkSourceFile(mach64_state.c, $(MESADRVSRCDIR)/mach64)
LinkSourceFile(mach64_tex.c, $(MESADRVSRCDIR)/mach64)
LinkSourceFile(mach64_texmem.c, $(MESADRVSRCDIR)/mach64)
LinkSourceFile(mach64_texstate.c, $(MESADRVSRCDIR)/mach64)
LinkSourceFile(mach64_tris.c, $(MESADRVSRCDIR)/mach64)
LinkSourceFile(mach64_vb.c, $(MESADRVSRCDIR)/mach64)
#endif

