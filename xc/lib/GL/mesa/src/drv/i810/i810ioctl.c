#include <stdio.h>


#include "types.h"
#include "pb.h"
#include "dd.h"

#include "mm.h"
#include "i810context.h"
#include "i810log.h"
#include "i810ioctl.h"

#include "drm.h"
#include "i810_drm_public.h"
#include <sys/ioctl.h>

void i810FlushGeneralLocked( i810ContextPtr imesa )
{
   int retcode;
   drm_i810_general_t dma;
   drmBufPtr buf = imesa->dma_buffer;

   if (!buf) {
      fprintf(stderr, "i810FlushGeneralLocked: no buffer\n");
      return;
   }

   dma.idx = buf->idx;
   dma.used = buf->used;

   if (I810_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "DRM_IOCTL_I810_DMA idx %d used %d\n",
	   dma.idx, dma.used);
	      
   if ((retcode = ioctl(imesa->driFd, DRM_IOCTL_I810_DMA, &dma))) {
      printf("send dma retcode = %d\n", retcode);
      exit(1);
   }

   imesa->dma_buffer = 0;

   if (I810_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "finished general dma put\n");
}

static drmBufPtr i810_get_buffer_ioctl( i810ContextPtr imesa )
{
   int idx = 0;
   int size = 0;
   drmDMAReq dma;
   int retcode;
   drmBufPtr buf;
   
   if (I810_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr,  "Getting dma buffer\n");
   
   dma.context = imesa->hHWContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = DRM_DMA_WAIT /*  | DRM_LARGER_OK | DRM_SMALLER_OK */;
   dma.request_count = 1;
   dma.request_size = I810_DMA_BUF_SZ;
   dma.request_list = &idx;
   dma.request_sizes = &size;

   if (I810_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "drmDMA (get) ctx %d count %d size 0x%x\n",
	   dma.context, dma.request_count, 
	   dma.request_size);

   
   if ((retcode = drmDMA(imesa->driFd, &dma))) {
      fprintf(stderr, "request drmDMA retcode = %d\n", retcode);
      exit(1);
   }

   buf = &(imesa->i810Screen->bufs->list[idx]);
   buf->used = 0;

   if (I810_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, 
	   "drmDMA (get) returns size[0] 0x%x idx[0] %d\n"
	   "dma_buffer now: buf idx: %d size: %d used: %d\n",
	   dma.request_sizes[0], dma.request_list[0],
	   buf->idx, buf->total,
	   buf->used);

   return buf;
}


void i810GetGeneralDmaBuffer( i810ContextPtr imesa )
{
   if (imesa->dma_buffer) {
      fprintf(stderr, "i810GetGeneralDmaBuffer - dma_buffer not zero\n");
      exit(1);
   }

   imesa->dma_buffer = i810_get_buffer_ioctl( imesa );
}


/* This is overkill
 */

void i810DmaFinish( i810ContextPtr imesa  ) 
{
   drmGetLock(imesa->driFd, imesa->hHWContext, DRM_LOCK_QUIESCENT);	
   DRM_UNLOCK(imesa->driFd, imesa->driHwLock, imesa->hHWContext);	
   if (I810_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "finished i810DDFinish\n");
}


void i810FlushVertices( i810ContextPtr imesa ) 
{
   if (!imesa->vertex_dma_buffer) return;

   LOCK_HARDWARE( imesa );
   i810FlushVerticesLocked( imesa );
   UNLOCK_HARDWARE( imesa );
}


static int intersect_rect( xf86drmClipRectRec *out,
			    xf86drmClipRectRec *a,
			    xf86drmClipRectRec *b )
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

