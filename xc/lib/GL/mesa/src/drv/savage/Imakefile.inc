XCOMM $XFree86: xc/lib/GL/mesa/src/drv/savage/Imakefile.inc 2001/10/29  $

#ifndef MesaDrvSrcDir
#define MesaDrvSrcDir $(GLXLIBSRC)/mesa/src/drv
#endif

MESADRVSRCDIR = MesaDrvSrcDir

#ifndef MesaDrvSAVAGEBuildDir
#define MesaDrvSAVAGEBuildDir /**/
#endif
MESADRVSAVAGEBUILDDIR = MesaDrvSAVAGEBuildDir

#if Malloc0ReturnsNull
ALLOC_DEFINES = -DMALLOC_0_RETURNS_NULL
#endif

#if BuildXF86DRI
  DRI_DEFINES = GlxDefines
 DRI_INCLUDES = -I$(GLXLIBSRC)/dri -I$(GLXLIBSRC)/glx \
		-I$(INCLUDESRC) -I$(INCLUDESRC)/GL \
		-I$(GLXLIBSRC)/mesa/dri \
		-I$(SERVERSRC)/GL/dri \
		-I$(XF86OSSRC) \
		-I$(XF86DRIVERSRC)/savage \
		-I$(GLXLIBSRC)/dri/drm
#endif

MESA_INCLUDES = -I$(MESASRCDIR)/src -I$(MESADRVSRCDIR)/common \
		-I$(MESADRVSRCDIR)/savage
   X_INCLUDES = -I$(XINCLUDESRC) -I$(EXTINCSRC)

     SAVAGESRCS = $(MESADRVSAVAGEBUILDDIR)savage_xmesa.c \
		$(MESADRVSAVAGEBUILDDIR)savagedd.c \
		$(MESADRVSAVAGEBUILDDIR)savagepipeline.c \
		$(MESADRVSAVAGEBUILDDIR)savagespan.c \
		$(MESADRVSAVAGEBUILDDIR)savagestate.c \
		$(MESADRVSAVAGEBUILDDIR)savagetex.c \
		$(MESADRVSAVAGEBUILDDIR)savagetris.c \
		$(MESADRVSAVAGEBUILDDIR)savagevb.c \
		$(MESADRVSAVAGEBUILDDIR)savagefastpath.c \
		$(MESADRVSAVAGEBUILDDIR)savageioctl.c \
		$(MESADRVSAVAGEBUILDDIR)savagedma.c 
		

     SAVAGEOBJS = $(MESADRVSAVAGEBUILDDIR)savage_xmesa.o \
		$(MESADRVSAVAGEBUILDDIR)savagedd.o \
		$(MESADRVSAVAGEBUILDDIR)savagepipeline.o \
		$(MESADRVSAVAGEBUILDDIR)savagespan.o \
		$(MESADRVSAVAGEBUILDDIR)savagestate.o \
		$(MESADRVSAVAGEBUILDDIR)savagetex.o \
		$(MESADRVSAVAGEBUILDDIR)savagetris.o \
		$(MESADRVSAVAGEBUILDDIR)savagevb.o \
		$(MESADRVSAVAGEBUILDDIR)savagefastpath.o \
		$(MESADRVSAVAGEBUILDDIR)savageioctl.o \
		$(MESADRVSAVAGEBUILDDIR)savagedma.o

     SAVAGEUOBJS = $(MESADRVSAVAGEBUILDDIR)unshared/savage_xmesa.o \
		$(MESADRVSAVAGEBUILDDIR)unshared/savagedd.o \
		$(MESADRVSAVAGEBUILDDIR)unshared/savagepipeline.o \
		$(MESADRVSAVAGEBUILDDIR)unshared/savagespan.o \
		$(MESADRVSAVAGEBUILDDIR)unshared/savagestate.o \
		$(MESADRVSAVAGEBUILDDIR)unshared/savagetex.o \
		$(MESADRVSAVAGEBUILDDIR)unshared/savagetris.o \
		$(MESADRVSAVAGEBUILDDIR)unshared/savagevb.o \
		$(MESADRVSAVAGEBUILDDIR)unshared/savagefastpath.o \
		$(MESADRVSAVAGEBUILDDIR)unshared/savageioctl.o \
		$(MESADRVSAVAGEBUILDDIR)unshared/savagedma.o

     SAVAGEDOBJS = $(MESADRVSAVAGEBUILDDIR)debugger/savage_xmesa.o \
		$(MESADRVSAVAGEBUILDDIR)debugger/savagedd.o \
		$(MESADRVSAVAGEBUILDDIR)debugger/savagepipeline.o \
		$(MESADRVSAVAGEBUILDDIR)debugger/savagespan.o \
		$(MESADRVSAVAGEBUILDDIR)debugger/savagestate.o \
		$(MESADRVSAVAGEBUILDDIR)debugger/savagetex.o \
		$(MESADRVSAVAGEBUILDDIR)debugger/savagetris.o \
		$(MESADRVSAVAGEBUILDDIR)debugger/savagevb.o \
		$(MESADRVSAVAGEBUILDDIR)debugger/savagefastpath.o \
		$(MESADRVSAVAGEBUILDDIR)debugger/savageioctl.o \
		$(MESADRVSAVAGEBUILDDIR)debugger/savagedma.o

     SAVAGEPOBJS = $(MESADRVSAVAGEBUILDDIR)profiled/savage_xmesa.o \
		$(MESADRVSAVAGEBUILDDIR)profiled/savagedd.o \
		$(MESADRVSAVAGEBUILDDIR)profiled/savagepipeline.o \
		$(MESADRVSAVAGEBUILDDIR)profiled/savagespan.o \
		$(MESADRVSAVAGEBUILDDIR)profiled/savagestate.o \
		$(MESADRVSAVAGEBUILDDIR)profiled/savagetex.o \
		$(MESADRVSAVAGEBUILDDIR)profiled/savagetris.o \
		$(MESADRVSAVAGEBUILDDIR)profiled/savagevb.o \
		$(MESADRVSAVAGEBUILDDIR)profiled/savagefastpath.o \
		$(MESADRVSAVAGEBUILDDIR)profiled/savageioctl.o \
		$(MESADRVSAVAGEBUILDDIR)profiled/savagedma.o

#ifdef NeedToLinkMesaSrc
LinkSourceFile(savage_xmesa.c, $(MESADRVSRCDIR)/savage)
LinkSourceFile(savagedd.c, $(MESADRVSRCDIR)/savage)
LinkSourceFile(savagepipeline.c, $(MESADRVSRCDIR)/savage)
LinkSourceFile(savagespan.c, $(MESADRVSRCDIR)/savage)
LinkSourceFile(savagestate.c, $(MESADRVSRCDIR)/savage)
LinkSourceFile(savagetex.c, $(MESADRVSRCDIR)/savage)
LinkSourceFile(savagetris.c, $(MESADRVSRCDIR)/savage)
LinkSourceFile(savagevb.c, $(MESADRVSRCDIR)/savage)
LinkSourceFile(savagefastpath.c, $(MESADRVSRCDIR)/savage)
LinkSourceFile(savageioctl.c, $(MESADRVSRCDIR)/savage)
LinkSourceFile(savagedma.c, $(MESADRVSRCDIR)/savage)
#endif

