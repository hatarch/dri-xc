/*
 * Mesa 3-D graphics library
 * Version:  3.3
 *
 * Copyright (C) 1999-2000  Brian Paul   All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * BRIAN PAUL BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN
 * AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 *
 * Original Mesa / 3Dfx device driver (C) 1999 David Bucciarelli, by the
 * terms stated above.
 *
 * Thank you for your contribution, David!
 *
 * Please make note of the above copyright/license statement.  If you
 * contributed code or bug fixes to this code under the previous (GNU
 * Library) license and object to the new license, your code will be
 * removed at your request.  Please see the Mesa docs/COPYRIGHT file
 * for more information.
 *
 * Additional Mesa/3Dfx driver developers:
 *   Daryll Strauss <daryll@precisioninsight.com>
 *   Keith Whitwell <keith@precisioninsight.com>
 *
 * See fxapi.h for more revision/author details.
 */


/* fxtexman.c - 3Dfx VooDoo texture memory functions */


#include "tdfx_context.h"
#include "tdfx_tex.h"
#include "tdfx_texman.h"


#define BAD_ADDRESS ((FxU32) -1)


/*
 * Allocate and initialize a new MemRange struct.
 * Try to allocate it from the pool of free MemRange nodes rather than malloc.
 */
static tdfxMemRange *
NewRangeNode(tdfxContextPtr fxMesa, FxU32 start, FxU32 end)
{
    struct gl_shared_state *mesaShared = fxMesa->glCtx->Shared;
    struct tdfxSharedState *shared = (struct tdfxSharedState *) mesaShared->DriverData;
    tdfxMemRange *result;

    _glthread_LOCK_MUTEX(mesaShared->Mutex);
    if (shared && shared->tmPool) {
        result = shared->tmPool;
        shared->tmPool = shared->tmPool->next;
    }
    else {
        result = MALLOC(sizeof(tdfxMemRange));

    }
    _glthread_UNLOCK_MUTEX(mesaShared->Mutex);

    if (!result) {
        /*fprintf(stderr, "fxDriver: out of memory!\n");*/
        return NULL;
    }

    result->startAddr = start;
    result->endAddr = end;
    result->next = NULL;

    return result;
}

/*
 * Initialize texture memory.
 * We take care of one or both TMU's here.
 */
void
tdfxTMInit(tdfxContextPtr fxMesa)
{
    if (!fxMesa->glCtx->Shared->DriverData) {
        const char *extensions;
        struct tdfxSharedState *shared = CALLOC_STRUCT(tdfxSharedState);
        if (!shared)
           return;

        extensions = FX_grGetString(fxMesa, GR_EXTENSION);
        if (strstr(extensions, "TEXUMA")) {
            FxU32 start, end;
            shared->umaTexMemory = GL_TRUE;
            FX_grEnable(fxMesa, GR_TEXTURE_UMA_EXT);
            start = FX_grTexMinAddress(fxMesa, 0);
            end = FX_grTexMaxAddress(fxMesa, 0);
            shared->totalTexMem[0] = end - start;
            shared->totalTexMem[1] = 0;
            shared->freeTexMem[0] = end - start;
            shared->tmFree[0] = NewRangeNode(fxMesa, start, end);
            /*printf("UMA tex memory: %d\n", (int) (end - start));*/
        }
        else {
            const int numTMUs = fxMesa->haveTwoTMUs ? 2 : 1;
            int tmu;
            shared->umaTexMemory = GL_FALSE;
            for (tmu = 0; tmu < numTMUs; tmu++) {
                FxU32 start = FX_grTexMinAddress(fxMesa, tmu);
                FxU32 end = FX_grTexMaxAddress(fxMesa, tmu);
                shared->totalTexMem[tmu] = end - start;
                shared->freeTexMem[tmu] = end - start;
                shared->tmFree[tmu] = NewRangeNode(fxMesa, start, end);
                /*printf("Split tex memory: %d\n", (int) (end - start));*/
            }
        }

        shared->tmPool = NULL;
        fxMesa->glCtx->Shared->DriverData = shared;
        printf("Texture memory init UMA: %d\n", shared->umaTexMemory);
    }
}


