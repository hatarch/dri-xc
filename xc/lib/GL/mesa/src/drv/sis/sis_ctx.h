/**************************************************************************

Copyright 2000 Silicon Integrated Systems Corp, Inc., HsinChu, Taiwan.
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sub license, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice (including the
next paragraph) shall be included in all copies or substantial portions
of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT.
IN NO EVENT SHALL PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR
ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/
/* $XFree86: xc/lib/GL/mesa/src/drv/sis/sis_ctx.h,v 1.5 2000/09/26 15:56:48 tsi Exp $ */

/*
 * Authors:
 *    Sung-Ching Lin <sclin@sis.com.tw>
 *
 */

#ifndef _sis_ctx_h_
#define _sis_ctx_h_

/* for GLboolean */
#include <GL/gl.h>

#define PCI_CHIP_SIS300		0x0300
#define PCI_CHIP_SIS630		0x6300
#define PCI_CHIP_SIS540		0x5300

#define SIS_STATE_TRIANGLE      1
#define SIS_STATE_LINE          2
#define SIS_STATE_POINT         3

/* for swRenderFlag */
#define SIS_SW_TRIANGLE 0x1
#define SIS_SW_LINE 0x2
#define SIS_SW_POINT 0x4
#define SIS_SW_TEXTURE_DIM 0x8
#define SIS_SW_TEXTURE_OBJ 0x10
#define SIS_SW_TEXTURE_OBJ1 0x20
#define SIS_SW_TEXTURE_ENV 0x100
#define SIS_SW_TEXTURE_ENV1 0x200

#define SIS_SW_TEXTURE (SIS_SW_TEXTURE_DIM | \
                        SIS_SW_TEXTURE_OBJ | SIS_SW_TEXTURE_OBJ1 | \
                        SIS_SW_TEXTURE_ENV | SIS_SW_TEXTURE_ENV1)
#define SIS_SW_ALL (SIS_SW_POINT | SIS_SW_LINE | SIS_SW_TRIANGLE | \
                    SIS_SW_TEXTURE)


#include "mtypes.h"
/*#include "sis_xmesaP.h"*/

#if 0
#define free(x)
#define calloc(x,y) sis_debug_malloc((x)*(y))
extern void *sis_debug_malloc(int x);
#endif

#if defined(SIS_DUMP)
#include "sis_debug.h"
#endif

#if SIS_STEREO
# include "sis_stereo.h"
#else
# define STEREO_OFFSET(v) 0
# define STEREO_SAMPLE(v) do{}while(0)
#endif

#ifdef XFree86Server
# include "resource.h"
# include "windowstr.h"
# include "gcstruct.h"
# include "GL/xf86glx.h"
# include "xf86glx_util.h"
# include "xf86_ansic.h"
# include "xf86_libc.h"
#else
# ifdef GLX_DIRECT_RENDERING
#  include <stdio.h>
#  include <unistd.h>
#  include <stdlib.h>
#  include <string.h>
typedef struct _Box
{
  short x1, y1, x2, y2;
}
BoxRec;
#define NullBox ((BoxPtr)0)
typedef struct _Box *BoxPtr;
# endif
#endif

typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef unsigned int UINT;
typedef int INT;
typedef long LONG;
typedef DWORD *LPDWORD;

/* BitBlt Commands */
#define  Index_SR_Misc_Ctrl11    0x3e
#define CMD0_DD_ENABLE      0x06
#define CMD0_SRC_VIDEO      0x00
#define CMD0_SRC_CPU        0x10
#define CMD0_PAT_FG_COLOR   0x00
#define CMD1_DIR_X_DEC      0x00
#define CMD1_DIR_X_INC      0x01
#define CMD1_DIR_Y_DEC      0x00
#define CMD1_DIR_Y_INC      0x02
#define REG_SRC_ADDR        0x8200
#define REG_CMD0            0x823c

typedef struct
{
  WORD wSrcPitch;
  WORD wDestPitch;
}
_PITCH;
typedef struct
{
  WORD wWidth;
  WORD wHeight;
}
_DIM;
typedef struct
{
  WORD wY;
  WORD wX;
}
_POS;

typedef struct
{
  BYTE cCmd0;
  BYTE cRop;
  BYTE cCmd1;
  BYTE cReserved;
}
_CMD;

typedef struct
{
  WORD wStatus0;
  BYTE cStatus0_BYTE3;
  BYTE cStatus0_BYTE4;
}
_CMDQUESTATUS;

typedef struct
{
  DWORD dwSrcBaseAddr;
  DWORD dwSrcPitch;
  _POS stdwSrcPos;
  _POS stdwDestPos;
  DWORD dwDestBaseAddr;
  WORD wDestPitch;
  WORD wDestHeight;
  _DIM stdwDim;
  DWORD dwFgRopColor;
  DWORD dwBgRopColor;
  DWORD dwSrcHiCKey;
  DWORD dwSrcLoCKey;
  DWORD dwMaskA;
  DWORD dwMaskB;
  DWORD dwClipA;
  DWORD dwClipB;
  _CMD stdwCmd;
  _CMDQUESTATUS stdwCmdQueStatus;
}
ENGPACKET, *LPENGPACKET;

