/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

/*
 *  Memory range from startAddr to endAddr-1
 */
typedef struct mem_range {
   struct mem_range *next;
   FxU32 startAddr, endAddr;
} mem_range_t;


typedef struct {
   GLsizei		width, height;	/* image size */
   GLint		texelSize;	/* How many bytes to a texel */
   GrTextureFormat_t	glideFormat;	/* Glide image format */
   unsigned short	*data;		/* Glide-formated texture image */
   FxU32		dataSize;	/* Count of the data size */
}
tdfxMipMapLevel;


#define TDFX_NUM_TMU		2


typedef struct tdfxTexInfo_t
{
   struct tdfxTexInfo *next;
   struct gl_texture_object *tObj;

   GLuint lastTimeUsed;
   FxU32 whichTMU;
   GLboolean isInTM;

   GrAspectRatio_t aspectRatio;
   tdfxMipMapLevel mipmapLevel[MAX_TEXTURE_LEVELS];

   mem_range_t *tm[TDFX_NUM_TMU];

   GLint minLevel, maxLevel;
   GLint baseLevelInternalFormat;

   GrTexInfo info;

   GrTextureFilterMode_t minFilt;
   GrTextureFilterMode_t maxFilt;
   FxBool LODblend;

   GrTextureClampMode_t sClamp;
   GrTextureClampMode_t tClamp;

   GrMipMapMode_t mmMode;

   GLfloat sScale, tScale;
   GLint int_sScale, int_tScale; /* x86 floating point trick for
				  * multiplication by powers of 2.
				  * Used in tdfxfasttmp.h
				  */
   GuTexPalette palette;

   GLboolean fixedPalette;
   GLboolean validated;
}
tdfxTexInfo;