/*
 * Clean-up texture memory before destroying context.
 */
void
tdfxTMClose(tdfxContextPtr fxMesa)
{
    if (fxMesa->glCtx->Shared->RefCount == 1) {
        /* refcount will soon go to zero, free our 3dfx stuff */
        struct tdfxSharedState *shared = (struct tdfxSharedState *) fxMesa->glCtx->Shared->DriverData;

        const int numTMUs = fxMesa->haveTwoTMUs ? 2 : 1;
        int tmu;
        tdfxMemRange *tmp, *next;

        /* Deallocate the pool of free tdfxMemRange nodes */
        tmp = shared->tmPool;
        while (tmp) {
            next = tmp->next;
            FREE(tmp);
            tmp = next;
        }

        /* Delete the texture memory block tdfxMemRange nodes */
        for (tmu = 0; tmu < numTMUs; tmu++) {
            tmp = shared->tmFree[tmu];
            while (tmp) {
                next = tmp->next;
                FREE(tmp);
                tmp = next;
            }
        }

        FREE(shared);
        fxMesa->glCtx->Shared->DriverData = NULL;
    }
}



#ifdef TEXSANITY
static void
fubar(void)
{
}

/*
 * Sanity Check
 */
static void
sanity(tdfxContextPtr fxMesa)
{
    tdfxMemRange *tmp, *prev, *pos;

    prev = 0;
    tmp = fxMesa->tmFree[0];
    while (tmp) {
        if (!tmp->startAddr && !tmp->endAddr) {
            fprintf(stderr, "Textures fubar\n");
            fubar();
        }
        if (tmp->startAddr >= tmp->endAddr) {
            fprintf(stderr, "Node fubar\n");
            fubar();
        }
        if (prev && (prev->startAddr >= tmp->startAddr ||
                     prev->endAddr > tmp->startAddr)) {
            fprintf(stderr, "Sorting fubar\n");
            fubar();
        }
        prev = tmp;
        tmp = tmp->next;
    }
    prev = 0;
    tmp = fxMesa->tmFree[1];
    while (tmp) {
        if (!tmp->startAddr && !tmp->endAddr) {
            fprintf(stderr, "Textures fubar\n");
            fubar();
        }
        if (tmp->startAddr >= tmp->endAddr) {
            fprintf(stderr, "Node fubar\n");
            fubar();
        }
        if (prev && (prev->startAddr >= tmp->startAddr ||
                     prev->endAddr > tmp->startAddr)) {
            fprintf(stderr, "Sorting fubar\n");
            fubar();
        }
        prev = tmp;
        tmp = tmp->next;
    }
}
#endif



/*
 * Delete a tdfxMemRange struct.
 * We keep a linked list of free/available tdfxMemRange structs to
 * avoid extra malloc/free calls.
 */
#if 0
static void
DeleteRangeNode_NoLock(struct TdfxSharedState *shared, tdfxMemRange *range)
{
    /* insert at head of list */
    range->next = shared->tmPool;
    shared->tmPool = range;
}
#endif

#define DELETE_RANGE_NODE(shared, range) \
    (range)->next = (shared)->tmPool;    \
    (shared)->tmPool = (range)


/*
 * When we've run out of texture memory we have to throw out an
 * existing texture to make room for the new one.  This function
 * determins the texture to throw out.
 */
