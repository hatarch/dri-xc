#include <stdio.h>


#include "types.h"
#include "pb.h"
#include "dd.h"

#include "mm.h"
#include "mgalib.h"
#include "mgadd.h"
#include "mgastate.h"
#include "mgadepth.h"
#include "mgatex.h"
#include "mgalog.h"
#include "mgavb.h"
#include "mgatris.h"
#include "mgabuffers.h"


#include "drm.h"
#include <sys/ioctl.h>

static void mga_iload_dma_ioctl(mgaContextPtr mmesa,
				int x1, int y1, int x2, int y2, 
				unsigned long dest, unsigned int maccess)
{
   int retcode;
   drm_mga_iload_t iload;
   drmBufPtr buf = mmesa->iload_buffer;
   
   iload.idx = buf->idx;
   iload.destOrg = dest;	
   iload.mAccess = maccess;
   iload.pitch = x2 - x1;
   iload.texture.x1 = x1;
   iload.texture.y1 = y1;
   iload.texture.x2 = x2;
   iload.texture.y2 = y2;

   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "DRM_IOCTL_MGA_ILOAD idx %d dst %x maccess %x %d,%d-%d,%d\n",
	   iload.idx, iload.destOrg, iload.mAccess, 
	   iload.texture.x1,
	   iload.texture.y1,
	   iload.texture.x2,
	   iload.texture.y2);
	   
   
   if ((retcode = ioctl(mmesa->driFd, DRM_IOCTL_MGA_ILOAD, &iload))) {
      printf("send iload retcode = %d\n", retcode);
      exit(1);
   }

   mmesa->iload_buffer = 0;
   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "finished iload dma put\n");
}




static drmBufPtr mga_get_buffer_ioctl( mgaContextPtr mmesa )
{
   int idx = 0;
   int size = 0;
   drmDMAReq dma;
   int retcode;
   drmBufPtr buf;
   
   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr,  "Getting dma buffer\n");
   
   dma.context = mmesa->hHWContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = 0;
   dma.request_count = 1;
   dma.request_size = MGA_DMA_BUF_SZ;
   dma.request_list = &idx;
   dma.request_sizes = &size;
   dma.granted_count = 0;


   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "drmDMA (get) ctx %d count %d size 0x%x\n",
	   dma.context, dma.request_count, 
	   dma.request_size);

/*     ioctl(mmesa->driFd, DRM_IOCTL_MGA_FLUSH); */


   while (1) {
      retcode = drmDMA(mmesa->driFd, &dma);

      if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	 fprintf(stderr, "retcode %d sz %d idx %d count %d\n", 
		 retcode,
		 dma.request_sizes[0],
		 dma.request_list[0],
		 dma.granted_count);

      if (retcode == 0 && 
	  dma.request_list[0] && 
	  dma.request_sizes[0] &&
	  dma.granted_count) 
	 break;

/*        if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL) */
	 fprintf(stderr, "\n\nflush");

      ioctl(mmesa->driFd, DRM_IOCTL_MGA_FLUSH);
   }

   buf = &(mmesa->mgaScreen->bufs->list[idx]);
   buf->used = 0;

   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, 
	   "drmDMA (get) returns size[0] 0x%x idx[0] %d\n"
	   "dma_buffer now: buf idx: %d size: %d used: %d\n",
	   dma.request_sizes[0], dma.request_list[0],
	   buf->idx, buf->total,
	   buf->used);

   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "finished getbuffer\n");

   return buf;
}




