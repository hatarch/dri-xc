/* -*- mode: c; c-basic-offset: 3 -*-
 *
 * Copyright 2000 VA Linux Systems Inc., Fremont, California.
 *
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * VA LINUX SYSTEMS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF
 * OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
/* $XFree86$ */

/*
 * Original rewrite:
 *	Gareth Hughes <gareth@valinux.com>, 29 Sep - 1 Oct 2000
 *
 * Authors:
 *	Gareth Hughes <gareth@valinux.com>
 *	Brian Paul <brianp@valinux.com>
 *
 */

#include "image.h"
#include "texutil.h"
#include "texformat.h"
#include "teximage.h"
#include "texstore.h"
#include "tdfx_context.h"
#include "tdfx_tex.h"
#include "tdfx_texman.h"



static int
logbase2(int n)
{
    GLint i = 1;
    GLint log2 = 0;

    if (n < 0) {
        return -1;
    }

    while (n > i) {
        i *= 2;
        log2++;
    }
    if (i != n) {
        return -1;
    }
    else {
        return log2;
    }
}


/*
 * Compute various texture image parameters.
 * Input:  w, h - source texture width and height
 * Output:  lodlevel - Glide lod level token for the larger texture dimension
 *          aspectratio - Glide aspect ratio token
 *          sscale - S scale factor used during triangle setup
 *          tscale - T scale factor used during triangle setup
 *          wscale - OpenGL -> Glide image width scale factor
 *          hscale - OpenGL -> Glide image height scale factor
 *
 * Sample results:
 *      w    h       lodlevel               aspectRatio
 *     128  128  GR_LOD_LOG2_128 (=7)  GR_ASPECT_LOG2_1x1 (=0)
 *      64   64  GR_LOD_LOG2_64 (=6)   GR_ASPECT_LOG2_1x1 (=0)
 *      64   32  GR_LOD_LOG2_64 (=6)   GR_ASPECT_LOG2_2x1 (=1)
 *      32   64  GR_LOD_LOG2_64 (=6)   GR_ASPECT_LOG2_1x2 (=-1)
 *      32   32  GR_LOD_LOG2_32 (=5)   GR_ASPECT_LOG2_1x1 (=0)
 */
static void
tdfxTexGetInfo(const GLcontext *ctx, int w, int h,
               GrLOD_t *lodlevel, GrAspectRatio_t *aspectratio,
               float *sscale, float *tscale,
               int *wscale, int *hscale)
{
    int logw, logh, ar, lod, ws, hs;
    float s, t;

    ASSERT(w >= 1);
    ASSERT(h >= 1);

    logw = logbase2(w);
    logh = logbase2(h);
    ar = logw - logh;  /* aspect ratio = difference in log dimensions */

    /* Hardware only allows a maximum aspect ratio of 8x1, so handle
       |ar| > 3 by scaling the image and using an 8x1 aspect ratio */
    if (ar >= 0) {
        ASSERT(width >= height);
        lod = logw;
        s = 256.0;
        ws = 1;
        if (ar <= GR_ASPECT_LOG2_8x1) {
            t = 256 >> ar;
            hs = 1;
        }
        else {
            /* have to stretch image height */
            t = 32.0;
            hs = 1 << (ar - 3);
        }
    }
    else {
        ASSERT(width < height);
        lod = logh;
        t = 256.0;
        hs = 1;
        if (ar >= GR_ASPECT_LOG2_1x8) {
            s = 256 >> -ar;
            ws = 1;
        }
        else {
            /* have to stretch image width */
            s = 32.0;
            ws = 1 << (-ar - 3);
        }
    }

    if (ar < GR_ASPECT_LOG2_1x8)
        ar = GR_ASPECT_LOG2_1x8;
    else if (ar > GR_ASPECT_LOG2_8x1)
        ar = GR_ASPECT_LOG2_8x1;

    if (lodlevel)
        *lodlevel = (GrLOD_t) lod;
    if (aspectratio)
        *aspectratio = (GrAspectRatio_t) ar;
    if (sscale)
        *sscale = s;
    if (tscale)
        *tscale = t;
    if (wscale)
        *wscale = ws;
    if (hscale)
        *hscale = hs;
}


/*
 * We need to call this when a texture object's minification filter
 * or texture image sizes change.
 */
static void RevalidateTexture(GLcontext *ctx, struct gl_texture_object *tObj)
{
    tdfxTexInfo *ti = TDFX_TEXTURE_DATA(tObj);
    GLint minl, maxl;

    if (!ti)
       return;

    minl = maxl = tObj->BaseLevel;

    if (tObj->Image[minl]) {
       maxl = MIN2(tObj->MaxLevel, tObj->Image[minl]->MaxLog2);

       /* compute largeLodLog2, aspect ratio and texcoord scale factors */
       tdfxTexGetInfo(ctx, tObj->Image[minl]->Width, tObj->Image[minl]->Height,
                      &ti->info.largeLodLog2,
                      &ti->info.aspectRatioLog2,
                      &(ti->sScale), &(ti->tScale), NULL, NULL);
    }

    if (tObj->Image[maxl] && (tObj->MinFilter != GL_NEAREST) && (tObj->MinFilter != GL_LINEAR)) {
        /* mipmapping: need to compute smallLodLog2 */
        tdfxTexGetInfo(ctx, tObj->Image[maxl]->Width,
                       tObj->Image[maxl]->Height,
                       &ti->info.smallLodLog2, NULL,
                       NULL, NULL, NULL, NULL);
    }
    else {
        /* not mipmapping: smallLodLog2 = largeLodLog2 */
        ti->info.smallLodLog2 = ti->info.largeLodLog2;
        maxl = minl;
    }

    ti->minLevel = minl;
    ti->maxLevel = maxl;
    ti->info.data = NULL;
}


