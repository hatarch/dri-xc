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

#include "drm.h"
#include <sys/ioctl.h>

static void mga_iload_dma_ioctl(mgaContextPtr mmesa,
				int x1, int y1, int x2, int y2, 
				unsigned long dest, unsigned int maccess)
{
   int retcode;
   drm_mga_iload_t iload;
   drmBufPtr buf = mmesa->dma_buffer;
   
   iload.idx = buf->idx;
   iload.destOrg = dest;	
   iload.mAccess = maccess;
   iload.texture.x1 = x1;
   iload.texture.y1 = y1;
   iload.texture.y2 = x2;
   iload.texture.x2 = y2;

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
   fprintf(stderr, "finished iload dma put\n");
}




static void mga_get_buffer_ioctl( mgaContextPtr mmesa )
{
   int idx = 0;
   int size = 0;
   drmDMAReq dma;
   int retcode;
   
   fprintf(stderr,  "Getting dma buffer\n");
   
   dma.context = mmesa->hHWContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = DRM_DMA_WAIT /*  | DRM_LARGER_OK | DRM_SMALLER_OK */;
   dma.request_count = 1;
   dma.request_size = MGA_DMA_BUF_SZ;
   dma.request_list = &idx;
   dma.request_sizes = &size;


   fprintf(stderr, "drmDMA (get) ctx %d count %d size 0x%x\n",
	   dma.context, dma.request_count, 
	   dma.request_size);

   
   if ((retcode = drmDMA(mmesa->driFd, &dma))) {
      fprintf(stderr, "request drmDMA retcode = %d\n", retcode);
      exit(1);
   }

   mmesa->dma_buffer = &(mmesa->mgaScreen->bufs->list[idx]);

   fprintf(stderr, 
	   "drmDMA (get) returns size[0] 0x%x idx[0] %d\n"
	   "dma_buffer now: buf idx: %d size: %d used: %d\n",
	   dma.request_sizes[0], dma.request_list[0],
	   mmesa->dma_buffer->idx, mmesa->dma_buffer->total,
	   mmesa->dma_buffer->used);

   mmesa->dma_buffer->used = 0;
   fprintf(stderr, "finished getbuffer\n");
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

	mgaFlushVertices( mmesa );

	if (mask & GL_COLOR_BUFFER_BIT) {
		if (ctx->Color.DriverDrawBuffer == GL_FRONT_LEFT) {
			clear.flags |= MGA_CLEAR_FRONT;
			mask &= ~GL_COLOR_BUFFER_BIT;
		} else if (ctx->Color.DriverDrawBuffer == GL_BACK_LEFT) {
			clear.flags |= MGA_CLEAR_BACK;
			mask &= ~GL_COLOR_BUFFER_BIT;
		}
	}

	if ((mask & GL_DEPTH_BUFFER_BIT) && ctx->Depth.Mask) {
		clear.flags |= MGA_CLEAR_DEPTH;
		mask &= ~GL_DEPTH_BUFFER_BIT;
	}

	if (!clear.flags)
		return mask;


	LOCK_HARDWARE( mmesa );
   
	/* flip top to bottom */
	cy = dPriv->h-cy-ch;
	cx += mmesa->drawX;
	cy += mmesa->drawY;

	for (i = 0 ; i < mmesa->numClipRects ; ) { 	 

		/* Use the cliprects for the current draw buffer
		 */
		int nr = MIN2(i + MGA_NR_SAREA_CLIPRECTS, mmesa->numClipRects);
		XF86DRIClipRectRec *box = mmesa->pClipRects;	 
		xf86drmClipRectRec *b = mmesa->sarea->boxes;
		mmesa->sarea->nbox = nr - i;


		/* Bogus getbuffer - fix me.
		 */
		mga_get_buffer_ioctl( mmesa );
		clear.idx = mmesa->dma_buffer->idx;
		mmesa->dma_buffer = 0;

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



		fprintf(stderr, 
			"DRM_IOCTL_MGA_CLEAR flag 0x%x color %x depth %x\n",
			clear.flags, clear.clear_color, clear.clear_depth);
      
		retcode = ioctl(mmesa->driFd, DRM_IOCTL_MGA_CLEAR, &clear);
		if (retcode) {
		   printf("send clear retcode = %d\n", retcode);
		   exit(1);
		}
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
   drm_mga_swap_t swap;
   static int nrswaps;
   int retcode;
   int i;

   mgaFlushVertices( mmesa );



   LOCK_HARDWARE( mmesa );
   {
      /* Use the frontbuffer cliprects
       */
      XF86DRIClipRectPtr pbox = dPriv->pClipRects;
      int nbox = dPriv->numClipRects;

      for (i = 0 ; i < nbox ; )
      {
	 int nr = MIN2(i + MGA_NR_SAREA_CLIPRECTS, dPriv->numClipRects);
	 XF86DRIClipRectRec *b = (XF86DRIClipRectRec *)mmesa->sarea->boxes;
	 mmesa->sarea->nbox = nr - i;

	 for ( ; i < nr ; i++) 
	    *b++ = pbox[i];
	 
	 mga_get_buffer_ioctl( mmesa );
	 swap.idx = mmesa->dma_buffer->idx;
	 mmesa->dma_buffer = 0;
      
	 fprintf(stderr, "DRM_IOCTL_MGA_SWAP\n");
	 
	 if((retcode = ioctl(mmesa->driFd, DRM_IOCTL_MGA_SWAP, &swap))) {
	    printf("send swap retcode = %d\n", retcode);
	    exit(1);
	 }

	 fprintf(stderr, "finished swap %d\n", ++nrswaps);
      }
   }


#if 1
   UNLOCK_HARDWARE(mmesa);
#else
   {
      last_enqueue = mmesa->sarea->lastEnqueue;
      last_dispatch = mmesa->sarea->lastDispatch;
      UNLOCK_HARDWARE;
      
      /* Throttle runaway apps - there should be an easier way to sleep
       * on dma without locking out the rest of the system!
       */
      if (mmesa->lastSwap > last_dispatch) {
	 drmGetLock(mmesa->driFd, mmesa->hHWContext, DRM_LOCK_QUIESCENT);	
	 DRM_UNLOCK(mmesa->driFd, mmesa->driHwLock, mmesa->hHWContext);	
      }

      mmesa->lastSwap = last_enqueue;
   }
#endif

   fprintf(stderr, "finished mgaSwapBuffers\n");
}


/* This is overkill
 */
void mgaDDFinish( GLcontext *ctx  ) 
{
   mgaContextPtr mmesa = MGA_CONTEXT( ctx );
   drmGetLock(mmesa->driFd, mmesa->hHWContext, DRM_LOCK_QUIESCENT);	
   DRM_UNLOCK(mmesa->driFd, mmesa->driHwLock, mmesa->hHWContext);	
   fprintf(stderr, "finished mgaDDFinish\n");
}




void mgaFlushVertices( mgaContextPtr mmesa ) 
{
   if (mmesa->dma_buffer) {
      LOCK_HARDWARE( mmesa );
      mgaFlushVerticesLocked( mmesa );
      UNLOCK_HARDWARE( mmesa );
   }
   fprintf(stderr, "finished mgaFlushVertices\n");
}


void mgaFlushVerticesLocked( mgaContextPtr mmesa )
{
   XF86DRIClipRectPtr pbox = mmesa->pClipRects;
   int nbox = mmesa->numClipRects;
   drmBufPtr real_buffer = mmesa->dma_buffer;
   drm_mga_vertex_t vertex;
   static int nrvertex;
   int retcode;
   int i;

   if (!real_buffer)
      return;

   if (mmesa->dirty)
      mgaEmitHwStateLocked( mmesa );


   fprintf(stderr, "mgaFlushVerticesLocked, used %d\n",
	   mmesa->dma_buffer->used);

   vertex.real_idx = real_buffer->idx;
   vertex.real_used = real_buffer->used;
   mmesa->dma_buffer = 0;

   for (i = 0 ; i < nbox ; )
   {
      int nr = MIN2(i + MGA_NR_SAREA_CLIPRECTS, nbox);
      XF86DRIClipRectRec *b = (XF86DRIClipRectRec *)mmesa->sarea->boxes;
      mmesa->sarea->nbox = nr - i;

      for ( ; i < nr ; i++) {
	 fprintf(stderr, "box %d: %d,%d-%d,%d\n",
		 i, pbox[i].x1, pbox[i].y1, pbox[i].x2, pbox[i].y2);
	 *b++ = pbox[i];
      }

      /* Do we need a bogus buffer?
       */
      if (nr < nbox) {
	 mga_get_buffer_ioctl( mmesa );
	 vertex.idx = mmesa->dma_buffer->idx;
	 mmesa->dma_buffer->used = 1;
	 mmesa->dma_buffer = 0;
      }	else
	 vertex.idx = vertex.real_idx;
	 
      fprintf(stderr, 
	      "DRM_IOCTL_MGA_VERTEX idx %d real_idx %d nbox %d\n",
	      vertex.idx, vertex.real_idx,
	      mmesa->sarea->nbox);
      
      retcode = ioctl(mmesa->driFd, DRM_IOCTL_MGA_VERTEX, &vertex);
      if (retcode) {
	 printf("send vertex retcode = %d\n", retcode);
	 exit(1);
      }

      fprintf(stderr, "finished vertex %d\n", ++nrvertex);
   }

   fprintf(stderr, "finished mgaFlushVerticesLocked\n");
}


void mgaGetVertexDmaBuffer( mgaContextPtr mmesa )
{
   fprintf(stderr, "start mgaGetVertexDmaBuffer\n");
   mga_get_buffer_ioctl( mmesa );
   fprintf(stderr, "finished mgaGetVertexDmaBuffer\n");

}



void mgaDDInitIoctlFuncs( GLcontext *ctx )
{
   fprintf(stderr, "start mgaDDInitIoctlFuncs\n");
   ctx->Driver.Clear = mgaClear;
   ctx->Driver.Flush = 0;
   ctx->Driver.Finish = mgaDDFinish;
   fprintf(stderr, "finish mgaDDInitIoctlFuncs\n");
}