GLbitfield mgaClear( GLcontext *ctx, GLbitfield mask, GLboolean all,
		     GLint cx, GLint cy, GLint cw, GLint ch ) 
{
	mgaContextPtr mmesa = MGA_CONTEXT( ctx );
	__DRIdrawablePrivate *dPriv = mmesa->driDrawable;
	drm_mga_clear_t clear;
	int retcode;
	int i;
	static int nrclears;

	clear.flags = 0;
	clear.clear_color = mmesa->ClearColor;
	clear.clear_depth = (mgaUI32) (ctx->Depth.Clear * DEPTH_SCALE);

	FLUSH_BATCH( mmesa );

	if (mask & GL_COLOR_BUFFER_BIT) {
		if (ctx->Color.DriverDrawBuffer == GL_FRONT_LEFT) {
			clear.flags |= MGA_FRONT;
			mask &= ~GL_COLOR_BUFFER_BIT;
		} else if (ctx->Color.DriverDrawBuffer == GL_BACK_LEFT) {
			clear.flags |= MGA_BACK;
			mask &= ~GL_COLOR_BUFFER_BIT;
		}
	}

	if ((mask & GL_DEPTH_BUFFER_BIT) && ctx->Depth.Mask) {
		clear.flags |= MGA_DEPTH;
		mask &= ~GL_DEPTH_BUFFER_BIT;
	}

	if (!clear.flags)
		return mask;

	LOCK_HARDWARE( mmesa );

	if (mmesa->dirty_cliprects)
	   mgaUpdateRects( mmesa, (MGA_FRONT|MGA_BACK));

	/* flip top to bottom */
	cy = dPriv->h-cy-ch;
	cx += mmesa->drawX;
	cy += mmesa->drawY;

      if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	fprintf(stderr, "Clear, bufs %x nbox %d\n", 
		(int)clear.flags, (int)mmesa->numClipRects);

	for (i = 0 ; i < mmesa->numClipRects ; ) { 	 

		/* Use the cliprects for the current draw buffer
		 */
		int nr = MIN2(i + MGA_NR_SAREA_CLIPRECTS, mmesa->numClipRects);
		XF86DRIClipRectRec *box = mmesa->pClipRects;	 
		xf86drmClipRectRec *b = mmesa->sarea->boxes;
		mmesa->sarea->nbox = nr - i;


		/* Bogus getbuffer - fix me.
		 */
		clear.idx = -1;

		if (!all) {
			for ( ; i < nr ; i++) {
				GLint x = box[i].x1;
				GLint y = box[i].y1;
				GLint w = box[i].x2 - x;
				GLint h = box[i].y2 - y;

				if (x < cx) w -= cx - x, x = cx; 
				if (y < cy) h -= cy - y, y = cy;
				if (x + w > cx + cw) w = cx + cw - x;
				if (y + h > cy + ch) h = cy + ch - y;
				if (w <= 0) continue;
				if (h <= 0) continue;

				b->x1 = x;
				b->y1 = y;
				b->x2 = x + w;
				b->y2 = y + h;
				b++;
			}
		} else {
			for ( ; i < nr ; i++) 
				*b++ = *(xf86drmClipRectRec *)&box[i];
		}



		if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
		fprintf(stderr, 
			"DRM_IOCTL_MGA_CLEAR flag 0x%x color %x depth %x nbox %d\n",
			clear.flags, clear.clear_color, 
			clear.clear_depth, mmesa->sarea->nbox);
		
/*  		for (i = 0 ; i < mmesa->sarea->nbox ; i++) */
/*  		   fprintf(stderr, "\tbox %d: %d,%d-%d,%d\n", */
/*  			   i,  */
/*  			   mmesa->sarea->boxes[i].x1, */
/*  			   mmesa->sarea->boxes[i].y1, */
/*  			   mmesa->sarea->boxes[i].x2, */
/*  			   mmesa->sarea->boxes[i].y2); */


		retcode = ioctl(mmesa->driFd, DRM_IOCTL_MGA_CLEAR, &clear);
		if (retcode) {
		   printf("send clear retcode = %d\n", retcode);
		   exit(1);
		}
		if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
		   fprintf(stderr, "finished clear %d\n", ++nrclears);
	}

	UNLOCK_HARDWARE( mmesa );

	return mask;
}




/*
 * Copy the back buffer to the front buffer. 
 */
