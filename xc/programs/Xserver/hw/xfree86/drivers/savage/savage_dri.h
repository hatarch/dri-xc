/* $XFree86:  $ */

#ifndef _SAVAGE_DRI_H
#define _SAVAGE_DRI_H

#include "xf86drm.h"
#include "savage_common.h"

/* DRI Driver defaults */
#define SAVAGE_DEFAULT_AGP_MODE     1
#define SAVAGE_DEFAULT_AGP_SIZE     8 /* MB (must be a power of 2 and > 4MB) */
#define SAVAGE_DEFAULT_BUFFER_SIZE  2 /* MB (must be page aligned) */
#define SAVAGE_DEFAULT_AGP_TEX_SIZE 1 /* MB (must be page aligned) */

#define SAVAGE_DEFAULT_BCI_TIMEOUT   10000  /* usecs */

#define SAVAGE_AGP_MAX_MODE         4

typedef struct {
    /* DRI screen private data */
    int           deviceID;	/* PCI device ID */
    int           width;	/* Width in pixels of display */
    int           height;	/* Height in scanlines of display */
    int           depth;	/* Depth of display (8, 15, 16, 24) */
    int           bpp;		/* Bit depth of display (8, 16, 24, 32) */

    int           IsPCI;	/* Current card is a PCI card */
    int           AGPMode;

    int           frontOffset;  /* Start of front buffer */
    int           frontPitch;
    int           backOffset;   /* Start of shared back buffer */
    int           backPitch;
    int           depthOffset;  /* Start of shared depth buffer */
    int           depthPitch;
    int           textureOffset;/* Start of texture data in frame buffer */
    int           textureSize;
    int           log2TexGran;

    /* MMIO register data */
    drmHandle     registerHandle;
    drmSize       registerSize;

    /* BCI data */
    drmHandle     bciHandle;
    drmSize       bciSize;
    
    /* AGP Texture data */
    drmHandle     agpTexHandle;
    drmSize       agpTexMapSize;
    int           log2AGPTexGran;
    int           agpTexOffset;
    unsigned int  sarea_priv_offset;
} SAVAGEDRIRec, *SAVAGEDRIPtr;

#endif /* _SAVAGE_DRI_H */
