XCOMM $XFree86$

#ifndef MesaSPARCBuildDir
#define MesaSPARCBuildDir $(GLXLIBSRC)/mesa/src/SPARC/
#endif

MESASPARCBUILDDIR = MesaSPARCBuildDir

MESA_SPARC_SRCS = $(MESASPARCBUILDDIR)sparc.c \
		  $(MESASPARCBUILDDIR)xform.S \
		  $(MESASPARCBUILDDIR)clip.S \
		  $(MESASPARCBUILDDIR)misc.S \
		  $(MESASPARCBUILDDIR)glapi_sparc.S

#ifdef NeedToLinkMesaSrc
LinkSourceFile(sparc.h, $(MESASRCDIR)/src/SPARC)
LinkSourceFile(sparc.c, $(MESASRCDIR)/src/SPARC)
LinkSourceFile(xform.S, $(MESASRCDIR)/src/SPARC)
LinkSourceFile(clip.S, $(MESASRCDIR)/src/SPARC)
LinkSourceFile(misc.S, $(MESASRCDIR)/src/SPARC)
LinkSourceFile(glapi_sparc.S, $(MESASRCDIR)/src/SPARC)
LinkSourceFile(sparc_matrix.h, $(MESASRCDIR)/src/SPARC)
#endif

MESA_SPARC_OBJS = $(MESASPARCBUILDDIR)sparc.o \
		  $(MESASPARCBUILDDIR)xform.o \
		  $(MESASPARCBUILDDIR)clip.o \
		  $(MESASPARCBUILDDIR)misc.o \
		  $(MESASPARCBUILDDIR)glapi_sparc.o

#if DoSharedLib
MESA_SPARC_UOBJS = $(MESASPARCBUILDDIR)unshared/sparc.o \
		   $(MESASPARCBUILDDIR)xform.o \
		   $(MESASPARCBUILDDIR)clip.o \
		   $(MESASPARCBUILDDIR)misc.o \
		   $(MESASPARCBUILDDIR)glapi_sparc.o
#else
MESA_SPARC_UOBJS = $(MESA_SPARC_OBJS)
#endif

MESA_SPARC_DOBJS = $(MESASPARCBUILDDIR)debugger/sparc.o \
		   $(MESASPARCBUILDDIR)xform.o \
		   $(MESASPARCBUILDDIR)clip.o \
		   $(MESASPARCBUILDDIR)misc.o \
		   $(MESASPARCBUILDDIR)glapi_sparc.o

MESA_SPARC_POBJS = $(MESAX86BUILDDIR)profiled/sparc.o \
		   $(MESAX86BUILDDIR)xform.o \
		   $(MESAX86BUILDDIR)clip.o \
		   $(MESAX86BUILDDIR)misc.o \
		   $(MESAX86BUILDDIR)glapi_sparc.o

MESA_SPARC_DEFS = -DUSE_SPARC_ASM

MESA_ASM_SRCS = $(MESA_SPARC_SRCS)

MESA_ASM_OBJS = $(MESA_SPARC_OBJS)

MESA_ASM_UOBJS = $(MESA_SPARC_UOBJS)

MESA_ASM_DOBJS = $(MESA_SPARC_DOBJS)

MESA_ASM_POBJS = $(MESA_SPARC_POBJS)

MESA_ASM_DEFINES = $(MESA_SPARC_DEFS)