void mgaSwapBuffers( mgaContextPtr mmesa ) 
{
   __DRIdrawablePrivate *dPriv = mmesa->driDrawable;
   XF86DRIClipRectPtr pbox;
   int nbox;
   drm_mga_swap_t swap;
   static int nrswaps;
   int retcode;
   int i;
   int tmp;


   FLUSH_BATCH( mmesa );

   LOCK_HARDWARE( mmesa );
   
   /* Use the frontbuffer cliprects
    */
   if (mmesa->dirty_cliprects & MGA_FRONT) 
      mgaUpdateRects( mmesa, MGA_FRONT );
   

   pbox = dPriv->pClipRects;
   nbox = dPriv->numClipRects;

   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "swap, nbox %d\n", nbox);

   for (i = 0 ; i < nbox ; )
   {
      int nr = MIN2(i + MGA_NR_SAREA_CLIPRECTS, dPriv->numClipRects);
      XF86DRIClipRectRec *b = (XF86DRIClipRectRec *)mmesa->sarea->boxes;

      mmesa->sarea->nbox = nr - i;
	 
      for ( ; i < nr ; i++) 
	 *b++ = pbox[i];
      
      /* We don't really need a buffer as all the info is passed via
       * the sarea.  
       */
      swap.idx = -1;
      
/*  	 fprintf(stderr, "DRM_IOCTL_MGA_SWAP\n"); */

      if((retcode = ioctl(mmesa->driFd, DRM_IOCTL_MGA_SWAP, &swap))) {
	 printf("send swap retcode = %d\n", retcode);
	 exit(1);
      }

      if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	 fprintf(stderr, "finished swap %d\n", ++nrswaps);
   }

   tmp = GET_ENQUEUE_AGE(mmesa);

   UNLOCK_HARDWARE( mmesa );

   if (GET_DISPATCH_AGE(mmesa) < mmesa->lastSwap)
      mgaWaitAge(mmesa, mmesa->lastSwap);

   mmesa->lastSwap = tmp;
}


/* This is overkill
 */
void mgaDDFinish( GLcontext *ctx  ) 
{
   mgaContextPtr mmesa = MGA_CONTEXT(ctx);

   if (mmesa->sarea->last_quiescent != mmesa->sarea->last_enqueue) {
      if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	 fprintf(stderr, "mgaRegetLockQuiescent\n");

      LOCK_HARDWARE( mmesa );
      mgaRegetLockQuiescent( mmesa );
      UNLOCK_HARDWARE( mmesa );

      mmesa->sarea->last_quiescent = mmesa->sarea->last_enqueue;
   }
}

void mgaRegetLockQuiescent( mgaContextPtr mmesa  ) 
{
   if (mmesa->sarea->last_quiescent != mmesa->sarea->last_enqueue) {
      if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	 fprintf(stderr, "mgaRegetLockQuiescent\n");

      drmUnlock(mmesa->driFd, mmesa->hHWContext);
      mgaGetLock( mmesa, DRM_LOCK_QUIESCENT ); 
      mmesa->sarea->last_quiescent = mmesa->sarea->last_enqueue;
   }
}

void mgaWaitAgeLocked( mgaContextPtr mmesa, int age  ) 
{
   int i = 0;
   while (GET_DISPATCH_AGE(mmesa) < age && i < 1000000) 
      i++;

   if (GET_DISPATCH_AGE(mmesa) < age) {
	   fprintf(stderr, "\n\n\nmgaWaitAgeLocked\n");
      ioctl(mmesa->driFd, DRM_IOCTL_MGA_FLUSH);
   }
}


void mgaWaitAge( mgaContextPtr mmesa, int age  ) 
{
   int i = 0;
   while (GET_DISPATCH_AGE(mmesa) < age && i < 1000000) 
      i++;

   if (GET_DISPATCH_AGE(mmesa) < age) {
      LOCK_HARDWARE(mmesa);
      if (GET_DISPATCH_AGE(mmesa) < age) {
	   fprintf(stderr, "\n\n\nmgaWaitAge\n");
	 ioctl(mmesa->driFd, DRM_IOCTL_MGA_FLUSH);
      }
      UNLOCK_HARDWARE(mmesa);
   }
}


