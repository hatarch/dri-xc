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
   drmBufPtr buf = mmesa->iload_buffer;
   
   iload.idx = buf->idx;
   iload.destOrg = dest;	
   iload.mAccess = maccess;
   iload.pitch = x2 - x1;
   iload.texture.x1 = x1;
   iload.texture.y1 = y1;
   iload.texture.x2 = x2;
   iload.texture.y2 = y2;
   iload.age = ++mmesa->sarea->last_enqueue;

/*     if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL) */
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
/*     if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL) */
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
   dma.flags = DRM_DMA_WAIT /*  | DRM_LARGER_OK | DRM_SMALLER_OK */;
   dma.request_count = 1;
   dma.request_size = MGA_DMA_BUF_SZ;
   dma.request_list = &idx;
   dma.request_sizes = &size;
   dma.granted_count = 0;


   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "drmDMA (get) ctx %d count %d size 0x%x\n",
	   dma.context, dma.request_count, 
	   dma.request_size);

   while (1) {
      retcode = drmDMA(mmesa->driFd, &dma);

      if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	 fprintf(stderr, "retcode %d sz %d idx %d count %d\n", 
		 retcode,
		 dma.request_sizes[0],
		 dma.request_list[0],
		 dma.granted_count);
      break;
#if 0
      if (retcode == 0 && 
	  dma.request_list[0] && 
	  dma.request_sizes[0] &&
	  dma.granted_count) 
	 break;

      if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	 fprintf(stderr, "\n\nflush");

      ioctl(mmesa->driFd, DRM_IOCTL_MGA_FLUSH);
#endif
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
		drmBufPtr tmp;
		mmesa->sarea->nbox = nr - i;


		/* Bogus getbuffer - fix me.
		 */
		tmp = mga_get_buffer_ioctl( mmesa );
		clear.idx = tmp->idx;
		clear.age = ++mmesa->sarea->last_enqueue;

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
			"DRM_IOCTL_MGA_CLEAR flag 0x%x color %x depth %x\n",
			clear.flags, clear.clear_color, clear.clear_depth);
      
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
	 drmBufPtr tmp;

	 mmesa->sarea->nbox = nr - i;
	 
	 for ( ; i < nr ; i++) 
	    *b++ = pbox[i];
	 
	 tmp = mga_get_buffer_ioctl( mmesa );
	 swap.idx = tmp->idx;
	 swap.age = ++mmesa->sarea->last_enqueue;
      
	 if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	    fprintf(stderr, "DRM_IOCTL_MGA_SWAP\n");
	 
	 if((retcode = ioctl(mmesa->driFd, DRM_IOCTL_MGA_SWAP, &swap))) {
	    printf("send swap retcode = %d\n", retcode);
	    exit(1);
	 }

	 if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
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

   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "finished mgaSwapBuffers\n");
}


/* This is overkill
 */
void mgaDDFinish( GLcontext *ctx  ) 
{
   mgaContextPtr mmesa = MGA_CONTEXT(ctx);

   if (mmesa->sarea->last_quiescent != mmesa->sarea->last_enqueue) {
      if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	 fprintf(stderr, "mgaRegetLockQuiescent\n");

      drmUnlock(mmesa->driFd, mmesa->hHWContext);
      mgaGetLock( mmesa, DRM_LOCK_QUIESCENT ); 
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
#if 0
      if (0) fprintf(stderr, "ioctl\n");
      ioctl(mmesa->driFd, DRM_IOCTL_MGA_FLUSH);
#else
      mgaRegetLockQuiescent( mmesa );
#endif
   }
}


void mgaWaitAge( mgaContextPtr mmesa, int age  ) 
{
   int i = 0;
   while (GET_DISPATCH_AGE(mmesa) < age && i < 1000000) 
      i++;

   if (GET_DISPATCH_AGE(mmesa) < age) {
#if 0
      LOCK_HARDWARE(mmesa);
      if (GET_DISPATCH_AGE(mmesa) < age) 
	 ioctl(mmesa->driFd, DRM_IOCTL_MGA_FLUSH);
#else
      LOCK_HARDWARE_QUIESCENT(mmesa);
      UNLOCK_HARDWARE(mmesa);
#endif
   }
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



void mgaFlushVertices( mgaContextPtr mmesa ) 
{
   if (mmesa->dma_buffer) {
      LOCK_HARDWARE( mmesa );
      mgaFlushVerticesLocked( mmesa );
      UNLOCK_HARDWARE( mmesa );
   }
   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "finished mgaFlushVertices\n");
}

