/* $XFree86:  $ */

#ifndef _SAVAGE_COMMON_H
#define _SAVAGE_COMMON_H

#include "xf86drm.h"

/* WARNING: If you change any of these defines, make sure to change
 * the kernel include file as well (savage_drm.h)
 */

/* Driver specific DRM command indices
 * NOTE: these are not OS specific, but they are driver specific
 */
#define DRM_SAVAGE_INIT                   0x00
#define DRM_SAVAGE_BCI_START              0x01
#define DRM_SAVAGE_BCI_STOP               0x02
#define DRM_SAVAGE_BCI_RESET              0x03
#define DRM_SAVAGE_BCI_IDLE               0x04
#define DRM_SAVAGE_RESET                  0x05
#define DRM_SAVAGE_FULLSCREEN             0x06
#define DRM_SAVAGE_SWAP                   0x07
#define DRM_SAVAGE_CLEAR                  0x08
#define DRM_SAVAGE_VERTEX                 0x09
#define DRM_SAVAGE_INDICES                0x0a
#define DRM_SAVAGE_BLIT                   0x0b
#define DRM_SAVAGE_DEPTH                  0x0c
#define DRM_SAVAGE_STIPPLE                0x0d
#define DRM_SAVAGE_UNDEFINED2             0x0e
#define DRM_SAVAGE_INDIRECT               0x0f
#define DRM_SAVAGE_FULLSCREEN             0x10
#define DRM_SAVAGE_MAX_DRM_COMMAND_INDEX  0x39


#define SAVAGE_FRONT	                  0x1
#define SAVAGE_BACK	                  0x2
#define SAVAGE_DEPTH	                  0x4
#define SAVAGE_STENCIL	                  0x8


typedef struct {
   enum {
      DRM_SAVAGE_INIT_BCI     = 0x01,
      DRM_SAVAGE_CLEANUP_BCI  = 0x02
   } func;
   unsigned long sarea_priv_offset;
   int is_pci;
   int agp_size;
   int usec_timeout;

   unsigned int fb_bpp;
   unsigned int front_offset, front_pitch;
   unsigned int back_offset, back_pitch;
   unsigned int depth_bpp;
   unsigned int depth_offset, depth_pitch;

   unsigned long fb_offset;
   unsigned long mmio_offset;
   unsigned long bci_offset;
   unsigned long buffers_offset;
   unsigned long agp_textures_offset;
} drmSavageInit;

typedef struct {
   int flush;
   int idle;
} drmSavageBCIStop;

typedef struct {
   int idx;
   int start;
   int end;
   int discard;
} drmSavageIndirect;

typedef union drmSavageClearR {
        float f[5];
        unsigned int ui[5];
} drmSavageClearRect;

typedef struct drmSavageClearT {
        unsigned int flags;
        unsigned int clear_color;
        unsigned int clear_depth;
        unsigned int color_mask;
        unsigned int depth_mask;   /* misnamed field:  should be stencil */
        drmSavageClearRect *depth_boxes;
} drmSavageClearType;

typedef struct drmSavageFullscreenT {
        enum {
                SAVAGE_INIT_FULLSCREEN    = 0x01,
                SAVAGE_CLEANUP_FULLSCREEN = 0x02
        } func;
} drmSavageFullscreenType;

typedef struct {
        unsigned int *mask;
} drmSavageStipple;

typedef struct {
        unsigned int x;
        unsigned int y;
        unsigned int width;
        unsigned int height;
        const void *data;
} drmSavageTexImage;

typedef struct {
        int offset;
        int pitch;
        int format;
        int width;                      /* Texture image coordinates */
        int height;
        drmSavageTexImage *image;
} drmSavageTexture;


typedef struct {
	int prim;
	int idx;			/* Index of vertex buffer */
	int count;			/* Number of vertices in buffer */
	int discard;			/* Client finished with buffer? */
} drmSavageVertex;



#endif /* _SAVAGE_DRI_H */
