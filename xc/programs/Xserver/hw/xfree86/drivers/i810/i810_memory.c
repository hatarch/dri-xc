/**************************************************************************

Copyright 1998-1999 Precision Insight, Inc., Cedar Park, Texas.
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

/*
 * Authors:
 *   Keith Whitwell <keithw@precisioninsight.com>
 *
 * $PI$
 */


#include "X.h"
#include "input.h"
#include "screenint.h"
#include "compiler.h"
#include "xf86.h"
#include "xf86Priv.h"
#include "xf86_OSlib.h"

/*  #include "xf86_ansic.h" */

#include "i810.h"
#include "i810_reg.h"

#include <linux/agpgart.h>

int I810AllocLow( I810MemRange *result, I810MemRange *pool, int size )
{
   if (size > pool->Size) return 0;

   pool->Size -= size;
   result->Size = size;
   result->Start = pool->Start;
   result->End = pool->Start += size;
   return 1;
}


int I810AllocHigh( I810MemRange *result, I810MemRange *pool, int size )
{
   if (size > pool->Size) return 0;

   pool->Size -= size;
   result->Size = size;
   result->End = pool->End;
   result->Start = pool->End -= size;
   return 1;
}


#define XCONFIG_PROBED "()"
#define NAME "i810"

extern int xf86open(const char *path, int flags, ...);
extern int xf86close(int fd );
extern int xf86ioctl(int fd, unsigned long request, pointer argp);
extern int xf86errno;


int I810AllocateGARTMemory( ScrnInfoPtr pScrn ) 
{
   struct _agp_info agpinf;
   struct _agp_bind bind;
   struct _agp_allocate alloc;
   int pages = pScrn->videoRam / 4; 
   I810Ptr pI810 = I810PTR(pScrn);

   pI810->gartfd = xf86open("/dev/agpgart", O_RDWR, 0);

   if (pI810->gartfd == -1) {	
      ErrorF("%s %s: unable to open /dev/agpgart\n", 
	     XCONFIG_PROBED, NAME);
      return FALSE;
   }

   if (xf86ioctl(pI810->gartfd, AGPIOC_ACQUIRE, 0) != 0) {
      ErrorF("%s %s: AGPIOC_ACQUIRE failed\n", 
	     XCONFIG_PROBED, NAME);
      return FALSE;
   }

   if (xf86ioctl(pI810->gartfd, AGPIOC_INFO, &agpinf) != 0) {
      ErrorF("%s %s: error doing xf86ioctl(GARTIOCINFO)\n", 
	     XCONFIG_PROBED, NAME);
      return FALSE;
   }


   /* Dcache - half the speed of normal ram, so not really useful for
    * a 2d server.  Don't bother reporting its presence.  This is
    * mapped in addition to the requested amount of system ram.
    */
#if 0
   if () {
      pI810->DcacheMem.Start = gartinf.num_of_slots * 4096;
      pI810->DcacheMem.Size = gartinf.num_dcache_slots * 4096;
      pI810->DcacheMem.End = pI810->DcacheMem.Start + pI810->DcacheMem.Size;
   } 
#endif
   

   /* Treat the gart like video memory - we assume we own all that is
    * there, so ignore EBUSY errors.  Don't try to remove it on
    * failure, either, as other X server may be using it.
    */
   alloc.pg_count = pages;
   alloc.type = 0;

   ErrorF("Calling AGPIOC_ALLOCATE, pages: %d\n", pages);

   if (xf86ioctl(pI810->gartfd, AGPIOC_ALLOCATE, &alloc) != 0) {
      ErrorF("%s %s: GART: allocation of %d pages failed\n", 
	     XCONFIG_PROBED, NAME, pages);
      return FALSE;
   }	

   bind.pg_start = 0;
   bind.key = alloc.key;

   if (xf86ioctl(pI810->gartfd, AGPIOC_BIND, &bind) != 0) {
      ErrorF("%s %s: GART: allocation of %d pages failed\n", 
	     XCONFIG_PROBED, NAME, pages);
      return FALSE;
   }	


   pI810->SysMem.Start = 0;
   pI810->SysMem.Size = pages * 4096;
   pI810->SysMem.End = pages * 4096;

   pI810->SavedSysMem = pI810->SysMem;

   return TRUE;
}



void I810FreeGARTMemory( ScrnInfoPtr pScrn ) 
{
   I810Ptr pI810 = I810PTR(pScrn);

   if (pI810->gartfd != -1) {
      xf86close( pI810->gartfd );
      pI810->gartfd = -1;
   }
}


/* Need to add this to new agpgart as a device-specific xf86ioctl, or
 * perhaps a special ioctl to alloc a page *and* return a physical
 * address in system ram.
 */
unsigned long I810LocalToPhysical( ScrnInfoPtr pScrn, unsigned long local )
{
   return 0;			/* no hardware cursor */
}