/* Hardware Info */
#include "sis_reg.h"

typedef struct gl_texture_object GLtextureObject;
typedef struct gl_texture_image GLtextureImage;

#define VIDEO_TYPE 0
#define AGP_TYPE 1

typedef struct sis_texure_area
{
  GLbyte *Data;
  GLenum Format;
  void *free;
  GLuint memType;
  GLuint Pitch;
  GLuint Size;
  GLuint texelSize;
  unsigned int hHWContext;

  /* Debug */
  GLuint realSize;
}
SIStextureArea;

/* dirtyFlag */
#define SIS_TEX_ENV 0x1
#define SIS_TEX_IMAGE 0x2	/* image in video memory is stale */
#define SIS_TEX_PARAMETER 0x4
#define SIS_TEX_ALL (SIS_TEX_IMAGE | SIS_TEX_PARAMETER)

typedef struct sis_texobj_area
{
  DWORD dirtyFlag;
  GLboolean valid;
  struct sis_texobj_area *prev, *next;
}
sisTexobjInfo;

typedef struct sis_buffer_private
{
  void *zbFree, *bbFree;

  ENGPACKET *pZClearPacket, *pCbClearPacket;

  ENGPACKET zClearPacket, cbClearPacket;
  
#if SIS_STEREO 
  XMesaImage *pStereoImages[3];
  ENGPACKET *pStereoPackets[3];
  void *stereoFrees[3];  /* stereoFrees[0] is useless */
  
  ENGPACKET stereoPackets[2];
#endif
}
sisBufferInfo;

/* HW capability */
#define SIS_MAX_MIPMAP_LEVEL 11
#define SIS_MAX_TEXTURE_SIZE 2048
#define SIS_MAX_TEXTURES 2

#define SIS_MAX_FRAME_LENGTH 3

DWORD doFPtoFixedNoRound (DWORD dwInValue, int nFraction);

#define Y_FLIP(Y)  (xmesa->xm_buffer->bottom-(Y))

/*
 ** Device dependent context state
 */
typedef struct __GLSiSTextureRec
{
  DWORD hwTextureSet;
  DWORD hwTextureMip;
  DWORD hwTextureClrHigh;
  DWORD hwTextureClrLow;
  DWORD hwTextureBorderColor;

  DWORD texOffset0;
  DWORD texOffset1;
  DWORD texOffset2;
  DWORD texOffset3;
  DWORD texOffset4;
  DWORD texOffset5;
  DWORD texOffset6;
  DWORD texOffset7;
  DWORD texOffset8;
  DWORD texOffset9;
  DWORD texOffset10;
  DWORD texOffset11;

  DWORD texPitch01;
  DWORD texPitch23;
  DWORD texPitch45;
  DWORD texPitch67;
  DWORD texPitch89;
  DWORD texPitch10;
}
__GLSiSTexture;

typedef struct __GLSiSHardwareRec
{
  DWORD hwCapEnable, hwCapEnable2;	/*  Enable Setting */

  DWORD hwOffsetZ, hwZ;		/* Z Setting */

  DWORD hwZBias, hwZMask;	/* Z Setting */

  DWORD hwAlpha;		/* Alpha Setting */

  DWORD hwDstSet, hwDstMask;	/* Destination Setting */

  DWORD hwOffsetDest;		/* Destination Setting */

  DWORD hwLinePattern;		/* Line Setting */

  DWORD hwFog;			/* Fog Setting */

  DWORD hwFogFar, hwFogInverse;	/* Fog Distance setting */

  DWORD hwFogDensity;		/* Fog factor & density */

  DWORD hwStSetting, hwStSetting2;	/* Stencil Setting */

  DWORD hwStOffset;		/* Stencil Setting */

  DWORD hwDstSrcBlend;		/* Blending mode Setting */

  DWORD clipTopBottom;		/* Clip for Top & Bottom */

  DWORD clipLeftRight;		/* Clip for Left & Right */

  struct __GLSiSTextureRec texture[2];

  DWORD hwTexEnvColor;		/* Texture Blending Setting */

  DWORD hwTexBlendClr0;
  DWORD hwTexBlendClr1;
  DWORD hwTexBlendAlpha0;
  DWORD hwTexBlendAlpha1;

}
__GLSiSHardware;


/* Use the templated vertex format:
 */
#define TAG(x) sis##x
#include "tnl_dd/t_dd_vertex.h"
#undef TAG

typedef void (*sis_tri_func)( GLcontext *ctx, 
			      sisVertexPtr v0,
			      sisVertexPtr v1,
			      sisVertexPtr v2 );

typedef void (*sis_line_func)( GLcontext *ctx, 
			       sisVertexPtr v0,
			       sisVertexPtr v1 );

/* Device dependent context state */

