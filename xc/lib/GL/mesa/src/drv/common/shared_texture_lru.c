#include <stdio.h>
#include "shared_texture_lru.h"

static void printGlobalLRU( driHeapPtr heap )
{
   int i, j;
   driTexRegion *list = heap->shared->list;

   fprintf(stderr, "\nGlobal LRU, heap %d list %p:\n", heap, list);

   for (i = 0, j = heap->nrRegions ; i < heap->nrRegions ; i++) {
      fprintf(stderr, "list[%d] age %d next %d prev %d\n",
	      j, list[j].age, list[j].next, list[j].prev);
      j = list[j].next;
      if (j == heap->nrRegions) break;
   }
   
   if (j != heap->nrRegions) {
      fprintf(stderr, "Loop detected in global LRU\n\n\n");
      for (i = 0 ; i < heap->nrRegions ; i++) {
	 fprintf(stderr, "list[%d] age %d next %d prev %d\n",
		 i, list[i].age, list[i].next, list[i].prev);
      }
   }
   
   fprintf(stderr, "\n\n");
}


static void resetGlobalLRU( driHeapPtr heap )
{
   driTexRegion *list = heap->shared->list;
   int sz = 1 << heap->logGranularity;
   int i;

   heap->localAge = ++heap->shared->texAge;

   if (0) fprintf(stderr, "driResetGlobalLRU %d\n", (int)heap);

   /* (Re)initialize the global circular LRU list.  The last element
    * in the array (heap->nrRegions) is the sentinal.  Keeping it
    * at the end of the array allows the other elements of the array
    * to be addressed rationally when looking up objects at a
    * particular location in texture memory.  
    */
   for (i = 0 ; (i+1) * sz <= heap->size ; i++) {
      list[i].prev = i-1;
      list[i].next = i+1;
      list[i].age = heap->shared->texAge;   
   }

   i--;
   list[0].prev = heap->nrRegions;
   list[i].prev = i-1;
   list[i].next = heap->nrRegions;
   list[heap->nrRegions].prev = i;
   list[heap->nrRegions].next = 0;

}

void driUpdateHeap( driHeapPtr heap, int start, int end )
{
   int logsz = mmesa->mgaScreen->logTextureGranularity[heap];
   int start = t->MemBlock->ofs >> logsz;
   int end = (t->MemBlock->ofs + t->MemBlock->size - 1) >> logsz;
   mgaTexRegion *list = mmesa->sarea->texList[heap];
   
   mmesa->texAge[heap] = ++mmesa->sarea->texAge[heap];

   int age = ++heap->localAge;
   int i;

   for (i = start ; i <= end ; i++) 
   {
      list[i].in_use = 1;
      list[i].age = age;

      /* remove_from_list(i)
       */
      list[(unsigned)list[i].next].prev = list[i].prev;
      list[(unsigned)list[i].prev].next = list[i].next;
      
      /* insert_at_head(list, i)
       */
      list[i].prev = heap->nrRegions;
      list[i].next = list[heap->nrRegions].next;
      list[(unsigned)list[heap->nrRegions].next].prev = i;
      list[heap->nrRegions].next = i;
   }

}

void driAgeTextures( driHeapPtr heap )
{
   driTexRegion *list = heap->shared->list;
   int sz = 1 << (heap->logGranularity);
   int i, nr = 0;

   /* Have to go right round from the back to ensure stuff ends up
    * LRU in the local list...  Fix with a cursor pointer.
    */
   for (i = list[heap->nrRegions].prev ; 
	i != heap->nrRegions && nr < heap->nrRegions ; 
	i = list[i].prev, nr++)
   {
      if (list[i].age > heap->localAge) 
	 heap->texturesGone( heap->driverContext, heap->heapId, i * sz, sz, 1); 
   }

   /* Loop or uninitialized heap detected.  Reset.
    */
   if (nr == heap->nrRegions) {
      heap->texturesGone( heap->driverContext, heap->heapId, 0, heap->size, 0);
      driResetGlobalLRU( heap );
   }

	
   if (0) {
      driPrintGlobalLRU( heap );
      heap->printLocalLRU( heap->driverContext, heap->heapId );
   }
}

