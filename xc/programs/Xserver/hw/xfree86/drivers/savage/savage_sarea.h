/* $XFree86:  $ */

#ifndef _SAVAGE_SAREA_H
#define _SAVAGE_SAREA_H

/* WARNING: If you change any of these defines, make sure to change
 * the kernel include file as well (savage_drm.h)
 */
#ifndef __SAVAGE_SAREA_DEFINES__
#define __SAVAGE_SAREA_DEFINES__

/* Keep these small for testing */
#define SAVAGE_NR_SAREA_CLIPRECTS	12

/* There are 2 heaps (local/AGP).  Each region within a heap is a
 * minimum of 64k, and there are at most 64 of them per heap.
 */
#define SAVAGE_CARD_HEAP		0
#define SAVAGE_AGP_HEAP			1
#define SAVAGE_NR_TEX_HEAPS		2
#define SAVAGE_NR_TEX_REGIONS		64
#define SAVAGE_LOG_TEX_GRANULARITY	16

#define SAVAGE_MAX_TEXTURE_LEVELS	10
#define SAVAGE_MAX_TEXTURE_UNITS	2

#define SAVAGE_BUFFER_SIZE		65536

#endif /* __SAVAGE_SAREA_DEFINES__ */

typedef struct {
    unsigned int blue;
    unsigned int green;
    unsigned int red;
    unsigned int alpha;
} savage_color_regs_t;

typedef struct {
    /* Context state */

    /* Vertex format state */

    /* Line state */

    /* Bumpmap state */

    /* Mask state */

    /* Viewport state */

    /* Setup state */

    /* Misc state */
} savage_context_regs_t;

/* Setup registers for each texture unit */
typedef struct {
    unsigned int tex_cntl;
    unsigned int tex_addr;
    unsigned int tex_blend_cntl;
} savage_texture_regs_t;

typedef struct {
    unsigned char next, prev;	/* indices to form a circular LRU  */
    unsigned char in_use;	/* owned by a client, or free? */
    int age;			/* tracked by clients to update local LRU's */
} savage_tex_region_t;

/* WARNING: Do not change the SAREA structure without changing the kernel
 * as well.
 */
typedef struct {
    /* The channel for communication of state information to the kernel
     * on firing a vertex buffer.
     */
    savage_context_regs_t	ContextState;
    savage_texture_regs_t	TexState[SAVAGE_MAX_TEXTURE_UNITS];
    unsigned int dirty;
    unsigned int vertsize;
    unsigned int vc_format;

    /* The current cliprects, or a subset thereof.
     */
    XF86DRIClipRectRec boxes[SAVAGE_NR_SAREA_CLIPRECTS];
    unsigned int nbox;

    /* Counters for throttling of rendering clients.
     */
    unsigned int last_frame;
    unsigned int last_dispatch;

    /* Maintain an LRU of contiguous regions of texture space.  If you
     * think you own a region of texture memory, and it has an age
     * different to the one you set, then you are mistaken and it has
     * been stolen by another client.  If global texAge hasn't changed,
     * there is no need to walk the list.
     *
     * These regions can be used as a proxy for the fine-grained texture
     * information of other clients - by maintaining them in the same
     * lru which is used to age their own textures, clients have an
     * approximate lru for the whole of global texture space, and can
     * make informed decisions as to which areas to kick out.  There is
     * no need to choose whether to kick out your own texture or someone
     * else's - simply eject them all in LRU order.
     */
				/* Last elt is sentinal */
    savage_tex_region_t texList[SAVAGE_NR_TEX_HEAPS][SAVAGE_NR_TEX_REGIONS+1];
				/* last time texture was uploaded */
    int texAge[SAVAGE_NR_TEX_HEAPS];

    int ctxOwner;		/* last context to upload state */
} SAVAGESAREAPriv, *SAVAGESAREAPrivPtr;

#endif /* _SAVAGE_SAREA_H */
