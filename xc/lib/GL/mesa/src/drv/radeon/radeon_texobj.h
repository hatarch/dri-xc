/* $XFree86$ */
/**************************************************************************

Copyright 2000 ATI Technologies Inc., Ontario, Canada, and
               VA Linux Systems Inc., Fremont, California.

All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
on the rights to use, copy, modify, merge, publish, distribute, sub
license, and/or sell copies of the Software, and to permit persons to whom
the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. IN NO EVENT SHALL
ATI, VA LINUX SYSTEMS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <martin@valinux.com>
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef _RADEON_TEXOBJ_H_
#define _RADEON_TEXOBJ_H_

#include "radeon_sarea.h"
#include "mm.h"

/* Individual texture image information */
typedef struct {
    GLuint offset;	/* Offset into locally shared texture space (i.e.,
			   relative to bufAddr (below) */
    GLuint width;	/* Width of texture image */
    GLuint height;	/* Height of texture image */
} radeonTexImage;

typedef struct radeon_tex_obj radeonTexObj, *radeonTexObjPtr;

/* Texture object in locally shared texture space */
struct radeon_tex_obj {
   radeonTexObjPtr	next, prev;

   struct gl_texture_object *tObj;	/* Mesa texture object */

   PMemBlock		memBlock;	/* Memory block containing texture */
   unsigned char	*bufAddr;	/* Offset to start of locally
					   shared texture block */

   CARD32		dirty_images;	/* Flags for whether or not
					   images need to be uploaded to
					   local or AGP texture space */

   GLint		bound;		/* Texture unit currently bound to */
   GLint		heap;		/* Texture heap currently stored in */
   radeonTexImage	image[RADEON_TEX_MAXLEVELS]; /* Image data for all
						      mipmap levels */

   GLint		totalSize;	/* Total size of the texture
					   including all mipmap levels */
   GLuint		internFormat;	/* Internal GL format used to store
					   texture on card */
   CARD32		textureFormat;	/* Actual hardware format */
   GLint		texelBytes;	/* Number of bytes per texel */

   radeon_texture_regs_t setup;		/* Setup regs for texture */
};

#endif /* _RADEON_TEXOBJ_H_ */