static struct gl_texture_object *
FindOldestObject(tdfxContextPtr fxMesa, FxU32 tmu)
{
    const GLuint bindnumber = fxMesa->texBindNumber;
    struct gl_texture_object *oldestObj, *obj, *lowestPriorityObj;
    GLfloat lowestPriority;
    GLuint oldestAge;

    oldestObj = NULL;
    oldestAge = 0;

    lowestPriority = 1.0F;
    lowestPriorityObj = NULL;

    for (obj = fxMesa->glCtx->Shared->TexObjectList; obj; obj = obj->Next) {
        tdfxTexInfo *info = TDFX_TEXTURE_DATA(obj);

        if (info && info->isInTM &&
            ((info->whichTMU == tmu) || (info->whichTMU == TDFX_TMU_BOTH) ||
             (info->whichTMU == TDFX_TMU_SPLIT))) {
            GLuint age, lasttime;

            lasttime = info->lastTimeUsed;

            if (lasttime > bindnumber)
                age = bindnumber + (UINT_MAX - lasttime + 1); /* TO DO: check wrap around */
            else
                age = bindnumber - lasttime;

            if (age >= oldestAge) {
                oldestAge = age;
                oldestObj = obj;
            }

            /* examine priority */
            if (obj->Priority < lowestPriority) {
                lowestPriority = obj->Priority;
                lowestPriorityObj = obj;
            }
        }
    }

    if (lowestPriority < 1.0) {
        ASSERT(lowestPriorityObj);
        /*
        printf("discard %d pri=%f\n", lowestPriorityObj->Name, lowestPriority);
        */
        return lowestPriorityObj;
    }
    else {
        /*
        printf("discard %d age=%d\n", oldestObj->Name, oldestAge);
        */
        return oldestObj;
    }
}


/*
 * Find the address (offset?) at which we can store a new texture.
 * <tmu> is the texture unit.
 * <size> is the texture size in bytes.
 */
static FxU32
FindStartAddr(tdfxContextPtr fxMesa, FxU32 tmu, FxU32 size)
{
    struct gl_shared_state *mesaShared = fxMesa->glCtx->Shared;
    struct tdfxSharedState *shared = (struct tdfxSharedState *) mesaShared->DriverData;
    tdfxMemRange *prev, *block;
    FxU32 result;
    struct gl_texture_object *obj;

    if (shared->umaTexMemory) {
        assert(tmu == TDFX_TMU0);
    }

    _glthread_LOCK_MUTEX(mesaShared->Mutex);
    while (1) {
        prev = NULL;
        block = shared->tmFree[tmu];
        while (block) {
            if (block->endAddr - block->startAddr >= size) {
                /* The texture will fit here */
                result = block->startAddr;
                block->startAddr += size;
                if (block->startAddr == block->endAddr) {
                    /* Remove this node since it's empty */
                    if (prev) {
                        prev->next = block->next;
                    }
                    else {
                        shared->tmFree[tmu] = block->next;
                    }
                    DELETE_RANGE_NODE(shared, block);
                }
                shared->freeTexMem[tmu] -= size;
                _glthread_UNLOCK_MUTEX(mesaShared->Mutex);
                return result;
            }
            prev = block;
            block = block->next;
        }
        /* No free space. Discard oldest */
        obj = FindOldestObject(fxMesa, tmu);
        if (!obj) {
            /*gl_problem(NULL, "fx Driver: No space for texture\n");*/
            _glthread_UNLOCK_MUTEX(mesaShared->Mutex);
            return BAD_ADDRESS;
        }
        tdfxTMMoveOutTM_NoLock(fxMesa, obj);
        fxMesa->stats.texSwaps++;
    }

    /* never get here, but play it safe */
    _glthread_UNLOCK_MUTEX(mesaShared->Mutex);
    return BAD_ADDRESS;
}


/*
 * Remove the given tdfxMemRange node from hardware texture memory.
 */
static void
RemoveRange_NoLock(tdfxContextPtr fxMesa, FxU32 tmu, tdfxMemRange *range)
{
    struct gl_shared_state *mesaShared = fxMesa->glCtx->Shared;
    struct tdfxSharedState *shared = (struct tdfxSharedState *) mesaShared->DriverData;
    tdfxMemRange *block, *prev;

    if (shared->umaTexMemory) {
       assert(tmu == TDFX_TMU0);
    }

    if (!range)
        return;

    if (range->startAddr == range->endAddr) {
        DELETE_RANGE_NODE(shared, range);
        return;
    }
    shared->freeTexMem[tmu] += range->endAddr - range->startAddr;

    /* find position in linked list to insert this tdfxMemRange node */
    prev = NULL;
    block = shared->tmFree[tmu];
    while (block) {
        if (range->startAddr > block->startAddr) {
            prev = block;
            block = block->next;
        }
        else {
            break;
        }
    }

    /* Insert the free block, combine with adjacent blocks when possible */
    range->next = block;
    if (block) {
        if (range->endAddr == block->startAddr) {
            /* Combine */
            block->startAddr = range->startAddr;
            DELETE_RANGE_NODE(shared, range);
            range = block;
        }
    }
    if (prev) {
        if (prev->endAddr == range->startAddr) {
            /* Combine */
            prev->endAddr = range->endAddr;
            prev->next = range->next;
            DELETE_RANGE_NODE(shared, range);
        }
        else {
            prev->next = range;
        }
    }
    else {
        shared->tmFree[tmu] = range;
    }
}