static tdfxTexInfo *
fxAllocTexObjData(tdfxContextPtr fxMesa)
{
    tdfxTexInfo *ti;

    if (!(ti = CALLOC(sizeof(tdfxTexInfo)))) {
        _mesa_problem(NULL, "tdfx driver: out of memory");
        return NULL;
    }

    ti->isInTM = GL_FALSE;

    ti->whichTMU = TDFX_TMU_NONE;

    ti->tm[TDFX_TMU0] = NULL;
    ti->tm[TDFX_TMU1] = NULL;

    ti->minFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
    ti->magFilt = GR_TEXTUREFILTER_BILINEAR;

    ti->sClamp = GR_TEXTURECLAMP_WRAP;
    ti->tClamp = GR_TEXTURECLAMP_WRAP;

    ti->mmMode = GR_MIPMAP_NEAREST;
    ti->LODblend = FXFALSE;

    return ti;
}


/*
 * Called via glBindTexture.
 */

void
tdfxDDBindTexture(GLcontext * ctx, GLenum target,
                  struct gl_texture_object *tObj)
{
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
    tdfxTexInfo *ti;

    if (MESA_VERBOSE & VERBOSE_DRIVER) {
        fprintf(stderr, "fxmesa: fxDDTexBind(%d,%p)\n", tObj->Name,
                tObj->DriverData);
    }

    if (target != GL_TEXTURE_2D)
        return;

    if (!tObj->DriverData) {
        tObj->DriverData = fxAllocTexObjData(fxMesa);
    }

    ti = TDFX_TEXTURE_DATA(tObj);
    ti->lastTimeUsed = fxMesa->texBindNumber++;

    fxMesa->new_state |= TDFX_NEW_TEXTURE;
}


/*
 * Called via glTexEnv.
 */
void
tdfxDDTexEnv(GLcontext * ctx, GLenum target, GLenum pname,
             const GLfloat * param)
{
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

    if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
        if (param)
            fprintf(stderr, "fxmesa: texenv(%x,%x)\n", pname,
                    (GLint) (*param));
        else
            fprintf(stderr, "fxmesa: texenv(%x)\n", pname);
    }

    fxMesa->new_state |= TDFX_NEW_TEXTURE;
}


/*
 * Called via glTexParameter.
 */
void
tdfxDDTexParameter(GLcontext * ctx, GLenum target,
                   struct gl_texture_object *tObj,
                   GLenum pname, const GLfloat * params)
{
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
    GLenum param = (GLenum) (GLint) params[0];
    tdfxTexInfo *ti;

    if (MESA_VERBOSE & VERBOSE_DRIVER) {
        fprintf(stderr, "fxmesa: fxDDTexParam(%d,%p,%x,%x)\n", tObj->Name,
                tObj->DriverData, pname, param);
    }

    if (target != GL_TEXTURE_2D)
        return;

    if (!tObj->DriverData)
        tObj->DriverData = fxAllocTexObjData(fxMesa);

    ti = TDFX_TEXTURE_DATA(tObj);

    switch (pname) {
    case GL_TEXTURE_MIN_FILTER:
        switch (param) {
        case GL_NEAREST:
            ti->mmMode = GR_MIPMAP_DISABLE;
            ti->minFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
            ti->LODblend = FXFALSE;
            break;
        case GL_LINEAR:
            ti->mmMode = GR_MIPMAP_DISABLE;
            ti->minFilt = GR_TEXTUREFILTER_BILINEAR;
            ti->LODblend = FXFALSE;
            break;
        case GL_NEAREST_MIPMAP_LINEAR:
            if (TDFX_IS_NAPALM(fxMesa)) {
                 if (fxMesa->haveTwoTMUs) {
                     ti->mmMode = GR_MIPMAP_NEAREST;
                     ti->LODblend = FXTRUE;
                 }
                 else {
                     ti->mmMode = GR_MIPMAP_NEAREST_DITHER;
                     ti->LODblend = FXFALSE;
                 }
                 ti->minFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
                 break;
            }
            /* XXX Voodoo3/Banshee mipmap blending seems to produce
             * incorrectly filtered colors for the smallest mipmap levels.
             * To work-around we fall-through here and use a different filter.
             */
        case GL_NEAREST_MIPMAP_NEAREST:
            ti->mmMode = GR_MIPMAP_NEAREST;
            ti->minFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
            ti->LODblend = FXFALSE;
            break;
        case GL_LINEAR_MIPMAP_LINEAR:
            if (TDFX_IS_NAPALM(fxMesa)) {
                if (fxMesa->haveTwoTMUs) {
                    ti->mmMode = GR_MIPMAP_NEAREST;
                    ti->LODblend = FXTRUE;
                }
                else {
                    ti->mmMode = GR_MIPMAP_NEAREST_DITHER;
                    ti->LODblend = FXFALSE;
                }
                ti->minFilt = GR_TEXTUREFILTER_BILINEAR;
                break;
            }
            /* XXX Voodoo3/Banshee mipmap blending seems to produce
             * incorrectly filtered colors for the smallest mipmap levels.
             * To work-around we fall-through here and use a different filter.
             */
        case GL_LINEAR_MIPMAP_NEAREST:
            ti->mmMode = GR_MIPMAP_NEAREST;
            ti->minFilt = GR_TEXTUREFILTER_BILINEAR;
            ti->LODblend = FXFALSE;
            break;
        default:
            break;
        }
        RevalidateTexture(ctx, tObj);
        fxMesa->new_state |= TDFX_NEW_TEXTURE;
        break;

    case GL_TEXTURE_MAG_FILTER:
        switch (param) {
        case GL_NEAREST:
            ti->magFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
            break;
        case GL_LINEAR:
            ti->magFilt = GR_TEXTUREFILTER_BILINEAR;
            break;
        default:
            break;
        }
        fxMesa->new_state |= TDFX_NEW_TEXTURE;
        break;

    case GL_TEXTURE_WRAP_S:
        switch (param) {
        case GL_CLAMP:
            ti->sClamp = GR_TEXTURECLAMP_CLAMP;
            break;
        case GL_REPEAT:
            ti->sClamp = GR_TEXTURECLAMP_WRAP;
            break;
        default:
            break;
        }
        fxMesa->new_state |= TDFX_NEW_TEXTURE;
        break;

    case GL_TEXTURE_WRAP_T:
        switch (param) {
        case GL_CLAMP:
            ti->tClamp = GR_TEXTURECLAMP_CLAMP;
            break;
        case GL_REPEAT:
            ti->tClamp = GR_TEXTURECLAMP_WRAP;
            break;
        default:
            break;
        }
        fxMesa->new_state |= TDFX_NEW_TEXTURE;
        break;

    case GL_TEXTURE_BORDER_COLOR:
        /* TO DO */
        break;
    case GL_TEXTURE_MIN_LOD:
        /* TO DO */
        break;
    case GL_TEXTURE_MAX_LOD:
        /* TO DO */
        break;
    case GL_TEXTURE_BASE_LEVEL:
        RevalidateTexture(ctx, tObj);
        break;
    case GL_TEXTURE_MAX_LEVEL:
        RevalidateTexture(ctx, tObj);
        break;

    default:
        break;
    }
}


