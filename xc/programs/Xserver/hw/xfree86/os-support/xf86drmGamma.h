#ifndef __XF86DRI_GAMMA_H__
#define __XF86DRI_GAMMA_H__

/*
 * WARNING: If you change any of these defines, make sure to change
 * the kernel include file as well (gamma_drm.h)
 */

typedef struct {
   int sarea_priv_offset;

#if 0
   int chipset;
   int sgram;

   unsigned int maccess;

   unsigned int fb_cpp;
   unsigned int front_offset, front_pitch;
   unsigned int back_offset, back_pitch;

   unsigned int depth_cpp;
   unsigned int depth_offset, depth_pitch;

   unsigned int texture_offset[2];
   unsigned int texture_size[2];

   unsigned int fb_offset;
   unsigned int mmio_offset;
   unsigned int status_offset;
   unsigned int warp_offset;
   unsigned int primary_offset;
#endif
   unsigned int buffers_offset;
} drmGAMMAInit;

extern int drmGAMMAInitDMA( int fd, drmGAMMAInit *info );
extern int drmGAMMACleanupDMA( int fd );

#if 0
extern int drmMGAFlushDMA( int fd, drmLockFlags flags );

extern int drmMGAEngineReset( int fd );

extern int drmMGAFullScreen( int fd, int enable );

extern int drmMGASwapBuffers( int fd );
extern int drmMGAClear( int fd, unsigned int flags,
			unsigned int clear_color, unsigned int clear_depth,
			unsigned int color_mask, unsigned int depth_mask );

extern int drmMGAFlushVertexBuffer( int fd, int index, int used, int discard );
extern int drmMGAFlushIndices( int fd, int index,
			       int start, int end, int discard );

extern int drmMGATextureLoad( int fd, int index,
			      unsigned int dstorg, unsigned int length );

extern int drmMGAAgpBlit( int fd, unsigned int planemask,
			  unsigned int src, int src_pitch,
			  unsigned int dst, int dst_pitch,
			  int delta_sx, int delta_sy,
			  int delta_dx, int delta_dy,
			  int height, int ydir );
#endif

#endif