static int intersect_rect( XF86DRIClipRectRec *out,
			   XF86DRIClipRectRec *a,
			   XF86DRIClipRectRec *b )
{
   *out = *a;
   if (b->x1 > out->x1) out->x1 = b->x1;
   if (b->y1 > out->y1) out->y1 = b->y1;
   if (b->x2 < out->x2) out->x2 = b->x2;
   if (b->y2 < out->y2) out->y2 = b->y2;
   if (out->x1 >= out->x2) return 0;
   if (out->y1 >= out->y2) return 0;
   return 1;
}




static void age_mmesa( mgaContextPtr mmesa, int age )
{
   if (mmesa->CurrentTexObj[0]) mmesa->CurrentTexObj[0]->age = age;
   if (mmesa->CurrentTexObj[1]) mmesa->CurrentTexObj[1]->age = age;
}

void mgaFlushVerticesLocked( mgaContextPtr mmesa )
{
   drmBufPtr real_buffer = mmesa->vertex_dma_buffer;
   drm_mga_vertex_t vertex;
   XF86DRIClipRectPtr pbox;
   int nbox;
   int i;

   if (!real_buffer)
      return;

   if (mmesa->dirty_cliprects & mmesa->draw_buffer)
      mgaUpdateRects( mmesa, mmesa->draw_buffer );

   if (mmesa->dirty & ~MGA_UPLOAD_CLIPRECTS) 
      mgaEmitHwStateLocked( mmesa );
      

   if (mmesa->lastX != mmesa->drawX || mmesa->lastY != mmesa->drawY)
      fprintf(stderr, "****** last: %d,%d current: %d,%d\n",
	      mmesa->lastX, mmesa->lastY,
	      mmesa->drawX, mmesa->drawY);


   mmesa->vertex_dma_buffer = 0;
   vertex.real_idx = real_buffer->idx;
   vertex.real_used = real_buffer->used;


   pbox = mmesa->pClipRects;
   nbox = mmesa->numClipRects;

   if (nbox >= MGA_NR_SAREA_CLIPRECTS)
      mmesa->dirty |= MGA_UPLOAD_CLIPRECTS;

   if (nbox == 0 
/*  || !(mmesa->dirty & MGA_UPLOAD_CLIPRECTS) */
) {
      vertex.idx = vertex.real_idx;
      vertex.discard = (nbox == 0);      

      fprintf(stderr, "Firing vertex -- case a nbox %d\n", nbox);

      if (nbox == 1) nbox = 0;
      mmesa->sarea->nbox = nbox;
      if (ioctl(mmesa->driFd, DRM_IOCTL_MGA_VERTEX, &vertex) != 0)
	 exit(1);
   } else {      

      if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	 fprintf(stderr, "Firing vertex -- case b, nbox %d dirty %x\n",
		 nbox, mmesa->sarea->dirty);

      for (i = 0 ; i < nbox ; )
      {
	 int nr = MIN2(i + MGA_NR_SAREA_CLIPRECTS, nbox);
	 XF86DRIClipRectRec *b = (XF86DRIClipRectRec *)mmesa->sarea->boxes;
	 int discard = 1;

	 if (mmesa->scissor && 0) {
	    mmesa->sarea->nbox = 0;	 
	    for ( ; i < nr ; i++) {	       
	       *b = pbox[i];
	       if (intersect_rect(b, b, &mmesa->scissor_rect)) {
		  discard = 0;
		  mmesa->sarea->nbox++;
		  b++;
	       }
	    }
	    if (discard && nr < nbox) continue;
	 } else {
	    discard = 0;
	    mmesa->sarea->nbox = nr - i;
	    for ( ; i < nr ; i++) 
	       *b++ = pbox[i];
	 }

	 if (nr < nbox) {	    
	    if (discard) continue;
	    vertex.idx = -1;
	 } else 
	    vertex.idx = vertex.real_idx;
	 	 
	 vertex.discard = discard;
	 age_mmesa(mmesa, vertex.age);

/*  	 fprintf(stderr, "fire, %d box\n", mmesa->sarea->nbox); */

/*  		for (i = 0 ; i < mmesa->sarea->nbox ; i++) */
/*  		   fprintf(stderr, "\tbox %d: %d,%d-%d,%d\n", */
/*  			   i,  */
/*  			   mmesa->sarea->boxes[i].x1, */
/*  			   mmesa->sarea->boxes[i].y1, */
/*  			   mmesa->sarea->boxes[i].x2, */
/*  			   mmesa->sarea->boxes[i].y2); */

      
	 if (ioctl(mmesa->driFd, DRM_IOCTL_MGA_VERTEX, &vertex) != 0)
	    exit(1);
      }
   }

   mmesa->dirty &= ~MGA_UPLOAD_CLIPRECTS;
}