static void age_mmesa( mgaContextPtr mmesa, int age )
{
   if (mmesa->CurrentTexObj[0]) mmesa->CurrentTexObj[0]->age = age;
   if (mmesa->CurrentTexObj[1]) mmesa->CurrentTexObj[1]->age = age;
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

   if (mmesa->dirty & ~MGA_UPLOAD_CLIPRECTS)
      mgaEmitHwStateLocked( mmesa );


   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "mgaFlushVerticesLocked, used %d\n",
	      mmesa->dma_buffer->used);
   
   vertex.real_idx = real_buffer->idx;
   vertex.real_used = real_buffer->used;
   mmesa->dma_buffer = 0;

   if (nbox >= MGA_NR_SAREA_CLIPRECTS)
      mmesa->dirty |= MGA_UPLOAD_CLIPRECTS;

   if (!nbox || !(mmesa->dirty & MGA_UPLOAD_CLIPRECTS)) {
      vertex.idx = vertex.real_idx;
      vertex.discard = !nbox;      
      vertex.age = ++mmesa->sarea->last_enqueue;

      if (nbox == 1) nbox = 0;
      mmesa->sarea->nbox = nbox;

      fprintf(stderr, "Firing vertex -- case a\n");

      retcode = ioctl(mmesa->driFd, DRM_IOCTL_MGA_VERTEX, &vertex);
      if (retcode) {
	 printf("send vertex retcode = %d\n", retcode);
	 exit(1);
      }
   } else {      
      for (i = 0 ; i < nbox ; )
      {
	 int nr = MIN2(i + MGA_NR_SAREA_CLIPRECTS, nbox);
	 XF86DRIClipRectRec *b = (XF86DRIClipRectRec *)mmesa->sarea->boxes;
	 int discard = 1;

	 if (mmesa->scissor) {
	    mmesa->sarea->nbox = 0;
	 
	    if (MGA_DEBUG&DEBUG_VERBOSE_2D)
	       fprintf(stderr, "SCISSOR %d,%d-%d,%d\n", 
		       mmesa->scissor_rect.x1,
		       mmesa->scissor_rect.y1,
		       mmesa->scissor_rect.x2,
		       mmesa->scissor_rect.y2);
	 
	    for ( ; i < nr ; i++) {
	       
	       *b = pbox[i];

	       if (intersect_rect(b, b, &mmesa->scissor_rect)) {
		  if (MGA_DEBUG&DEBUG_VERBOSE_2D)
		     fprintf(stderr, "BOX %d: %d,%d-%d,%d\n", 
			     mmesa->sarea->nbox, b->x1, b->y1, b->x2, b->y2);

		  discard = 0;
		  mmesa->sarea->nbox++;
		  b++;
	       }
	    }
	 } else {
	    discard = 0;
	    mmesa->sarea->nbox = nr - i;
	    for ( ; i < nr ; i++) {
	       if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
		  fprintf(stderr, "box %d: %d,%d-%d,%d\n",
			  i, pbox[i].x1, pbox[i].y1, pbox[i].x2, pbox[i].y2);
	       *b++ = pbox[i];
	    }
	 }

	 /* Need a bogus buffer?
	  */
	 if (nr < nbox) {	    
	    drmBufPtr tmp;
	    if (discard) continue;
	    tmp = mga_get_buffer_ioctl( mmesa );
	    vertex.idx = tmp->idx;
	 } else {
	    vertex.idx = vertex.real_idx;
	    vertex.discard = discard;
	 }
	 
	 vertex.age = ++mmesa->sarea->last_enqueue;
	 age_mmesa(mmesa, vertex.age);


	 if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	    fprintf(stderr, 
		    "DRM_IOCTL_MGA_VERTEX idx %d real_idx %d nbox %d\n",
		    vertex.idx, vertex.real_idx,
		    mmesa->sarea->nbox);
      
	 retcode = ioctl(mmesa->driFd, DRM_IOCTL_MGA_VERTEX, &vertex);
	 if (retcode) {
	    printf("send vertex retcode = %d\n", retcode);
	    exit(1);
	 }

	 if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
	    fprintf(stderr, "finished vertex %d\n", ++nrvertex);
      }
   }
   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "finished mgaFlushVerticesLocked\n");
}



mgaUI32 *mgaAllocVertexDwords( mgaContextPtr mmesa, int dwords )
{
   int bytes = dwords * 4;
   mgaUI32 *head;

   if (!mmesa->dma_buffer)
      mgaGetVertexDmaBuffer( mmesa );
   else if (mmesa->dma_buffer->used + bytes > mmesa->dma_buffer->total) {
      mgaFlushVertices( mmesa );
      mgaGetVertexDmaBuffer( mmesa );
   }

   head = (mgaUI32 *)((char *)mmesa->dma_buffer->address + 
		      mmesa->dma_buffer->used);

   mmesa->dma_buffer->used += bytes;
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

void mgaGetILoadBuffer( mgaContextPtr mmesa )
{
   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "start mgaGetIloadBuffer (buffer now %p)\n",
	   mmesa->iload_buffer);
   mmesa->iload_buffer = mga_get_buffer_ioctl( mmesa );
   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "finished mgaGetIloadBuffer\n");
}

void mgaGetVertexDmaBuffer( mgaContextPtr mmesa )
{
   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "start mgaGetVertexDmaBuffer (buffer now %p)\n",
	   mmesa->dma_buffer);
   mmesa->dma_buffer = mga_get_buffer_ioctl( mmesa );
   if (MGA_DEBUG&DEBUG_VERBOSE_IOCTL)
      fprintf(stderr, "finished mgaGetVertexDmaBuffer\n");
}

static void mgaDDFlush( GLcontext *ctx )
{
	mgaFlushVertices( MGA_CONTEXT( ctx ) );
}


void mgaDDInitIoctlFuncs( GLcontext *ctx )
{
   ctx->Driver.Clear = mgaClear;
   ctx->Driver.Flush = mgaDDFlush;
   ctx->Driver.Finish = mgaDDFinish;
}
