/* xf86drmMach64.c -- User-level interface to Rage Pro DRM device
 * Created: Sun Dec 03 19:07:54 2000 by gareth@valinux.com
 *
 * Copyright 2000 Gareth Hughes
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * GARETH HUGHES BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * Authors:
 *	Gareth Hughes <gareth@valinux.com>
 *      Leif Delgass <ldelgass@retinalburn.net>
 */
/* $XFree86$ */

#ifdef XFree86Server
# include "xf86.h"
# include "xf86_OSproc.h"
# include "xf86_ansic.h"
# define _DRM_MALLOC xalloc
# define _DRM_FREE   xfree
# ifndef XFree86LOADER
#  include <sys/mman.h>
# endif
#else
# include <stdio.h>
# include <stdlib.h>
# include <unistd.h>
# include <string.h>
# include <ctype.h>
# include <fcntl.h>
# include <errno.h>
# include <signal.h>
# include <sys/types.h>
# include <sys/ioctl.h>
# include <sys/mman.h>
# include <sys/time.h>
# ifdef DRM_USE_MALLOC
#  define _DRM_MALLOC malloc
#  define _DRM_FREE   free
extern int xf86InstallSIGIOHandler( int fd, void (*f)(int, void *), void * );
extern int xf86RemoveSIGIOHandler( int fd );
# else
#  include <X11/Xlibint.h>
#  define _DRM_MALLOC Xmalloc
#  define _DRM_FREE   Xfree
# endif
#endif

/* Not all systems have MAP_FAILED defined */
#ifndef MAP_FAILED
#define MAP_FAILED ((void *)-1)
#endif

#ifdef __linux__
#include <sys/sysmacros.h>	/* for makedev() */
#endif
#include "xf86drm.h"
#include "xf86drmMach64.h"
#include "drm.h"

#define MACH64_IDLE_RETRY		16


int drmMach64InitDMA( int fd, drmMach64Init *info )
{
   drm_mach64_init_t init;

   memset( &init, 0, sizeof(drm_mach64_init_t) );

   init.func = MACH64_INIT_DMA;

   init.sarea_priv_offset	= info->sarea_priv_offset;
   init.is_pci			= info->is_pci;
   init.pseudo_dma		= info->pseudo_dma;

   init.fb_bpp			= info->fb_bpp;
   init.front_offset		= info->front_offset;
   init.front_pitch		= info->front_pitch;
   init.back_offset		= info->back_offset;
   init.back_pitch		= info->back_pitch;

   init.depth_bpp		= info->depth_bpp;
   init.depth_offset		= info->depth_offset;
   init.depth_pitch		= info->depth_pitch;

   init.fb_offset		= info->fb_offset;
   init.mmio_offset		= info->mmio_offset;
   init.buffers_offset		= info->buffers_offset;
   init.agp_textures_offset	= info->agp_textures_offset;

   if ( ioctl( fd, DRM_IOCTL_MACH64_INIT, &init ) ) {
      return -errno;
   } else {
      return 0;
   }
}

int drmMach64CleanupDMA( int fd )
{
   drm_mach64_init_t init;

   memset( &init, 0, sizeof(drm_mach64_init_t) );

   init.func = MACH64_CLEANUP_DMA;

   if ( ioctl( fd, DRM_IOCTL_MACH64_INIT, &init ) ) {
      return -errno;
   } else {
      return 0;
   }
}

int drmMach64FlushDMA( int fd )
{
   int ret;

   ret = ioctl( fd, DRM_IOCTL_MACH64_FLUSH, NULL );
  
   if ( ret == 0 ) {
      return 0;
   } else {
      return -errno;
   }
  
}

int drmMach64WaitForIdle( int fd )
{
   int ret, i = 0;

   do {
      ret = ioctl( fd, DRM_IOCTL_MACH64_IDLE, NULL );
   } while ( ret && errno == EBUSY && i++ < MACH64_IDLE_RETRY );

   if ( ret == 0 ) {
      return 0;
   } else {
      return -errno;
   }
}

int drmMach64EngineReset( int fd )
{
   if ( ioctl( fd, DRM_IOCTL_MACH64_RESET, NULL ) ) {
      return -errno;
   } else {
      return 0;
   }
}

int drmMach64SwapBuffers( int fd )
{
   if ( ioctl( fd, DRM_IOCTL_MACH64_SWAP, NULL ) ) {
      return -errno;
   } else {
      return 0;
   }
}

int drmMach64Clear( int fd, unsigned int flags,
		    int x, int y, int w, int h,
		    unsigned int clear_color, unsigned int clear_depth )
{
   drm_mach64_clear_t clear;

   clear.flags = flags;
   clear.x = x;
   clear.y = y;
   clear.w = w;
   clear.h = h;
   clear.clear_color = clear_color;
   clear.clear_depth = clear_depth;

   if ( ioctl( fd, DRM_IOCTL_MACH64_CLEAR, &clear ) < 0 ) {
      return -errno;
   } else {
      return 0;
   }
}

int drmMach64FlushVertexBuffer( int fd, int prim, int index,
			        int count, int discard )
{
   drm_mach64_vertex_t v;

   v.prim = prim;
   v.idx = index;
   v.count = count;
   v.discard = discard;

   if ( ioctl( fd, DRM_IOCTL_MACH64_VERTEX, &v ) < 0 ) {
      return -errno;
   } else {
      return 0;
   }
}

int drmMach64TextureBlit( int fd, int index,
			  int offset, int pitch, int format,
			  int x, int y, int width, int height )
{
   drm_mach64_blit_t blit;

   blit.idx = index;
   blit.offset = offset;
   blit.pitch = pitch;
   blit.format = format;
   blit.x = x;
   blit.y = y;
   blit.width = width;
   blit.height = height;

   if ( ioctl( fd, DRM_IOCTL_MACH64_BLIT, &blit ) < 0 ) {
      return -errno;
   } else {
      return 0;
   }
}