void mgaFlushVertices( mgaContextPtr mmesa ) 
{
   LOCK_HARDWARE( mmesa );
   mgaFlushVerticesLocked( mmesa );
   UNLOCK_HARDWARE( mmesa );
}


mgaUI32 *mgaAllocVertexDwords( mgaContextPtr mmesa, int dwords )
{
   int bytes = dwords * 4;
   mgaUI32 *head;

   if (!mmesa->vertex_dma_buffer) {
      LOCK_HARDWARE( mmesa );
      mmesa->vertex_dma_buffer = mga_get_buffer_ioctl( mmesa );
      UNLOCK_HARDWARE( mmesa );
   } else if (mmesa->vertex_dma_buffer->used + bytes > 
	      mmesa->vertex_dma_buffer->total) {
      LOCK_HARDWARE( mmesa );
      mgaFlushVerticesLocked( mmesa );
      mmesa->vertex_dma_buffer = mga_get_buffer_ioctl( mmesa );
      UNLOCK_HARDWARE( mmesa );
   }

   head = (mgaUI32 *)((char *)mmesa->vertex_dma_buffer->address + 
		      mmesa->vertex_dma_buffer->used);

   mmesa->vertex_dma_buffer->used += bytes;
   return head;
}


void mgaFireILoadLocked( mgaContextPtr mmesa, 
			 GLuint x, GLuint y, GLuint width, GLuint height, 
			 GLuint offset, GLuint maccess )
{
   if (!mmesa->iload_buffer) {
      fprintf(stderr, "mgaFireILoad: no buffer\n");
      return;
   }

   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, 
	      "mgaFireILoad idx %d: %d,%d %dx%d ofs 0x%x maccess 0x%x\n",
	      mmesa->iload_buffer->idx, 
	      (int)x, (int)y, (int)width, (int)height, 
	      (int)offset, (int)maccess );

   mga_iload_dma_ioctl( mmesa, x, y, x+width, y+height, offset, maccess );
}

void mgaGetILoadBufferLocked( mgaContextPtr mmesa )
{
   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "start mgaGetIloadBuffer (buffer now %p)\n",
	   mmesa->iload_buffer);
   mmesa->iload_buffer = mga_get_buffer_ioctl( mmesa );
   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "finished mgaGetIloadBuffer\n");
}


static void mgaDDFlush( GLcontext *ctx )
{
   mgaContextPtr mmesa = MGA_CONTEXT( ctx );

   FLUSH_BATCH( mmesa );

   fprintf(stderr, "DISPATCH: %d ENQUEUE %d\n",
	   (volatile int)GET_DISPATCH_AGE(mmesa), mmesa->sarea->last_enqueue);
   

   if (1 || GET_DISPATCH_AGE( mmesa ) < mmesa->sarea->last_enqueue) {
      fprintf(stderr, "mgaDDFlush\n");
      ioctl(mmesa->driFd, DRM_IOCTL_MGA_FLUSH);   
      fprintf(stderr, "after flush, DISPATCH: %d ENQUEUE %d\n",
	      (volatile int)GET_DISPATCH_AGE(mmesa), mmesa->sarea->last_enqueue);
   }
   

}


void mgaDDInitIoctlFuncs( GLcontext *ctx )
{
   ctx->Driver.Clear = mgaClear;
   ctx->Driver.Flush = mgaDDFlush;
   ctx->Driver.Finish = mgaDDFinish;
}