/*
 * Called via glDeleteTextures to delete a texture object.
 * Here, we delete the Glide data associated with the texture.
 */
void
tdfxDDDeleteTexture(GLcontext * ctx, struct gl_texture_object *tObj)
{
    if (ctx && ctx->DriverCtx) {
        tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
        tdfxTMFreeTexture(fxMesa, tObj);
        fxMesa->new_state |= TDFX_NEW_TEXTURE;
    }
}


/*
 * Return true if texture is resident, false otherwise.
 */
GLboolean
tdfxDDIsTextureResident(GLcontext *ctx, struct gl_texture_object *tObj)
{
    tdfxTexInfo *ti = TDFX_TEXTURE_DATA(tObj);
    return (GLboolean) (ti && ti->isInTM);
}



/*
 * Convert a gl_color_table texture palette to Glide's format.
 */
static void
convertPalette(FxU32 data[256], const struct gl_color_table *table)
{
    const GLubyte *tableUB = (const GLubyte *) table->Table;
    GLint width = table->Size;
    FxU32 r, g, b, a;
    GLint i;

    ASSERT(table->TableType == GL_UNSIGNED_BYTE);

    switch (table->Format) {
    case GL_INTENSITY:
        for (i = 0; i < width; i++) {
            r = tableUB[i];
            g = tableUB[i];
            b = tableUB[i];
            a = tableUB[i];
            data[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }
        break;
    case GL_LUMINANCE:
        for (i = 0; i < width; i++) {
            r = tableUB[i];
            g = tableUB[i];
            b = tableUB[i];
            a = 255;
            data[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }
        break;
    case GL_ALPHA:
        for (i = 0; i < width; i++) {
            r = g = b = 255;
            a = tableUB[i];
            data[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }
        break;
    case GL_LUMINANCE_ALPHA:
        for (i = 0; i < width; i++) {
            r = g = b = tableUB[i * 2 + 0];
            a = tableUB[i * 2 + 1];
            data[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }
        break;
    case GL_RGB:
        for (i = 0; i < width; i++) {
            r = tableUB[i * 3 + 0];
            g = tableUB[i * 3 + 1];
            b = tableUB[i * 3 + 2];
            a = 255;
            data[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }
        break;
    case GL_RGBA:
        for (i = 0; i < width; i++) {
            r = tableUB[i * 4 + 0];
            g = tableUB[i * 4 + 1];
            b = tableUB[i * 4 + 2];
            a = tableUB[i * 4 + 3];
            data[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }
        break;
    }
}



void
tdfxDDTexturePalette(GLcontext * ctx, struct gl_texture_object *tObj)
{
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

    if (tObj) {
        /* per-texture palette */
        tdfxTexInfo *ti;
        if (!tObj->DriverData)
            tObj->DriverData = fxAllocTexObjData(fxMesa);
        ti = TDFX_TEXTURE_DATA(tObj);
        convertPalette(ti->palette.data, &tObj->Palette);
        /*tdfxTexInvalidate(ctx, tObj);*/
    }
    else {
        /* global texture palette */
        convertPalette(fxMesa->glbPalette.data, &ctx->Texture.Palette);
    }
    fxMesa->new_state |= TDFX_NEW_TEXTURE; /* XXX too heavy-handed */
}


/*
 * Given an OpenGL internal texture format, return the corresponding
 * Glide internal texture format and MesaIntTexFormat.
 * If allow32bpp is true, we'll return 32-bit texel formats when
 * appropriate.
 */
static const struct gl_texture_format *
tdfxTexGetFormat(GLenum intFormatHint, GLboolean allow32bpp,
                 GrTextureFormat_t *glideFormat)
{
    switch (intFormatHint) {
    case 1:
    case GL_LUMINANCE:
    case GL_LUMINANCE4:
    case GL_LUMINANCE8:
    case GL_LUMINANCE12:
    case GL_LUMINANCE16:
        if (glideFormat)
            *glideFormat = GR_TEXFMT_INTENSITY_8;
        return &_mesa_texformat_l8;
    case 2:
    case GL_LUMINANCE_ALPHA:
    case GL_LUMINANCE4_ALPHA4:
    case GL_LUMINANCE6_ALPHA2:
    case GL_LUMINANCE8_ALPHA8:
    case GL_LUMINANCE12_ALPHA4:
    case GL_LUMINANCE12_ALPHA12:
    case GL_LUMINANCE16_ALPHA16:
        if (glideFormat)
            *glideFormat = GR_TEXFMT_ALPHA_INTENSITY_88;
        return &_mesa_texformat_al88;
    case GL_INTENSITY:
    case GL_INTENSITY4:
    case GL_INTENSITY8:
    case GL_INTENSITY12:
    case GL_INTENSITY16:
        if (glideFormat)
            *glideFormat = GR_TEXFMT_ALPHA_8;
        return &_mesa_texformat_i8;
       break;
    case GL_ALPHA:
    case GL_ALPHA4:
    case GL_ALPHA8:
    case GL_ALPHA12:
    case GL_ALPHA16:
        if (glideFormat)
            *glideFormat = GR_TEXFMT_ALPHA_8;
        return &_mesa_texformat_a8;
    case GL_R3_G3_B2:
    case GL_RGB4:
    case GL_RGB5:
        if (glideFormat)
            *glideFormat = GR_TEXFMT_RGB_565;
        return &_mesa_texformat_rgb565;
    case 3:
    case GL_RGB:
    case GL_RGB8:
    case GL_RGB10:
    case GL_RGB12:
    case GL_RGB16:
        if (allow32bpp) {
            if (glideFormat)
                *glideFormat = GR_TEXFMT_ARGB_8888;
            return &_mesa_texformat_argb8888;
        }
        else {
            if (glideFormat)
                *glideFormat = GR_TEXFMT_RGB_565;
            return &_mesa_texformat_rgb565;
        }
        break;
    case GL_RGBA2:
    case GL_RGBA4:
        if (glideFormat)
            *glideFormat = GR_TEXFMT_ARGB_4444;
        return &_mesa_texformat_argb4444;
    case 4:
    case GL_RGBA:
    case GL_RGBA8:
    case GL_RGB10_A2:
    case GL_RGBA12:
    case GL_RGBA16:
        if (allow32bpp) {
            if (glideFormat)
                *glideFormat = GR_TEXFMT_ARGB_8888;
            return &_mesa_texformat_argb8888;
        }
        else {
            if (glideFormat)
                *glideFormat = GR_TEXFMT_ARGB_4444;
            return &_mesa_texformat_argb4444;
        }
        break;
    case GL_RGB5_A1:
        if (glideFormat)
            *glideFormat = GR_TEXFMT_ARGB_1555;
        return &_mesa_texformat_argb1555;
    case GL_COLOR_INDEX:
    case GL_COLOR_INDEX1_EXT:
    case GL_COLOR_INDEX2_EXT:
    case GL_COLOR_INDEX4_EXT:
    case GL_COLOR_INDEX8_EXT:
    case GL_COLOR_INDEX12_EXT:
    case GL_COLOR_INDEX16_EXT:
        if (glideFormat)
            *glideFormat = GR_TEXFMT_P_8;
        return &_mesa_texformat_ci8;
#if 000
    case GL_COMPRESSED_RGB_FXT1_3DFX:
        if (glideFormat)
            *glideFormat = GR_TEXFMT_ARGB_CMP_FXT1;
        return &_mesa_texformat_argb8888;
    case GL_COMPRESSED_RGBA_FXT1_3DFX:
        if (glideFormat)
            *glideFormat = GR_TEXFMT_ARGB_CMP_FXT1;
        return &_mesa_texformat_argb8888;
#endif
    default:
        _mesa_problem(NULL, "bad texture format in tdfxTexGetFormat()");
        return NULL;
    }
    return NULL;
}


/**********************************************************************/
/**** NEW TEXTURE IMAGE FUNCTIONS                                  ****/
/**********************************************************************/

static FxBool TexusFatalError = FXFALSE;
static FxBool TexusError = FXFALSE;

#define TX_DITHER_NONE                                  0x00000000

static void
fxTexusError(const char *string, FxBool fatal)
{
    _mesa_problem(NULL, string);
   /*
    * Just propagate the fatal value up.
    */
    TexusError = FXTRUE;
    TexusFatalError = fatal;
}


static const struct gl_texture_format *
choose_format(GLenum format, GLenum type)
{
   if (type == CHAN_TYPE) {
      switch (format) {
      case GL_ALPHA:
         return &_mesa_texformat_alpha;
      case GL_LUMINANCE:
         return &_mesa_texformat_luminance;
      case GL_LUMINANCE_ALPHA:
         return &_mesa_texformat_luminance_alpha;
      case GL_INTENSITY:
         return &_mesa_texformat_intensity;
      case GL_RGB:
         return &_mesa_texformat_rgb;
      case GL_RGBA:
         return &_mesa_texformat_rgba;
      case GL_COLOR_INDEX:
         return &_mesa_texformat_color_index;
      default:
         _mesa_problem(NULL, "Unexpected CHAN format in choose_format\n");
         return NULL;
      }
   }
   else if (format == GL_DEPTH_COMPONENT && type == GL_FLOAT) {
      return &_mesa_texformat_depth_component;
   }
   else {
         _mesa_problem(NULL, "Unexpected format/type in choose_format\n");
      return NULL;
   }
}


void
tdfxDDTexImage2D(GLcontext *ctx, GLenum target, GLint level,
               GLint internalFormat, GLint width, GLint height, GLint border,
               GLenum format, GLenum type, const GLvoid *pixels,
               const struct gl_pixelstore_attrib *packing,
               struct gl_texture_object *texObj,
               struct gl_texture_image *texImage)
{
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
    const GLboolean allow32bpt = TDFX_IS_NAPALM(fxMesa);
    GrTextureFormat_t gldformat;
    tdfxTexInfo *ti;
    tdfxMipMapLevel *mml;
    GLint dstWidth, dstHeight, wScale, hScale;
    GLint texSize;

    /*
    printf("TexImage id=%d int 0x%x  format 0x%x  type 0x%x  %dx%d\n",
           texObj->Name, texImage->IntFormat, format, type,
           texImage->Width, texImage->Height);
    */

    if (!texObj->DriverData)
        texObj->DriverData = fxAllocTexObjData(fxMesa);

    ti = TDFX_TEXTURE_DATA(texObj);
    mml = &ti->mipmapLevel[level];

    /* Determine the appropriate GL internal texel format and Glide format
     */
    texImage->TexFormat = tdfxTexGetFormat(texImage->TexFormat->BaseFormat,
                                           allow32bpt, &gldformat);
#if 0
    texImage->Type = 0; /* indicates a driver-specific format */
#endif

    /* Determine width and height scale factors for texture.
     * Remember, Glide is limited to 8:1 aspect ratios.
     */
    tdfxTexGetInfo(ctx,
                   texImage->Width, texImage->Height,
                   NULL,       /* lod level          */
                   NULL,       /* aspect ratio       */
                   NULL, NULL, /* sscale, tscale     */
                   &wScale, &hScale);

    /* rescaled size: */
    dstWidth = texImage->Width * wScale;
    dstHeight = texImage->Height * hScale;

    if (texImage->IsCompressed) {
        texSize = tdfxDDCompressedImageSize(ctx,
                                            texImage->TexFormat->BaseFormat,
                                            2,
                                            texImage->Width,
                                            texImage->Height,
                                            1);
    }
    else {
        texSize = dstWidth * dstHeight * texImage->TexFormat->TexelBytes;
    }

    /* allocate storage for texture image */
    assert(!texImage->Data);
    texImage->Data = MALLOC(texSize);
    if (!texImage->Data) {
        _mesa_error(ctx, GL_OUT_OF_MEMORY, "glTexImage2D");
        return;
    }

    mml->width = dstWidth;
    mml->height = dstHeight;
    ti->info.format = gldformat;
    tdfxTMMoveOutTM(fxMesa, texObj);

    if (!ctx->_ImageTransferState &&
        dstWidth == width &&
        dstHeight == height) {
       /* Common case: no image transfer ops and no image rescaling */
        GLboolean b;
        b = _mesa_convert_texsubimage2d(texImage->TexFormat->BaseFormat,
                                        0, 0, /* xoffset, yoffset */
                                        width, height,
                                        width, /* dst image width (stride) */
                                        format, type, packing,
                                        pixels, texImage->Data);
        assert(b); /* this should have worked */
    }
    else {
        /* Need to do pixel transfer ops and/or image rescaling */
        GLenum simpleFormat = _mesa_base_tex_format(ctx, internalFormat);
        GLint comps = _mesa_components_in_format(simpleFormat);
        GLubyte *tempImage;

        tempImage = MALLOC(width * height * comps * sizeof(GLubyte));
        if (!tempImage) {
            _mesa_error(ctx, GL_OUT_OF_MEMORY, "glTexImage2D");
            return;
        }

        /* Apply pixel transfer ops and convert image format to something
         * simple (format = simpleFormat, type = CHAN_TYPE).
         */
        _mesa_transfer_teximage(ctx, 2,			/* dimensions */
                                simpleFormat,		/* base int format */
                                texImage->TexFormat,
                                tempImage,		/* dest addr */
                                width, height, 1,	/* src size */
                                0, 0, 0,		/* dst offsets */
                                width * comps,		/* dstRowStride */
                                0, 			/* dstImageStride */
                                format, type, pixels, packing /* src info */);

        if (dstWidth != width || dstHeight != height) {
            GLboolean b;
            const struct gl_texture_format *texFormat
                = choose_format(simpleFormat, CHAN_TYPE);
            GLvoid *rescaledImage = MALLOC(dstWidth * dstHeight * comps *
                                           sizeof(GLubyte));
            if (!rescaledImage) {
                _mesa_error(ctx, GL_OUT_OF_MEMORY, "glTexImage2D");
                return;
            }
            _mesa_rescale_teximage2d(texFormat,
                                  width, height, dstWidth, dstHeight,
                                  tempImage, rescaledImage);

            b = _mesa_convert_texsubimage2d(texImage->TexFormat->BaseFormat,
                                            0, 0, /* xoffset, yoffset */
                                            dstWidth, dstHeight,
                                            dstWidth,   /* destImageWidth */
                                            simpleFormat, /* source format */
                                            CHAN_TYPE,    /* source type */
                                            &_mesa_native_packing,
                                            rescaledImage, texImage->Data);
            assert(b);
            FREE(rescaledImage);
        }
        else {
            /* rescale not needed */
            GLboolean b;
            b = _mesa_convert_texsubimage2d(texImage->TexFormat->BaseFormat,
                                            0, 0, /* xoffset, yoffset */
                                            dstWidth, dstHeight,
                                            dstWidth,   /* destImageWidth */
                                            simpleFormat, /* source format */
                                            CHAN_TYPE,    /* source type */
                                            &_mesa_native_packing,
                                            tempImage, texImage->Data);
            assert(b);
        }
        FREE(tempImage);
    }

    RevalidateTexture(ctx, texObj);

    ti->reloadImages = GL_TRUE;
    fxMesa->new_state |= TDFX_NEW_TEXTURE;
}


void
tdfxDDTexSubImage2D(GLcontext *ctx, GLenum target, GLint level,
                    GLint xoffset, GLint yoffset,
                    GLsizei width, GLsizei height,
                    GLenum format, GLenum type,
                    const GLvoid *pixels,
                    const struct gl_pixelstore_attrib *packing,
                    struct gl_texture_object *texObj,
                    struct gl_texture_image *texImage )
{
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
    tdfxTexInfo *ti;
    GLint wScale, hScale;
    tdfxMipMapLevel *mml;

    if (target != GL_TEXTURE_2D)
        return;

    /* Must have an existing texture image! */
    assert(texImage->Data);
    assert(texObj->DriverData);

    /*
    printf("TexSubImage id=%d lvl=%d int=0x%x format=0x%x type=0x%x  x=%d y=%d w=%d h=%d fullW=%d fullH=%d\n",
           texObj->Name, level,
           texImage->BaseFormat, format, type, xoffset, yoffset, width, height,
           texImage->Width, texImage->Height);
    */

    ti = TDFX_TEXTURE_DATA(texObj);
    mml = &ti->mipmapLevel[level];

    assert(mml->width >= texImage->Width);
    assert(mml->height >= texImage->Height);
    wScale = mml->width / texImage->Width;
    hScale = mml->height / texImage->Height;

    if (!ctx->_ImageTransferState && 
        texImage->Width == mml->width &&
        texImage->Height == mml->height) {
        /* Common case: no pixel transfer ops or image rescale */
        GLboolean b;
        b = _mesa_convert_texsubimage2d(texImage->TexFormat->BaseFormat,
                                        xoffset, yoffset,
                                        width, height,
                                        mml->width,
                                        format, type, packing,
                                        pixels, texImage->Data);
        assert(b);
    }
    else {
        /* Incoming image might need scale/bias or is in an uncommon format
         * that _mesa_convert_texsubimage() can't deal with.  Convert it to
         * a simpler format now.
         */

        GLenum simpleFormat = _mesa_base_tex_format(ctx, texImage->TexFormat->BaseFormat);
        GLint comps = _mesa_components_in_format(simpleFormat);
        GLubyte *tempImage;

        tempImage = MALLOC(width * height * comps * sizeof(GLubyte));

        /* Apply pixel transfer ops and convert image format to something
         * simple (format = simpleFormat, type = CHAN_TYPE).
         */
        _mesa_transfer_teximage(ctx, 2,			/* dimensions */
                                simpleFormat,		/* base int format */
                                texImage->TexFormat,
                                tempImage,		/* dest addr */
                                width, height, 1,	/* src size */
                                0, 0, 0,		/* dst offsets */
                                width * comps,		/* dstRowStride */
                                0,			/* dstImageStride */
                                format, type, pixels, packing /* src info */ );

        if (texImage->Width != mml->width || texImage->Height != mml->height) {
            /* Upscale image to accomodate Glide's image aspect limitations. */
            GLboolean b;
            const GLint newWidth = width * wScale;
            const GLint newHeight = height *hScale;
            GLvoid *rescaledImage = MALLOC(newWidth * newHeight
                                           * texImage->TexFormat->TexelBytes);
            if (!rescaledImage) {
                _mesa_error(ctx, GL_OUT_OF_MEMORY, "glTexSubImage2D");
                return;
            }
            _mesa_rescale_teximage2d(texImage->TexFormat,
                                     width, height, newWidth, newHeight,
                                     tempImage, rescaledImage);
            b = _mesa_convert_texsubimage2d(texImage->TexFormat->BaseFormat,
                                            xoffset * wScale, yoffset * hScale,
                                            newWidth, newHeight,
                                            mml->width,   /* destImageWidth */
                                            simpleFormat, /* source format */
                                            CHAN_TYPE,    /* source type */
                                            &_mesa_native_packing,
                                            rescaledImage, texImage->Data);
            assert(b);
            FREE(rescaledImage);
        }
        else {
            GLboolean b;
            b = _mesa_convert_texsubimage2d(texImage->TexFormat->BaseFormat,
                                            xoffset, yoffset,
                                            width, height,
                                            mml->width,
                                            simpleFormat, CHAN_TYPE,
                                            &_mesa_native_packing,
                                            tempImage, texImage->Data);
            assert(b);
        }
        FREE(tempImage);
    }

    ti->reloadImages = GL_TRUE; /* signal the image needs to be reloaded */
    fxMesa->new_state |= TDFX_NEW_TEXTURE;  /* XXX this might be a bit much */
}



/**********************************************************************/
/**** COMPRESSED TEXTURE IMAGE FUNCTIONS                           ****/
/**********************************************************************/

#if 0000
GLboolean
tdfxDDCompressedTexImage2D( GLcontext *ctx, GLenum target,
                            GLint level, GLsizei imageSize,
                            const GLvoid *data,
                            struct gl_texture_object *texObj,
                            struct gl_texture_image *texImage,
                            GLboolean *retainInternalCopy)
{
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
    const GLboolean allow32bpt = TDFX_IS_NAPALM(fxMesa);
    GrTextureFormat_t gldformat;
    tdfxTexInfo *ti;
    tdfxMipMapLevel *mml;
    GLint dstWidth, dstHeight, wScale, hScale, texelSize;
    MesaIntTexFormat intFormat;
    GLboolean isCompressedFormat;
    GLsizei texSize;

    if (target != GL_TEXTURE_2D || texImage->Border > 0)
        return GL_FALSE;

    if (!texObj->DriverData)
        texObj->DriverData = fxAllocTexObjData(fxMesa);

    ti = TDFX_TEXTURE_DATA(texObj);
    mml = &ti->mipmapLevel[level];

    isCompressedFormat = tdfxDDIsCompressedGlideFormatMacro(texImage->IntFormat);
    if (!isCompressedFormat) {
        _mesa_error(ctx, GL_INVALID_ENUM, "glCompressedTexImage2D(format)");
        return GL_FALSE;
    }
    /* Determine the apporpriate GL internal texel format, Mesa internal
     * texel format, and texelSize (bytes) given the user's internal
     * texture format hint.
     */
    tdfxTexGetFormat(texImage->IntFormat, allow32bpt,
                     &gldformat, &intFormat, &texelSize);

    /* Determine width and height scale factors for texture.
     * Remember, Glide is limited to 8:1 aspect ratios.
     */
    tdfxTexGetInfo(ctx,
                   texImage->Width, texImage->Height,
                   NULL,       /* lod level          */
                   NULL,       /* aspect ratio       */
                   NULL, NULL, /* sscale, tscale     */
                   &wScale, &hScale);
    dstWidth = texImage->Width * wScale;
    dstHeight = texImage->Height * hScale;
    /* housekeeping */
    _mesa_set_teximage_component_sizes(intFormat, texImage);

    texSize = tdfxDDCompressedImageSize(ctx,
                                        texImage->IntFormat,
                                        2,
                                        texImage->Width,
                                        texImage->Height,
                                        1);
    if (texSize != imageSize) {
        _mesa_error(ctx, GL_INVALID_VALUE, "glCompressedTexImage2D(texSize)");
        return GL_FALSE;
    }

    /* allocate new storage for texture image, if needed */
    if (!mml->data || mml->glideFormat != gldformat ||
        mml->width != dstWidth || mml->height != dstHeight ||
        texSize != mml->dataSize) {
        if (mml->data) {
            FREE(mml->data);
        }
        mml->data = MALLOC(texSize);
        if (!mml->data) {
            return GL_FALSE;
        }
        mml->texelSize = texelSize;
        mml->glideFormat = gldformat;
        mml->width = dstWidth;
        mml->height = dstHeight;
        tdfxTMMoveOutTM(fxMesa, texObj);
        /*tdfxTexInvalidate(ctx, texObj);*/
    }

    /* save the texture data */
    MEMCPY(mml->data, data, imageSize);

    RevalidateTexture(ctx, texObj);

    ti->reloadImages = GL_TRUE;
    fxMesa->new_state |= TDFX_NEW_TEXTURE;

    *retainInternalCopy = GL_FALSE;
    return GL_TRUE;
}

GLboolean
tdfxDDCompressedTexSubImage2D( GLcontext *ctx, GLenum target,
                               GLint level, GLint xoffset,
                               GLint yoffset, GLsizei width,
                               GLint height, GLenum format,
                               GLsizei imageSize, const GLvoid *data,
                               struct gl_texture_object *texObj,
                               struct gl_texture_image *texImage )
{
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
    tdfxTexInfo *ti;
    tdfxMipMapLevel *mml;

    /*
     * We punt if we are not replacing the entire image.  This
     * is allowed by the spec.
     */
    if ((xoffset != 0) && (yoffset != 0)
        && (width != texImage->Width)
        && (height != texImage->Height)) {
        return GL_FALSE;
    }

    ti = TDFX_TEXTURE_DATA(texObj);
    mml = &ti->mipmapLevel[level];
    if (imageSize != mml->dataSize) {
        return GL_FALSE;
    }
    MEMCPY(data, mml->data, imageSize);

    ti->reloadImages = GL_TRUE;
    fxMesa->new_state |= TDFX_NEW_TEXTURE;

    return GL_TRUE;
}
#endif



#if	0
static void
PrintTexture(int w, int h, int c, const GLubyte * data)
{
    int i, j;
    for (i = 0; i < h; i++) {
        for (j = 0; j < w; j++) {
            if (c == 2)
                printf("%02x %02x  ", data[0], data[1]);
            else if (c == 3)
                printf("%02x %02x %02x  ", data[0], data[1], data[2]);
            data += c;
        }
        printf("\n");
    }
}
#endif


GLboolean
tdfxDDTestProxyTexImage(GLcontext *ctx, GLenum target,
                        GLint level, GLint internalFormat,
                        GLenum format, GLenum type,
                        GLint width, GLint height,
                        GLint depth, GLint border)
{
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
    struct gl_shared_state *mesaShared = fxMesa->glCtx->Shared;
    struct tdfxSharedState *shared = (struct tdfxSharedState *) mesaShared->DriverData;

    switch (target) {
    case GL_PROXY_TEXTURE_1D:
        return GL_TRUE;  /* software rendering */
    case GL_PROXY_TEXTURE_2D:
        {
            struct gl_texture_object *tObj;
            tdfxTexInfo *ti;
            int memNeeded;

            tObj = ctx->Texture.Proxy2D;
            if (!tObj->DriverData)
                tObj->DriverData = fxAllocTexObjData(fxMesa);
            ti = TDFX_TEXTURE_DATA(tObj);

            /* assign the parameters to test against */
            tObj->Image[level]->Width = width;
            tObj->Image[level]->Height = height;
            tObj->Image[level]->Border = border;
#if 0
            tObj->Image[level]->IntFormat = internalFormat;
#endif
            if (level == 0) {
               /* don't use mipmap levels > 0 */
               tObj->MinFilter = tObj->MagFilter = GL_NEAREST;
            }
            else {
               /* test with all mipmap levels */
               tObj->MinFilter = GL_LINEAR_MIPMAP_LINEAR;
               tObj->MagFilter = GL_NEAREST;
            }
            RevalidateTexture(ctx, tObj);

            /*
            printf("small lodlog2 0x%x\n", ti->info.smallLodLog2);
            printf("large lodlog2 0x%x\n", ti->info.largeLodLog2);
            printf("aspect ratio 0x%x\n", ti->info.aspectRatioLog2);
            printf("glide format 0x%x\n", ti->info.format);
            printf("data %p\n", ti->info.data);
            printf("lodblend %d\n", (int) ti->LODblend);
            */

            /* determine where texture will reside */
            if (ti->LODblend && !shared->umaTexMemory) {
                /* XXX GR_MIPMAPLEVELMASK_BOTH might not be right, but works */
                memNeeded = FX_grTexTextureMemRequired_NoLock(
                                        GR_MIPMAPLEVELMASK_BOTH, &(ti->info));
            }
            else {
                /* XXX GR_MIPMAPLEVELMASK_BOTH might not be right, but works */
                memNeeded = FX_grTexTextureMemRequired_NoLock(
                                        GR_MIPMAPLEVELMASK_BOTH, &(ti->info));
            }
            /*
            printf("Proxy test %d > %d\n", memNeeded, shared->totalTexMem[0]);
            */
            if (memNeeded > shared->totalTexMem[0])
                return GL_FALSE;
            else
                return GL_TRUE;
        }
    case GL_PROXY_TEXTURE_3D:
        return GL_TRUE;  /* software rendering */
    default:
        return GL_TRUE;  /* never happens, silence compiler */
    }
}


#if 000
/*
 * This is called from _mesa_GetCompressedTexImage.  We just
 * copy out the compressed data.
 */
void
tdfxDDGetCompressedTexImage( GLcontext *ctx, GLenum target,
                             GLint lod, void *image,
                             const struct gl_texture_object *texObj,
                             struct gl_texture_image *texImage )
{
    tdfxTexInfo *ti;
    tdfxMipMapLevel *mml;

    if (target != GL_TEXTURE_2D)
        return;

    if (!texObj->DriverData)
        return;

    ti = TDFX_TEXTURE_DATA(texObj);
    mml = &ti->mipmapLevel[lod];
    if (mml->data) {
        MEMCPY(image, mml->data, mml->dataSize);
    }
}
#endif

/*
 * Calculate a specific texture format given a generic
 * texture format.
 */
GLint
tdfxDDSpecificCompressedTexFormat(GLcontext *ctx,
                                  GLint internalFormat,
                                  GLint numDimensions)
{
    if (numDimensions != 2) {
        return internalFormat;
    }
   /*
    * If we don't have pointers to the functions, then
    * we drop back to uncompressed format.  The logic
    * in Mesa proper handles this for us.
    *
    * This is just to ease the transition to a Glide with
    * the texus2 library.
    */
    if (!txImgQuantizeProc || !txImgDequantizeFXT1Proc) {
        return internalFormat;
    }
    switch (internalFormat) {
    case GL_COMPRESSED_RGB_ARB:
        return GL_COMPRESSED_RGB_FXT1_3DFX;
    case GL_COMPRESSED_RGBA_ARB:
        return GL_COMPRESSED_RGBA_FXT1_3DFX;
    }
    return internalFormat;
}

/*
 * Calculate a specific texture format given a generic
 * texture format.
 */
GLint
tdfxDDBaseCompressedTexFormat(GLcontext *ctx,
                              GLint internalFormat)
{
    switch (internalFormat) {
    case GL_COMPRESSED_RGB_FXT1_3DFX:
        return GL_RGB;
    case GL_COMPRESSED_RGBA_FXT1_3DFX:
        return GL_RGBA;
    }
    return -1;
}

/*
 * Tell us if an image is compressed.  The real work is done
 * in a macro, but we need to have a function to create a
 * function pointer.
 */
GLboolean
tdfxDDIsCompressedFormat(GLcontext *ctx, GLint internalFormat)
{
    return tdfxDDIsCompressedFormatMacro(internalFormat);
}


/*
 * Calculate the image size of a compressed texture.
 *
 * The current compressed format, the FXT1 family, all
 * map 8x32 texel blocks into 128 bits.
 *
 * We return 0 if we can't calculate the size.
 *
 * Glide would report this out to us, but we don't have
 * exactly the right parameters.
 */
GLsizei
tdfxDDCompressedImageSize(GLcontext *ctx,
                          GLenum intFormat,
                          GLuint numDimensions,
                          GLuint width,
                          GLuint height,
                          GLuint depth)
{
    if (numDimensions != 2) {
        return 0;
    }
    switch (intFormat) {
    case GL_COMPRESSED_RGB_FXT1_3DFX:
    case GL_COMPRESSED_RGBA_FXT1_3DFX:
       /*
        * Round height and width to multiples of 4 and 8,
        * divide the resulting product by 32 to get the number
        * of blocks, and multiply by 32 = 128/8 to get the.
        * number of bytes required.  That is to say, just
        * return the product.  Remember that we are returning
        * bytes, not texels, so we have shrunk the texture
        * by a factor of the texel size.
        */
        width = (width   + 0x7) &~ 0x7;
        height = (height + 0x3) &~ 0x3;
        return width * height;
    }
    return 0;
}