static void
RemoveRange(tdfxContextPtr fxMesa, FxU32 tmu, tdfxMemRange *range)
{
    struct gl_shared_state *mesaShared = fxMesa->glCtx->Shared;
    _glthread_LOCK_MUTEX(mesaShared->Mutex);
    RemoveRange_NoLock(fxMesa, tmu, range);
    _glthread_UNLOCK_MUTEX(mesaShared->Mutex);
}


/*
 * Allocate space for a texture image.
 * <tmu> is the texture unit
 * <texmemsize> is the number of bytes to allocate
 */
static tdfxMemRange *
AllocTexMem(tdfxContextPtr fxMesa, FxU32 tmu, FxU32 texmemsize)
{
    FxU32 startAddr = FindStartAddr(fxMesa, tmu, texmemsize);
    if (startAddr == BAD_ADDRESS) {
        return NULL;
    }
    else {
        tdfxMemRange *range;
        range = NewRangeNode(fxMesa, startAddr, startAddr + texmemsize);
        return range;
    }
}



/*
 * Download (copy) the given texture data into the Voodoo's texture memory.
 * The texture memory must have already been allocated.
 * Called by fxTMMoveInTM_NoLock() and fxTMRestoreTextures().
 */
static void
DownloadTexture(tdfxContextPtr fxMesa, struct gl_texture_object *tObj)
{
    tdfxTexInfo *ti = TDFX_TEXTURE_DATA(tObj);
    int i, l;
    FxU32 targetTMU;

    assert(tObj);
    assert(ti);

    targetTMU = ti->whichTMU;

    switch (targetTMU) {
    case TDFX_TMU0:
    case TDFX_TMU1:
        if (ti->tm[targetTMU]) {
            for (i = FX_largeLodValue(ti->info), l = ti->minLevel;
                 i <= FX_smallLodValue(ti->info); i++, l++)
                FX_grTexDownloadMipMapLevel_NoLock(targetTMU,
                                                   ti->tm[targetTMU]->startAddr,
                                                   FX_valueToLod(i),
                                                   FX_largeLodLog2(ti->info),
                                                   FX_aspectRatioLog2(ti->info),
                                                   ti->info.format,
                                                   GR_MIPMAPLEVELMASK_BOTH,
                                                   ti->mipmapLevel[l].data);
        }
        break;
    case TDFX_TMU_SPLIT:
        if (ti->tm[TDFX_TMU0] && ti->tm[TDFX_TMU1]) {
            for (i = FX_largeLodValue(ti->info), l = ti->minLevel;
                 i <= FX_smallLodValue(ti->info); i++, l++) {
                FX_grTexDownloadMipMapLevel_NoLock(GR_TMU0,
                                                  ti->tm[TDFX_TMU0]->startAddr,
                                                  FX_valueToLod(i),
                                                  FX_largeLodLog2(ti->info),
                                                  FX_aspectRatioLog2(ti->info),
                                                  ti->info.format,
                                                  GR_MIPMAPLEVELMASK_ODD,
                                                  ti->mipmapLevel[l].data);

                FX_grTexDownloadMipMapLevel_NoLock(GR_TMU1,
                                                  ti->tm[TDFX_TMU1]->startAddr,
                                                  FX_valueToLod(i),
                                                  FX_largeLodLog2(ti->info),
                                                  FX_aspectRatioLog2(ti->info),
                                                  ti->info.format,
                                                  GR_MIPMAPLEVELMASK_EVEN,
                                                  ti->mipmapLevel[l].data);
            }
        }
        break;
    case TDFX_TMU_BOTH:
        if (ti->tm[TDFX_TMU0] && ti->tm[TDFX_TMU1]) {
            for (i = FX_largeLodValue(ti->info), l = ti->minLevel;
                 i <= FX_smallLodValue(ti->info); i++, l++) {
                FX_grTexDownloadMipMapLevel_NoLock(GR_TMU0,
                                                  ti->tm[TDFX_TMU0]->startAddr,
                                                  FX_valueToLod(i),
                                                  FX_largeLodLog2(ti->info),
                                                  FX_aspectRatioLog2(ti->info),
                                                  ti->info.format,
                                                  GR_MIPMAPLEVELMASK_BOTH,
                                                  ti->mipmapLevel[l].data);

                FX_grTexDownloadMipMapLevel_NoLock(GR_TMU1,
                                                  ti->tm[TDFX_TMU1]->startAddr,
                                                  FX_valueToLod(i),
                                                  FX_largeLodLog2(ti->info),
                                                  FX_aspectRatioLog2(ti->info),
                                                  ti->info.format,
                                                  GR_MIPMAPLEVELMASK_BOTH,
                                                  ti->mipmapLevel[l].data);
            }
        }
        break;
    default:
        fprintf(stderr,
            "fx Driver: internal error in DownloadTexture -> bad tmu (%d)\n",
            (int) targetTMU);
        return;  /* used to abort here */
    }
}