void i810FlushVerticesLocked( i810ContextPtr imesa )
{
   xf86drmClipRectRec *pbox = (xf86drmClipRectRec *)imesa->pClipRects;
   int nbox = imesa->numClipRects;
   drmBufPtr real_buffer = imesa->vertex_dma_buffer;
   drm_i810_vertex_t vertex;
   xf86drmClipRectRec scissor_rect;
   int retcode;
   int i;

   fprintf(stderr, "i810FlushVerticesLocked, buf %p\n", real_buffer);

   if (!real_buffer)
      return;

   if (imesa->dirty & ~I810_EMIT_CLIPRECT)
      i810EmitHwStateLocked( imesa );


   if (I810_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "i810FlushVerticesLocked, used %d\n",
	   real_buffer->used);
   
   vertex.real_idx = real_buffer->idx;
   vertex.real_used = real_buffer->used;
   vertex.discard = 0;
   imesa->vertex_dma_buffer = 0;

   if (nbox >= I810_NR_SAREA_CLIPRECTS)
	   imesa->dirty |= I810_EMIT_CLIPRECT;

   if (!nbox || !(imesa->dirty & I810_EMIT_CLIPRECT)) {
      fprintf(stderr, "DRM_IOCTL_I810_VERTEX nbox %d (case 1)\n", nbox);
      vertex.idx = vertex.real_idx;
      vertex.discard = !nbox;
      if (nbox == 1) nbox = 0;	/* don't re-emit a single cliprect */
      imesa->sarea->nbox = nbox;
      ioctl(imesa->driFd, DRM_IOCTL_I810_VERTEX, &vertex);
      return;
   }  

   if (imesa->scissor) {
      intersect_rect(&scissor_rect, 
		     (xf86drmClipRectRec *)&(imesa->draw_rect), 
		     (xf86drmClipRectRec *)&(imesa->scissor_rect));
   }

   for (i = 0 ; i < nbox ; )
   {
      int nr = MIN2(i + I810_NR_SAREA_CLIPRECTS, nbox);
      xf86drmClipRectRec *b = imesa->sarea->boxes;
      	 
      if (imesa->scissor) {
	 imesa->sarea->nbox = 0;
	 for ( ; i < nr ; i++) 
	    if (intersect_rect(b, &pbox[i], &scissor_rect)) {
	       imesa->sarea->nbox++;
	       b->x1 -= imesa->drawX;
	       b->y1 -= imesa->drawY;
	       b->x2 -= imesa->drawX;
	       b->y2 -= imesa->drawY;
	    }
      } else {
	 imesa->sarea->nbox = nr - i;
	 for ( ; i < nr ; i++, b++) {
	    b->x1 = pbox[i].x1 - imesa->drawX;
	    b->y1 = pbox[i].y1 - imesa->drawY;
	    b->x2 = pbox[i].x2 - imesa->drawX;
	    b->y2 = pbox[i].y2 - imesa->drawY;
	 }
      }
	 
      /* Need a placeholder buffer?
       */
      if (nr < nbox) {
	 drmBufPtr tmp = i810_get_buffer_ioctl( imesa );
	 vertex.idx = tmp->idx;
      } else
	 vertex.idx = vertex.real_idx;

      

            fprintf(stderr, "DRM_IOCTL_I810_VERTEX nbox %d\n", nbox);

      retcode = ioctl(imesa->driFd, DRM_IOCTL_I810_VERTEX, &vertex);
      if (retcode) {
	 printf("send vertex retcode = %d\n", retcode);
	 exit(1);
      }
   }

   imesa->dirty = 0;
   if (I810_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "finished i810FlushVerticesLocked\n");
}



GLuint *i810AllocPrimitiveVerts( i810ContextPtr imesa, int dwords ) 
{
   GLuint orig_dwords = dwords;
   GLuint start;

   dwords+=2;
   dwords&=~1;

   if (0)
	   fprintf(stderr, "i810AllocPrimitiveVerts %d, buf %p\n",
		   dwords, imesa->vertex_dma_buffer);

   if (!imesa->vertex_dma_buffer) 
   {
	   fprintf(stderr, "i810AllocPrimitiveVerts -- get buf\n");
      imesa->vertex_dma_buffer = i810_get_buffer_ioctl( imesa );
   } 
   else if (imesa->vertex_dma_buffer->used + dwords * 4 > 
	    imesa->vertex_dma_buffer->total) 
   {
	   fprintf(stderr, "i810AllocPrimitiveVerts -- flush\n");
      i810FlushVertices( imesa );
      imesa->vertex_dma_buffer = i810_get_buffer_ioctl( imesa );
   }

   start = imesa->vertex_dma_buffer->used;
   imesa->vertex_dma_buffer->used += dwords * 4;

   if ((orig_dwords & 1) == 0) {
      *(GLuint *)((char *)imesa->vertex_dma_buffer->address + start ) = 0;
      start += 4;
   }

   *(GLuint *)((char *)imesa->vertex_dma_buffer->address + start ) = 
      GFX_OP_PRIMITIVE | PR_TRIANGLES | (orig_dwords-1);

   return (GLuint *)((char *)imesa->vertex_dma_buffer->address + start + 4);
}


static void i810DDFlush( GLcontext *ctx )
{
   i810FlushVertices( I810_CONTEXT( ctx ) );
}


static void i810DDFinish( GLcontext *ctx  ) 
{
   i810DmaFinish( I810_CONTEXT( ctx ) );
}


void i810DDInitIoctlFuncs( GLcontext *ctx )
{
   ctx->Driver.Flush = i810DDFlush;
   ctx->Driver.Finish = i810DDFinish;
}
