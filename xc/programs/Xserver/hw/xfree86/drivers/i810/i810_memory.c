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

#include "i810.h"
#include "i810_reg.h"

#include <agpgart.h>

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




/* This communicates with the 'old' agpgart.o module, which was never
 * part of the standard kernel, but which shipped with the XFree86 3.3
 * server.  There is a rewritten version of that driver in the current
 * 2.3 kernels - we talk to that module via the DRI.  So currently, the
 * choices are - 
 *   2.2-early 2.3 kernels - use the old i810AgpGart module
 *   2.3-2.4 kernels - use the DRM to talk to the new agpgart module.
 *
 * It may be useful to add an interface to talk to the new agpgart
 * without the drm, but perhaps that should happen only once this
 * interface is retired:
 */
#ifndef XF86DRI


#define XCONFIG_PROBED "()"
#define NAME "i810"


int I810AllocateGARTMemory( ScrnInfoPtr pScrn ) 
{
   struct stat sb;
   struct gart_info gartinf;
   int i, pages = pScrn->videoRam / 4; 
   I810Ptr pI810 = I810PTR(pScrn);


   if (stat("/dev/agpgart", &sb) != 0) {
      ErrorF("%s %s: Stat failed on /dev/agpgart: %s\n", 
	     XCONFIG_PROBED, NAME, 
	     sys_errlist[errno]);
      return FALSE;
   }

   pI810->gartfd = open("/dev/agpgart", O_RDWR);

   if (pI810->gartfd == -1) {	
      ErrorF("%s %s: unable to open /dev/agpgart: %s\n", 
	     XCONFIG_PROBED, NAME, 
	     sys_errlist[errno]);
      return FALSE;
   }

   if (ioctl(pI810->gartfd, GARTIOCINFO, &gartinf) != 0) {
      ErrorF("%s %s: error doing ioctl(GARTIOCINFO): %s\n", 
	     XCONFIG_PROBED, NAME, 
	     sys_errlist[errno]);
      return FALSE;
   }

   /* Dcache - half the speed of normal ram, so not really useful for
    * a 2d server.  Don't bother reporting its presence.  This is
    * mapped in addition to the requested amount of system ram.
    */
   if (gartinf.num_dcache_slots) {
      pI810->DcacheMem.Start = gartinf.num_of_slots * 4096;
      pI810->DcacheMem.Size = gartinf.num_dcache_slots * 4096;
      pI810->DcacheMem.End = pI810->DcacheMem.Start + pI810->DcacheMem.Size;
   }
   

   /* Treat the gart like video memory - we assume we own all that is
    * there, so ignore EBUSY errors.  Don't try to remove it on
    * failure, either, as other X server may be using it.
    */
   for (i = 0; i < pages; i++) 
      if (ioctl(pI810->gartfd, GARTIOCINSERT, &i) != 0) {
	 if (errno != EBUSY) 
	 {	
	    perror("gart insert");
	    ErrorF("%s %s: GART: allocation of %d pages failed at page %d\n", 
		   XCONFIG_PROBED, NAME, pages, i);
	    return FALSE;
	 }	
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
      close( pI810->gartfd );
      pI810->gartfd = -1;
   }
}

unsigned long I810LocalToPhysical( ScrnInfoPtr pScrn, unsigned long local )
{
   I810Ptr pI810 = I810PTR(pScrn);
   struct gart_pge_info gart_pg_inf;

   gart_pg_inf.index = (local + 4095) / 4096;

   if (ioctl(pI810->gartfd, GARTIOCPGINFO, &gart_pg_inf) != 0) {
      ErrorF("%s %s: error doing ioctl(GARTIOCINFO, %x): %s\n", 
	     XCONFIG_PROBED, NAME, gart_pg_inf.index,
	     sys_errlist[errno]);
      return 0;
   }

   ErrorF( "local: 0x%lx physical 0x%lx\n", local, 
	   gart_pg_inf.physical + (local & 4095));

   return gart_pg_inf.physical + (local & 4095);
}

#else 

/* Need to add this to new agpgart as a device-specific ioctl, or
 * perhaps a special ioctl to alloc a page *and* return a physical
 * address in system ram.
 */
unsigned long I810LocalToPhysical( ScrnInfoPtr pScrn, unsigned long local )
{
   return 0;			/* no hardware cursor */
}

#endif