/*
 * Allocate space for the given texture in texture memory then
 * download (copy) it into that space.
 */
void
tdfxTMMoveInTM_NoLock( tdfxContextPtr fxMesa, struct gl_texture_object *tObj,
                       FxU32 targetTMU )
{
    tdfxTexInfo *ti = TDFX_TEXTURE_DATA(tObj);
    FxU32 texmemsize;

    if (MESA_VERBOSE & VERBOSE_DRIVER) {
        fprintf(stderr, "fxmesa: fxTMMoveInTM(%d)\n", tObj->Name);
    }

    fxMesa->stats.reqTexUpload++;

    if (!ti->validated) {
        gl_problem(NULL,
            "fx Driver: internal error in fxTMMoveInTM() -> not validated\n");
        return;  /* used to abort here */
    }

    if (ti->isInTM) {
        if (ti->whichTMU == targetTMU)
            return;
        if (targetTMU == TDFX_TMU_SPLIT || ti->whichTMU == TDFX_TMU_SPLIT) {
            tdfxTMMoveOutTM_NoLock(fxMesa, tObj);
        }
        else {
            if (ti->whichTMU == TDFX_TMU_BOTH)
                return;
            targetTMU = TDFX_TMU_BOTH;
        }
    }

    if (MESA_VERBOSE & (VERBOSE_DRIVER | VERBOSE_TEXTURE)) {
        fprintf(stderr,
                "fxmesa: downloading %x (%d) in texture memory in %d\n",
                (GLuint)(AnyPtr) tObj, tObj->Name, (int) targetTMU);
    }

    ti->whichTMU = targetTMU;

    switch (targetTMU) {
    case TDFX_TMU0:
    case TDFX_TMU1:
        texmemsize = FX_grTexTextureMemRequired_NoLock(GR_MIPMAPLEVELMASK_BOTH,
                                                       &(ti->info));
        ti->tm[targetTMU] = AllocTexMem(fxMesa, targetTMU, texmemsize);
        DownloadTexture(fxMesa, tObj);
        break;
    case TDFX_TMU_SPLIT:
        texmemsize = FX_grTexTextureMemRequired_NoLock(GR_MIPMAPLEVELMASK_ODD,
                                                       &(ti->info));
        ti->tm[TDFX_TMU0] = AllocTexMem(fxMesa, TDFX_TMU0, texmemsize);
        if (ti->tm[TDFX_TMU0])
           fxMesa->stats.memTexUpload += texmemsize;

        texmemsize = FX_grTexTextureMemRequired_NoLock(GR_MIPMAPLEVELMASK_EVEN,
                                                       &(ti->info));
        ti->tm[TDFX_TMU1] = AllocTexMem(fxMesa, TDFX_TMU1, texmemsize);
        DownloadTexture(fxMesa, tObj);
        break;
    case TDFX_TMU_BOTH:
        texmemsize = FX_grTexTextureMemRequired_NoLock(GR_MIPMAPLEVELMASK_BOTH,
                                                       &(ti->info));
        ti->tm[TDFX_TMU0] = AllocTexMem(fxMesa, TDFX_TMU0, texmemsize);
        if (ti->tm[TDFX_TMU0])
           fxMesa->stats.memTexUpload += texmemsize;

        texmemsize = FX_grTexTextureMemRequired_NoLock(GR_MIPMAPLEVELMASK_BOTH,
                                                       &(ti->info));
        ti->tm[TDFX_TMU1] = AllocTexMem(fxMesa, TDFX_TMU1, texmemsize);
        DownloadTexture(fxMesa, tObj);
        break;
    default:
        fprintf(stderr,
            "fx Driver: internal error in fxTMMoveInTM() -> bad tmu (%d)\n",
            (int) targetTMU);
        return;  /* used to abort here */
    }

    fxMesa->stats.texUpload++;

    ti->isInTM = GL_TRUE;
}