typedef struct __GLSiScontextRec
{
  /* This must be first in this structure */
  GLcontext *gc;

  unsigned int virtualX, virtualY;
  unsigned int bytesPerPixel;
  unsigned char *IOBase;
  unsigned char *FbBase;
  unsigned int displayWidth;
  unsigned int pitch;

  /* For Software Renderer */
  GLubyte *swRenderBase;
  GLuint swRenderPitch;
  GLubyte *swZBase;
  GLuint swZPitch;
  GLuint pixelValue;
  GLboolean swForceRender;

   sis_tri_func mmio_tri;
   sis_tri_func mmio_line;

  /* HW RGBA layout */
  unsigned int redMask, greenMask, blueMask, alphaMask;
  unsigned int colorFormat;

  /* Z format */
  unsigned int zFormat;

  /* Clear patterns, 4 bytes */
  unsigned int clearColorPattern;
  unsigned int clearZStencilPattern;

  /* Render Function */
  points_func PointsFunc;
  line_func LineFunc;
  triangle_func TriangleFunc;
  quad_func QuadFunc;
  rect_func RectFunc;

  /* DRM fd */
  int drmSubFD;
  
  /* AGP Memory */
  unsigned int AGPSize;
  unsigned char *AGPBase;
  unsigned int AGPAddr;
  
  /* AGP Command Buffer */
  /* TODO: use Global variables */
  unsigned char *AGPCmdBufBase;
  DWORD AGPCmdBufAddr;
  unsigned int AGPCmdBufSize;
  DWORD *pAGPCmdBufNext;
  GLboolean AGPCmdModeEnabled;
  GLboolean UseAGPCmdMode;

  /* register 0x89F4 */
  DWORD AGPParseSet;

  /* register 0x89F8 */
  DWORD dwPrimitiveSet;

  __GLSiSHardware prev, current;

  DWORD chipVer;
  int Chipset;

  DWORD drawableID;

  /* SGRAM block write */
  GLboolean blockWrite;

  GLuint swRenderFlag;
  GLenum Primitive;
  
  /* Fast Path */
  GLboolean useFastPath;

  DWORD GlobalFlag;

  DWORD rawLockMask;
  DWORD lockMask;

  void (*SwapBuffers)(XMesaBuffer b);

  /* Stereo */
  GLboolean isFullScreen;
  GLboolean useStereo;
  GLboolean stereoEnabled;
  int stereo_drawIndex;
  int stereo_drawSide;
  GLboolean irqEnabled;
      
  int serialNumber;

#if defined(XFree86Server) && defined(XF86DRI)
  void *pDRIContextPriv;
#endif

  GLboolean clearTexCache;

  GLuint TexStates[SIS_MAX_TEXTURES];
  GLuint PrevTexFormat[SIS_MAX_TEXTURES];

  int *CurrentHwcxPtr;
  int *CurrentQueueLenPtr;
  unsigned int *FrameCountPtr;
}
__GLSiScontext;

/* Macros */
#define GET_IOBase(x) ((x)->IOBase)
#define GET_FbBase(x) ((x)->FbBase)
#define GET_AGPBase(x) ((x)->AGPBase)
#define GET_DEPTH(x) ((x)->bytesPerPixel)
#define GET_WIDTH(x) ((x)->displayWidth)
#define GET_PITCH(x) ((x)->pitch)
#define GET_FbPos(hwcx,x,y) (GET_FbBase(hwcx)+(x)*GET_DEPTH(hwcx)\
                             +(y)*GET_PITCH(hwcx))

#define GET_ColorFormat(x) ((x)->colorFormat)

#define GET_RMASK(x) ((x)->redMask)
#define GET_GMASK(x) ((x)->greenMask)
#define GET_BMASK(x) ((x)->blueMask)
#define GET_AMASK(x) ((x)->alphaMask)

/* update to hwcx->prev */
extern void sis_update_drawable_state (GLcontext * ctx);

/* update to hw */
extern void sis_update_texture_state (__GLSiScontext * hwcx);
extern void sis_update_render_state (__GLSiScontext * hwcx, GLuint stateType);
extern void sis_validate_all_state (__GLSiScontext * hwcx);

extern void sis_set_scissor (GLcontext * gc);

/* AGP */
void sis_StartAGP (GLcontext * ctx);
void sis_FlushAGP (GLcontext * ctx);
extern float *AGP_CurrentPtr;

/* DRM FD */
extern int gDRMSubFD;

void sis_fatal_error (void);


/* Lock the hardware and validate our state.  
 */
#define LOCK_HARDWARE( imesa )				\
  do {							\
    char __ret=0;					\
    DRM_CAS(imesa->driHwLock, imesa->hHWContext,	\
	    (DRM_LOCK_HELD|imesa->hHWContext), __ret);	\
    if (__ret)						\
        i810GetLock( imesa, 0 );			\
  } while (0)



/* Release the kernel lock.
 */
#define UNLOCK_HARDWARE(imesa)					\
    DRM_UNLOCK(imesa->driFd, imesa->driHwLock, imesa->hHWContext);	


#endif
