/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/i810/i810_dri.h,v 1.1 1999/08/29 12:21:03 dawes Exp $ */

#ifndef _I810_DRI_
#define _I810_DRI_

#include <xf86drm.h>

#define I810_MAX_DRAWABLES 256


typedef struct {
   drmHandle regs;
   drmSize regsSize;
   drmAddress regsMap;
   int deviceID;
   int width;
   int height;
   int mem;
   int cpp;
   int bitsPerPixel;
   int fbOffset;
   int fbStride;

   int backOffset;
   int depthOffset;

   int auxPitch;
   int auxPitchBits;

   int textureOffset;
   int textureSize;

   /* For non-dma direct rendering.
    */
   int ringOffset;
   int ringSize;

   drmBufMapPtr drmBufs;
   int irq;

} I810DRIRec, *I810DRIPtr;



/* Each region is a minimum of 64k, and there are at most 128 of them.
 */
#define I810_MIN_TEX_REGION_SIZE 32768
#define I810_NR_TEX_REGIONS 128



/* When a context looses hardware state it must check to see if its
 * currently bound textures occupy a region of texture space which has
 * been modified by another context.  If so, they must be re-uploaded
 * and the region ownership modified.  
 *
 * When binding a texture thought to be resident, the same tests must 
 * be made.
 *
 * When uploading an already bound texture, it is probably easiest to
 * return it to the same region of memory.  This preserves the
 * illusion of state only changing when GL state changes.  However,
 * this is likely to provoke some trashing if two contexts 'stick to
 * their guns' in this way.  The alternative is to perform a search for 
 * not-very-recently used texture memory.
 *
 *
 * Texture age is managed by a single bit per texture region
 * maintained in 'texRegionAge'.  Every once in a while (perhaps on
 * texture binds and context swaps), the active client will clear the
 * bit in 'texRegionAge' pointed to by 'texRegionAgeHead'.
 * Additionally, it will set the bits corresponding to all the texture
 * regions of currently bound textures, indicating they have
 * been recently used.  
 *
 * To find texture memory which is unused or not recently used, walk
 * the bit list looking for zeros.  If that fails, increment the head
 * by the minimum necessary number of bits and take those regions.
 */
typedef struct {
   int ringOwner;		             /* not used */
   int ctxOwner;		             /* last context to upload state */
   int texOwner;		             /* last context to touch texture */
   int texRegionOwner[I810_NR_TEX_REGIONS];  /* last context to touch region */
   int texRegionAge[I810_NR_TEX_REGIONS/32]; /* one bit of age */
   int texRegionAgeHead;	             /* age bits cleared circularly,
					      * according to lower bits of
					      * this counter.
					      */


} I810SAREAPriv;


typedef struct {
  /* Nothing here yet */
  int dummy;
} I810ConfigPrivRec, *I810ConfigPrivPtr;

typedef struct {
  /* Nothing here yet */
  int dummy;
} I810DRIContextRec, *I810DRIContextPtr;


#endif