void
tdfxTMReloadMipMapLevel(GLcontext *ctx, struct gl_texture_object *tObj,
                        GLint level)
{
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
    tdfxTexInfo *ti = TDFX_TEXTURE_DATA(tObj);
    GrLOD_t lodlevel;
    FxU32 tmu;

    if (!ti->validated) {
        gl_problem(ctx, "internal error in fxTMReloadMipMapLevel() -> not validated\n");
        return;
    }

    tmu = ti->whichTMU;
    tdfxTMMoveInTM(fxMesa, tObj, tmu);

    tdfxTexGetInfo(ctx, ti->mipmapLevel[0].width, ti->mipmapLevel[0].height,
                   &lodlevel, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

#ifdef FX_GLIDE3
    lodlevel -= level;
#else
    lodlevel += level;
#endif
    switch (tmu) {
    case TDFX_TMU0:
    case TDFX_TMU1:
        FX_grTexDownloadMipMapLevel(fxMesa, tmu,
                                    ti->tm[tmu]->startAddr,
                                    FX_valueToLod(FX_lodToValue(lodlevel)),
                                    FX_largeLodLog2(ti->info),
                                    FX_aspectRatioLog2(ti->info),
                                    ti->info.format,
                                    GR_MIPMAPLEVELMASK_BOTH,
                                    ti->mipmapLevel[level].data);
        break;
    case TDFX_TMU_SPLIT:
        FX_grTexDownloadMipMapLevel(fxMesa, GR_TMU0,
                                    ti->tm[GR_TMU0]->startAddr,
                                    FX_valueToLod(FX_lodToValue(lodlevel)),
                                    FX_largeLodLog2(ti->info),
                                    FX_aspectRatioLog2(ti->info),
                                    ti->info.format,
                                    GR_MIPMAPLEVELMASK_ODD,
                                    ti->mipmapLevel[level].data);

        FX_grTexDownloadMipMapLevel(fxMesa, GR_TMU1,
                                    ti->tm[GR_TMU1]->startAddr,
                                    FX_valueToLod(FX_lodToValue(lodlevel)),
                                    FX_largeLodLog2(ti->info),
                                    FX_aspectRatioLog2(ti->info),
                                    ti->info.format,
                                    GR_MIPMAPLEVELMASK_EVEN,
                                    ti->mipmapLevel[level].data);
        break;
    case TDFX_TMU_BOTH:
        FX_grTexDownloadMipMapLevel(fxMesa, GR_TMU0,
                                    ti->tm[GR_TMU0]->startAddr,
                                    FX_valueToLod(FX_lodToValue(lodlevel)),
                                    FX_largeLodLog2(ti->info),
                                    FX_aspectRatioLog2(ti->info),
                                    ti->info.format,
                                    GR_MIPMAPLEVELMASK_BOTH,
                                    ti->mipmapLevel[level].data);

        FX_grTexDownloadMipMapLevel(fxMesa, GR_TMU1,
                                    ti->tm[GR_TMU1]->startAddr,
                                    FX_valueToLod(FX_lodToValue(lodlevel)),
                                    FX_largeLodLog2(ti->info),
                                    FX_aspectRatioLog2(ti->info),
                                    ti->info.format,
                                    GR_MIPMAPLEVELMASK_BOTH,
                                    ti->mipmapLevel[level].data);
        break;

    default:
        fprintf(stderr,
                "fx Driver: internal error in fxTMReloadMipMapLevel() -> wrong tmu (%d)\n",
                (int) tmu);
        break;
    }
}

#if	0
/*
 * This doesn't work.  It can't work for compressed textures.
 */
void
fxTMReloadSubMipMapLevel(GLcontext *ctx,
                         struct gl_texture_object *tObj,
                         GLint level, GLint yoffset, GLint height)
{
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
    tdfxTexInfo *ti = TDFX_TEXTURE_DATA(tObj);
    GrLOD_t lodlevel;
    unsigned short *data;
    GLint tmu;

    if (!ti->validated) {
       gl_problem(ctx, "fx Driver: internal error in fxTMReloadSubMipMapLevel() -> not validated\n");
       return;
    }

    tmu = (int) ti->whichTMU;
    tdfxTMMoveInTM(fxMesa, tObj, tmu);

    td fxTexGetInfo(ctx, ti->mipmapLevel[0].width, ti->mipmapLevel[0].height,
                    &lodlevel, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

    data = ti->mipmapLevel[level].data +
        yoffset * ti->mipmapLevel[level].width *
        ti->mipmapLevel[level].texelSize;

    switch (tmu) {
    case TDFX_TMU0:
    case TDFX_TMU1:
        FX_grTexDownloadMipMapLevelPartial(fxMesa, tmu,
                                           ti->tm[tmu]->startAddr,
                                           FX_valueToLod(FX_lodToValue
                                                         (lodlevel) + level),
                                           FX_largeLodLog2(ti->info),
                                           FX_aspectRatioLog2(ti->info),
                                           ti->info.format,
                                           GR_MIPMAPLEVELMASK_BOTH, data,
                                           yoffset, yoffset + height - 1);
        break;
    case TDFX_TMU_SPLIT:
        FX_grTexDownloadMipMapLevelPartial(fxMesa, GR_TMU0,
                                           ti->tm[TDFX_TMU0]->startAddr,
                                           FX_valueToLod(FX_lodToValue
                                                         (lodlevel) + level),
                                           FX_largeLodLog2(ti->info),
                                           FX_aspectRatioLog2(ti->info),
                                           ti->info.format,
                                           GR_MIPMAPLEVELMASK_ODD, data,
                                           yoffset, yoffset + height - 1);

        FX_grTexDownloadMipMapLevelPartial(fxMesa, GR_TMU1,
                                           ti->tm[TDFX_TMU1]->startAddr,
                                           FX_valueToLod(FX_lodToValue
                                                         (lodlevel) + level),
                                           FX_largeLodLog2(ti->info),
                                           FX_aspectRatioLog2(ti->info),
                                           ti->info.format,
                                           GR_MIPMAPLEVELMASK_EVEN, data,
                                           yoffset, yoffset + height - 1);
        break;
    case TDFX_TMU_BOTH:
        FX_grTexDownloadMipMapLevelPartial(fxMesa, GR_TMU0,
                                           ti->tm[TDFX_TMU0]->startAddr,
                                           FX_valueToLod(FX_lodToValue
                                                         (lodlevel) + level),
                                           FX_largeLodLog2(ti->info),
                                           FX_aspectRatioLog2(ti->info),
                                           ti->info.format,
                                           GR_MIPMAPLEVELMASK_BOTH, data,
                                           yoffset, yoffset + height - 1);

        FX_grTexDownloadMipMapLevelPartial(fxMesa, GR_TMU1,
                                           ti->tm[TDFX_TMU1]->startAddr,
                                           FX_valueToLod(FX_lodToValue
                                                         (lodlevel) + level),
                                           FX_largeLodLog2(ti->info),
                                           FX_aspectRatioLog2(ti->info),
                                           ti->info.format,
                                           GR_MIPMAPLEVELMASK_BOTH, data,
                                           yoffset, yoffset + height - 1);
        break;
    default:
        fprintf(stderr,
                "fx Driver: internal error in fxTMReloadSubMipMapLevel() -> wrong tmu (%d)\n",
                tmu);
        return;
    }
}
#endif


/*
 * Move the given texture out of hardware texture memory.
 * This deallocates the texture's memory space.
 */
void
tdfxTMMoveOutTM_NoLock( tdfxContextPtr fxMesa, struct gl_texture_object *tObj )
{
    struct gl_shared_state *mesaShared = fxMesa->glCtx->Shared;
    struct tdfxSharedState *shared = (struct tdfxSharedState *) mesaShared->DriverData;
    tdfxTexInfo *ti = TDFX_TEXTURE_DATA(tObj);

    if (MESA_VERBOSE & VERBOSE_DRIVER) {
        fprintf(stderr, "fxmesa: fxTMMoveOutTM(%x (%d))\n",
		(GLuint)(AnyPtr)tObj, tObj->Name);
    }

    if (!ti->isInTM)
        return;

    switch (ti->whichTMU) {
    case TDFX_TMU0:
    case TDFX_TMU1:
        RemoveRange_NoLock(fxMesa, ti->whichTMU, ti->tm[ti->whichTMU]);
        break;
    case TDFX_TMU_SPLIT:
    case TDFX_TMU_BOTH:
        assert(!shared->umaTexMemory);
        RemoveRange_NoLock(fxMesa, TDFX_TMU0, ti->tm[TDFX_TMU0]);
        RemoveRange_NoLock(fxMesa, TDFX_TMU1, ti->tm[TDFX_TMU1]);
        break;
    default:
        fprintf(stderr, "fx Driver: internal error in fxTMMoveOutTM()\n");
        return;
    }

    ti->isInTM = GL_FALSE;
    ti->whichTMU = TDFX_TMU_NONE;
}

/*
 * Called via glDeleteTexture to delete a texture object.
 */
void
tdfxTMFreeTexture(tdfxContextPtr fxMesa, struct gl_texture_object *tObj)
{
    tdfxTexInfo *ti = TDFX_TEXTURE_DATA(tObj);
    if (ti) {
        int i;
        tdfxTMMoveOutTM(fxMesa, tObj);
        for (i = 0; i < MAX_TEXTURE_LEVELS; i++) {
            if (ti->mipmapLevel[i].data) {
                FREE(ti->mipmapLevel[i].data);
                ti->mipmapLevel[i].data = NULL;
            }
        }
        FREE(ti);
        tObj->DriverData = NULL;
    }
}



/*
 * After a context switch this function will be called to restore
 * texture memory for the new context.
 */
void tdfxTMRestoreTextures_NoLock( tdfxContextPtr fxMesa )
{
   GLcontext *ctx = fxMesa->glCtx;
   struct gl_texture_object *tObj;
   int i;

   for ( tObj = ctx->Shared->TexObjectList ; tObj ; tObj = tObj->Next ) {
      tdfxTexInfo *ti = TDFX_TEXTURE_DATA( tObj );
      if ( ti && ti->isInTM ) {
	 for ( i = 0 ; i < MAX_TEXTURE_UNITS ; i++ ) {
	    if ( ctx->Texture.Unit[i].Current == tObj ) {
	       DownloadTexture( fxMesa, tObj );
	       break;
	    }
	 }
	 if ( i == MAX_TEXTURE_UNITS ) {
	    tdfxTMMoveOutTM_NoLock( fxMesa, tObj );
	 }
      }
   }
}
