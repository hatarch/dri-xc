/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/ati/radeon_accel.c,v 1.23 2001/11/24 14:38:19 tsi Exp $ */
/*
 * Copyright 2000 ATI Technologies Inc., Markham, Ontario, and
 *                VA Linux Systems Inc., Fremont, California.
 *
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation on the rights to use, copy, modify, merge,
 * publish, distribute, sublicense, and/or sell copies of the Software,
 * and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the
 * next paragraph) shall be included in all copies or substantial
 * portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NON-INFRINGEMENT.  IN NO EVENT SHALL ATI, VA LINUX SYSTEMS AND/OR
 * THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 */

/*
 * Authors:
 *   Kevin E. Martin <martin@valinux.com>
 *   Rickard E. Faith <faith@valinux.com>
 *   Alan Hourihane <ahourihane@valinux.com>
 *   Michel Dänzer <michel@daenzer.net>
 *
 * Credits:
 *
 *   Thanks to Ani Joshi <ajoshi@shell.unixbox.com> for providing source
 *   code to his Radeon driver.  Portions of this file are based on the
 *   initialization code for that driver.
 *
 * References:
 *
 * !!!! FIXME !!!!
 *   RAGE 128 VR/ RAGE 128 GL Register Reference Manual (Technical
 *   Reference Manual P/N RRG-G04100-C Rev. 0.04), ATI Technologies: April
 *   1999.
 *
 *   RAGE 128 Software Development Manual (Technical Reference Manual P/N
 *   SDK-G04000 Rev. 0.01), ATI Technologies: June 1999.
 *
 * Notes on unimplemented XAA optimizations:
 *
 *   SetClipping:   This has been removed as XAA expects 16bit registers
 *                  for full clipping.
 *   TwoPointLine:  The Radeon supports this. Not Bresenham.
 *   DashedLine with non-power-of-two pattern length: Apparently, there is
 *                  no way to set the length of the pattern -- it is always
 *                  assumed to be 8 or 32 (or 1024?).
 *   ScreenToScreenColorExpandFill: See p. 4-17 of the Technical Reference
 *                  Manual where it states that monochrome expansion of frame
 *                  buffer data is not supported.
 *   CPUToScreenColorExpandFill, direct: The implementation here uses a hybrid
 *                  direct/indirect method.  If we had more data registers,
 *                  then we could do better.  If XAA supported a trigger write
 *                  address, the code would be simpler.
 *   Color8x8PatternFill: Apparently, an 8x8 color brush cannot take an 8x8
 *                  pattern from frame buffer memory.
 *   ImageWrites:   Same as CPUToScreenColorExpandFill
 *
 */

				/* Driver data structures */
#include "radeon.h"
#include "radeon_probe.h"
#include "radeon_reg.h"
#include "radeon_version.h"
#ifdef XF86DRI
#define _XF86DRI_SERVER_
#include "radeon_dri.h"
#include "radeon_sarea.h"

#define ACCEL_PREAMBLE		RING_LOCALS;				\
				unsigned char *RADEONMMIO = info->MMIO;	\
				if (info->directRenderingEnabled)	\
					RADEONCP_REFRESH(pScrn, info)
#define BEGIN_ACCEL(n)		if (info->directRenderingEnabled)	\
					BEGIN_RING( 2*(n) );		\
				else					\
					RADEONWaitForFifo( pScrn, (n))
#define OUT_ACCEL_REG(reg, val)	if (info->directRenderingEnabled)	\
					OUT_RING_REG(reg, val);		\
				else					\
					OUTREG(reg, val)
#define FINISH_ACCEL()		if (info->directRenderingEnabled)	\
					ADVANCE_RING()

#else

#define ACCEL_PREAMBLE		unsigned char *RADEONMMIO = info->MMIO
#define BEGIN_ACCEL(n)		RADEONWaitForFifo( pScrn, (n))
#define OUT_ACCEL_REG(reg, val)	OUTREG(reg, val)
#define FINISH_ACCEL()

#endif

				/* Line support */
#include "miline.h"

				/* X and server generic header files */
#include "xf86.h"

static struct {
    int rop;
    int pattern;
} RADEON_ROP[] = {
    { RADEON_ROP3_ZERO, RADEON_ROP3_ZERO }, /* GXclear        */
    { RADEON_ROP3_DSa,  RADEON_ROP3_DPa  }, /* Gxand          */
    { RADEON_ROP3_SDna, RADEON_ROP3_PDna }, /* GXandReverse   */
    { RADEON_ROP3_S,    RADEON_ROP3_P    }, /* GXcopy         */
    { RADEON_ROP3_DSna, RADEON_ROP3_DPna }, /* GXandInverted  */
    { RADEON_ROP3_D,    RADEON_ROP3_D    }, /* GXnoop         */
    { RADEON_ROP3_DSx,  RADEON_ROP3_DPx  }, /* GXxor          */
    { RADEON_ROP3_DSo,  RADEON_ROP3_DPo  }, /* GXor           */
    { RADEON_ROP3_DSon, RADEON_ROP3_DPon }, /* GXnor          */
    { RADEON_ROP3_DSxn, RADEON_ROP3_PDxn }, /* GXequiv        */
    { RADEON_ROP3_Dn,   RADEON_ROP3_Dn   }, /* GXinvert       */
    { RADEON_ROP3_SDno, RADEON_ROP3_PDno }, /* GXorReverse    */
    { RADEON_ROP3_Sn,   RADEON_ROP3_Pn   }, /* GXcopyInverted */
    { RADEON_ROP3_DSno, RADEON_ROP3_DPno }, /* GXorInverted   */
    { RADEON_ROP3_DSan, RADEON_ROP3_DPan }, /* GXnand         */
    { RADEON_ROP3_ONE,  RADEON_ROP3_ONE  }  /* GXset          */
};

extern int gRADEONEntityIndex;

/* The FIFO has 64 slots.  This routines waits until at least `entries' of
   these slots are empty. */
void RADEONWaitForFifoFunction(ScrnInfoPtr pScrn, int entries)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           i;

    for (;;) {
	for (i = 0; i < RADEON_TIMEOUT; i++) {
	    info->fifo_slots =
		INREG(RADEON_RBBM_STATUS) & RADEON_RBBM_FIFOCNT_MASK;
	    if (info->fifo_slots >= entries) return;
	}
	RADEONTRACE(("FIFO timed out: %d entries, stat=0x%08x\n",
		     INREG(RADEON_RBBM_STATUS) & RADEON_RBBM_FIFOCNT_MASK,
		     INREG(RADEON_RBBM_STATUS)));
	xf86DrvMsg(pScrn->scrnIndex, X_ERROR,
		   "FIFO timed out, resetting engine...\n");
	RADEONEngineReset(pScrn);
	RADEONEngineRestore(pScrn);
#ifdef XF86DRI
	if (info->directRenderingEnabled) {
	    RADEONCP_RESET(pScrn, info);
	    RADEONCP_START(pScrn, info);
	}
#endif
    }
}

/* Wait for the graphics engine to be completely idle: the FIFO has
   drained, the Pixel Cache is flushed, and the engine is idle.  This is a
   standard "sync" function that will make the hardware "quiescent". */
void RADEONWaitForIdle(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           i;

    RADEONTRACE(("WaitForIdle (entering): %d entries, stat=0x%08x\n",
		     INREG(RADEON_RBBM_STATUS) & RADEON_RBBM_FIFOCNT_MASK,
		     INREG(RADEON_RBBM_STATUS)));

    RADEONWaitForFifoFunction(pScrn, 64);

    for (;;) {
	for (i = 0; i < RADEON_TIMEOUT; i++) {
	    if (!(INREG(RADEON_RBBM_STATUS) & RADEON_RBBM_ACTIVE)) {
		RADEONEngineFlush(pScrn);
		return;
	    }
	}
	RADEONTRACE(("Idle timed out: %d entries, stat=0x%08x\n",
		     INREG(RADEON_RBBM_STATUS) & RADEON_RBBM_FIFOCNT_MASK,
		     INREG(RADEON_RBBM_STATUS)));
	xf86DrvMsg(pScrn->scrnIndex, X_ERROR,
		   "Idle timed out, resetting engine...\n");
	RADEONEngineReset(pScrn);
	RADEONEngineRestore(pScrn);
#ifdef XF86DRI
	if (info->directRenderingEnabled) {
	    RADEONCP_RESET(pScrn, info);
	    RADEONCP_START(pScrn, info);
	}
#endif
    }
}

#ifdef XF86DRI
/* Wait until the CP is completely idle: the FIFO has drained and the
 * CP is idle.
 */
static void RADEONCPWaitForIdle(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    int ret, i;

#ifdef RADEON_DRI_REINIT
    if (!info->directRenderingEnabled) {
	RADEONWaitForIdle(pScrn);
	return;
    }
#endif

    FLUSH_RING();

    for (;;) {
	do {
            i = 0;
            do {
                ret = drmCommandNone(info->drmFD, DRM_RADEON_CP_IDLE);
            } while ( ret && errno == EBUSY && i++ < RADEON_IDLE_RETRY );
	    if (ret && ret != -EBUSY) {
		xf86DrvMsg(pScrn->scrnIndex, X_ERROR,
			   "%s: CP idle %d\n", __FUNCTION__, ret);
	    }
	} while ((ret == -EBUSY) && (i++ < RADEON_TIMEOUT));

	if (ret == 0) return;

	xf86DrvMsg(pScrn->scrnIndex, X_ERROR,
		   "Idle timed out, resetting engine...\n");
	RADEONEngineReset(pScrn);
	RADEONEngineRestore(pScrn);

	/* Always restart the engine when doing CP 2D acceleration */
	RADEONCP_RESET(pScrn, info);
	RADEONCP_START(pScrn, info);
    }
}

int RADEONCPStop(ScrnInfoPtr pScrn,  RADEONInfoPtr info)
{
    drmRadeonCPStop stop;
    int ret, i;

    stop.flush = 1;
    stop.idle = 1;

    ret = drmCommandWrite(info->drmFD, DRM_RADEON_CP_STOP, &stop, 
                         sizeof(drmRadeonCPStop));

    if ( ret == 0 ) {
        return 0;
    } else if ( errno != EBUSY ) {
        return -errno;
    }

    stop.flush = 0;
 
    i = 0;
    do {
        ret = drmCommandWrite(info->drmFD, DRM_RADEON_CP_STOP, &stop, 
                              sizeof(drmRadeonCPStop));
    } while ( ret && errno == EBUSY && i++ < RADEON_IDLE_RETRY );

    if ( ret == 0 ) {
        return 0;
    } else if ( errno != EBUSY ) {
        return -errno;
    }

    stop.idle = 0;

    if (drmCommandWrite(info->drmFD, DRM_RADEON_CP_STOP,
                        &stop, sizeof(drmRadeonCPStop))) {
        return -errno;
    } else {
        return 0;
    }
}
#endif

/* Flush all dirty data in the Pixel Cache to memory. */
void RADEONEngineFlush(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           i;

    OUTREGP(RADEON_RB2D_DSTCACHE_CTLSTAT, RADEON_RB2D_DC_FLUSH_ALL,
						~RADEON_RB2D_DC_FLUSH_ALL);
    for (i = 0; i < RADEON_TIMEOUT; i++) {
	if (!(INREG(RADEON_RB2D_DSTCACHE_CTLSTAT) & RADEON_RB2D_DC_BUSY)) break;
    }
}

/* Reset graphics card to known state. */
void RADEONEngineReset(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    CARD32        clock_cntl_index;
    CARD32        mclk_cntl;
    CARD32        rbbm_soft_reset;
    CARD32        host_path_cntl;

    RADEONEngineFlush(pScrn);

    clock_cntl_index = INREG(RADEON_CLOCK_CNTL_INDEX);
    mclk_cntl        = INPLL(pScrn, RADEON_MCLK_CNTL);

    OUTPLL(RADEON_MCLK_CNTL, (mclk_cntl |
			      RADEON_FORCEON_MCLKA |
			      RADEON_FORCEON_MCLKB |
			      RADEON_FORCEON_YCLKA |
			      RADEON_FORCEON_YCLKB |
			      RADEON_FORCEON_MC |
			      RADEON_FORCEON_AIC));

    /*Soft resetting HDP thru RBBM_SOFT_RESET register can
      cause some unexpected behaviour on some machines.
      Here we use RADEON_HOST_PATH_CNTL to reset it.*/ 
    host_path_cntl   = INREG(RADEON_HOST_PATH_CNTL);

    rbbm_soft_reset   = INREG(RADEON_RBBM_SOFT_RESET);

    OUTREG(RADEON_RBBM_SOFT_RESET, rbbm_soft_reset |
				   RADEON_SOFT_RESET_CP |
				   RADEON_SOFT_RESET_HI |
				   RADEON_SOFT_RESET_SE |
				   RADEON_SOFT_RESET_RE |
				   RADEON_SOFT_RESET_PP |
				   RADEON_SOFT_RESET_E2 |
				   RADEON_SOFT_RESET_RB );
    INREG(RADEON_RBBM_SOFT_RESET);
    OUTREG(RADEON_RBBM_SOFT_RESET, rbbm_soft_reset & (CARD32)
				 ~(RADEON_SOFT_RESET_CP |
				   RADEON_SOFT_RESET_HI |
				   RADEON_SOFT_RESET_SE |
				   RADEON_SOFT_RESET_RE |
				   RADEON_SOFT_RESET_PP |
				   RADEON_SOFT_RESET_E2 |
				   RADEON_SOFT_RESET_RB ));
    INREG(RADEON_RBBM_SOFT_RESET);

    OUTREG(RADEON_HOST_PATH_CNTL, host_path_cntl | RADEON_HDP_SOFT_RESET);
    INREG(RADEON_HOST_PATH_CNTL);
    OUTREG(RADEON_HOST_PATH_CNTL, host_path_cntl);

    OUTREG(RADEON_RBBM_SOFT_RESET,  rbbm_soft_reset);

    OUTREG(RADEON_CLOCK_CNTL_INDEX, clock_cntl_index);
    OUTPLL(RADEON_MCLK_CNTL,        mclk_cntl);

}

/* Restore the acceleration hardware to its previous state. */
void RADEONEngineRestore(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           pitch64;

    RADEONTRACE(("EngineRestore (%d/%d)\n",
		 info->CurrentLayout.pixel_code,
		 info->CurrentLayout.bitsPerPixel));

    RADEONWaitForFifo(pScrn, 1);
    /* turn of all automatic flushing - we'll do it all */
    OUTREG(RADEON_RB2D_DSTCACHE_MODE, 0);

    pitch64 = ((pScrn->displayWidth * (pScrn->bitsPerPixel / 8) + 0x3f)) >> 6;

    RADEONWaitForFifo(pScrn, 1);
    OUTREG(RADEON_DEFAULT_OFFSET, (INREG(RADEON_DEFAULT_OFFSET) & 0xC0000000) |
				  (pitch64 << 22));

    RADEONWaitForFifo(pScrn, 1);
#if X_BYTE_ORDER == X_BIG_ENDIAN
    OUTREGP(RADEON_DP_DATATYPE,
	    RADEON_HOST_BIG_ENDIAN_EN, ~RADEON_HOST_BIG_ENDIAN_EN);
#else
    OUTREGP(RADEON_DP_DATATYPE, 0, ~RADEON_HOST_BIG_ENDIAN_EN);
#endif

    /* restore SURFACE_CNTL */
    OUTREG(RADEON_SURFACE_CNTL, info->ModeReg.surface_cntl);

    RADEONWaitForFifo(pScrn, 1);
    OUTREG(RADEON_DEFAULT_SC_BOTTOM_RIGHT, (RADEON_DEFAULT_SC_RIGHT_MAX
					    | RADEON_DEFAULT_SC_BOTTOM_MAX));
    RADEONWaitForFifo(pScrn, 1);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
				       | RADEON_GMC_BRUSH_SOLID_COLOR
				       | RADEON_GMC_SRC_DATATYPE_COLOR));

    RADEONWaitForFifo(pScrn, 7);
    OUTREG(RADEON_DST_LINE_START,    0);
    OUTREG(RADEON_DST_LINE_END,      0);
    OUTREG(RADEON_DP_BRUSH_FRGD_CLR, 0xffffffff);
    OUTREG(RADEON_DP_BRUSH_BKGD_CLR, 0x00000000);
    OUTREG(RADEON_DP_SRC_FRGD_CLR,   0xffffffff);
    OUTREG(RADEON_DP_SRC_BKGD_CLR,   0x00000000);
    OUTREG(RADEON_DP_WRITE_MASK,     0xffffffff);

    RADEONWaitForIdle(pScrn);
}

/* This callback is required for multiheader cards using XAA */
static
void RADEONRestoreAccelState(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    CARD32 pitch64;
    RADEONEntPtr pRADEONEnt;
    DevUnion* pPriv;

    pPriv = xf86GetEntityPrivate(pScrn->entityList[0],
            gRADEONEntityIndex);
    pRADEONEnt = pPriv->ptr;
    if(pRADEONEnt->IsDRIEnabled)
    {
        /*not working yet*/
        /*
        RADEONInfoPtr info0 = RADEONPTR(pRADEONEnt->pPrimaryScrn);
        RADEONCP_TO_MMIO(pRADEONEnt->pPrimaryScrn, info0);
        */
    }
    pitch64 = ((pScrn->displayWidth * (pScrn->bitsPerPixel / 8) + 0x3f)) >> 6;

    OUTREG(RADEON_DEFAULT_OFFSET, (pScrn->fbOffset>>10) |
				  (pitch64 << 22));

    /* FIXME: May need to restore other things, 
       like BKGD_CLK FG_CLK...*/

    RADEONWaitForIdle(pScrn);

}

/* This callback is required for multiheader cards using XAA */
#ifdef XF86DRI
static
void RADEONRestoreCPAccelState(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    /*xf86DrvMsg(pScrn->scrnIndex, X_INFO, "===>RestoreCP\n");*/

    RADEONWaitForFifo(pScrn, 1);
    OUTREG( RADEON_DEFAULT_OFFSET, info->frontPitchOffset);

    RADEONWaitForIdle(pScrn);

    /*Not working yet*/
    /*
    RADEONMMIO_TO_CP(pScrn, info);
    */
   
    /* FIXME: May need to restore other things, 
       like BKGD_CLK FG_CLK...*/

}
#endif 

/* Initialize the acceleration hardware. */
static void RADEONEngineInit(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    RADEONTRACE(("EngineInit (%d/%d)\n",
		 info->CurrentLayout.pixel_code,
		 info->CurrentLayout.bitsPerPixel));

    OUTREG(RADEON_RB3D_CNTL, 0);
#if defined(__powerpc__)
#if defined(XF86_DRI)
    if(!info->directRenderinEnabled)
#endif
    {
	OUTREG(RADEON_MC_FB_LOCATION, 0xffff0000);
    	OUTREG(RADEON_MC_AGP_LOCATION, 0xfffff000);
    }
#endif
    RADEONEngineReset(pScrn);

    switch (info->CurrentLayout.pixel_code) {
    case 8:  info->datatype = 2; break;
    case 15: info->datatype = 3; break;
    case 16: info->datatype = 4; break;
    case 24: info->datatype = 5; break;
    case 32: info->datatype = 6; break;
    default:
	RADEONTRACE(("Unknown depth/bpp = %d/%d (code = %d)\n",
		     info->CurrentLayout.depth,
		     info->CurrentLayout.bitsPerPixel,
		     info->CurrentLayout.pixel_code));
    }
    info->pitch = ((info->CurrentLayout.displayWidth / 8) *
		   (info->CurrentLayout.pixel_bytes == 3 ? 3 : 1));

    RADEONTRACE(("Pitch for acceleration = %d\n", info->pitch));

    info->dp_gui_master_cntl =
	((info->datatype << RADEON_GMC_DST_DATATYPE_SHIFT)
	 | RADEON_GMC_CLR_CMP_CNTL_DIS);

#ifdef XF86DRI
    info->sc_left         = 0x00000000;
    info->sc_right        = RADEON_DEFAULT_SC_RIGHT_MAX;
    info->sc_top          = 0x00000000;
    info->sc_bottom       = RADEON_DEFAULT_SC_BOTTOM_MAX;

    info->re_top_left     = 0x00000000;
    info->re_width_height = ((0x7ff << RADEON_RE_WIDTH_SHIFT) |
			     (0x7ff << RADEON_RE_HEIGHT_SHIFT));

    info->aux_sc_cntl     = 0x00000000;
#endif

    RADEONEngineRestore(pScrn);
}


/* Setup for XAA mono 8x8 pattern color expansion.  Patterns with
   transparency use `bg == -1'.  This routine is only used if the XAA
   pixmap cache is turned on.

   Tests: xtest XFree86/fllrctngl (no other test will test this routine with
                                   both transparency and non-transparency)
*/
static void RADEONSetupForMono8x8PatternFill(ScrnInfoPtr pScrn,
					     int patternx, int patterny,
					     int fg, int bg, int rop,
					     unsigned int planemask)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char pattern[8];
    ACCEL_PREAMBLE;

    /* Take care of endianness */
    pattern[0] = patternx & 0xff;		pattern[1] = (patternx & 0xff00) >> 8;
    pattern[2] = (patternx & 0xff0000) >> 16;	pattern[3] = (patternx & 0xff000000) >> 24;
    pattern[4] = patterny & 0xff;		pattern[5] = (patterny & 0xff00) >> 8;
    pattern[6] = (patterny & 0xff0000) >> 16;	pattern[7] = (patterny & 0xff000000) >> 24;

    BEGIN_ACCEL( (bg == -1) ? 5 : 6 );

    OUT_ACCEL_REG(RADEON_DP_GUI_MASTER_CNTL, info->dp_gui_master_cntl_clipping =
					     (info->dp_gui_master_cntl
					      | (bg == -1
						 ? RADEON_GMC_BRUSH_8X8_MONO_FG_LA
						 : RADEON_GMC_BRUSH_8X8_MONO_FG_BG)
					      | RADEON_ROP[rop].pattern));
    OUT_ACCEL_REG(RADEON_DP_WRITE_MASK,      planemask);
    OUT_ACCEL_REG(RADEON_DP_BRUSH_FRGD_CLR,  fg);
    if (bg != -1) {
	OUT_ACCEL_REG(RADEON_DP_BRUSH_BKGD_CLR, bg);
    }
    OUT_ACCEL_REG(RADEON_BRUSH_DATA0,        *(CARD32 *)&pattern[0]);
    OUT_ACCEL_REG(RADEON_BRUSH_DATA1,        *(CARD32 *)&pattern[4]);

    FINISH_ACCEL();

    info->trans_color = -1;
}

/* Subsequent XAA 8x8 pattern color expansion.  Because they are used in
   the setup function, `patternx' and `patterny' are not used here. */
static void RADEONSubsequentMono8x8PatternFillRect(ScrnInfoPtr pScrn,
						   int patternx, int patterny,
						   int x, int y, int w, int h)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    BEGIN_ACCEL( 3 );

    OUT_ACCEL_REG(RADEON_BRUSH_Y_X,        (patterny << 8) | patternx);
    OUT_ACCEL_REG(RADEON_DST_Y_X,          (y << 16) | x);
    OUT_ACCEL_REG(RADEON_DST_HEIGHT_WIDTH, (h << 16) | w);

    FINISH_ACCEL();
}


#if 0
/* Setup for XAA color 8x8 pattern fill.

   Tests: xtest XFree86/fllrctngl (with Mono8x8PatternFill off)
*/
static void RADEONSetupForColor8x8PatternFill(ScrnInfoPtr pScrn,
					      int patx, int paty,
					      int rop, unsigned int planemask,
					      int trans_color)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    ErrorF("Color8x8 %d %d %d\n", trans_color, patx, paty);

    RADEONWaitForFifo(pScrn, 3);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, info->dp_gui_master_cntl_clipping =
				      (info->dp_gui_master_cntl
				       | RADEON_GMC_BRUSH_8x8_COLOR
				       | RADEON_GMC_SRC_DATATYPE_COLOR
				       | RADEON_ROP[rop].pattern
				       | RADEON_DP_SRC_SOURCE_MEMORY));
    OUTREG(RADEON_DP_WRITE_MASK,      planemask);
    OUTREG(RADEON_SRC_Y_X, (paty << 16) | patx);

    RADEONSetTransparency(pScrn, trans_color);
}

/* Subsequent XAA 8x8 pattern color expansion. */
static void RADEONSubsequentColor8x8PatternFillRect(ScrnInfoPtr pScrn,
						    int patx, int paty,
						    int x, int y, int w, int h)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    ErrorF("Color8x8 %d,%d %d,%d %d %d\n", patx, paty, x, y, w, h);

    RADEONWaitForFifo(pScrn, 4);
    OUTREG(RADEON_BRUSH_Y_X, (paty << 16) | patx);
    OUTREG(RADEON_DST_Y_X, (y << 16) | x);
    OUTREG(RADEON_DST_HEIGHT_WIDTH, (h << 16) | w);
}
#endif


/* Setup for XAA SolidFill. */
static void RADEONSetupForSolidFill(ScrnInfoPtr pScrn,
				    int color, int rop,
				    unsigned int planemask)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    BEGIN_ACCEL( 4 );

    OUT_ACCEL_REG( RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
					       | RADEON_GMC_BRUSH_SOLID_COLOR
					       | RADEON_GMC_SRC_DATATYPE_COLOR
					       | RADEON_ROP[rop].pattern) );
    OUT_ACCEL_REG( RADEON_DP_BRUSH_FRGD_CLR,  color );
    OUT_ACCEL_REG( RADEON_DP_WRITE_MASK,      planemask );
    OUT_ACCEL_REG( RADEON_DP_CNTL,	      (RADEON_DST_X_LEFT_TO_RIGHT |
					       RADEON_DST_Y_TOP_TO_BOTTOM) );

    FINISH_ACCEL();
}

/* Subsequent XAA SolidFillRect.

   Tests: xtest CH06/fllrctngl, xterm
*/
static void RADEONSubsequentSolidFillRect(ScrnInfoPtr pScrn,
					  int x, int y, int w, int h)
{
    RADEONInfoPtr info  = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    BEGIN_ACCEL( 2 );

    OUT_ACCEL_REG( RADEON_DST_Y_X,          (y << 16) | x );
    OUT_ACCEL_REG( RADEON_DST_WIDTH_HEIGHT, (w << 16) | h );

    FINISH_ACCEL();
}


static void RADEONSetTransparency(ScrnInfoPtr pScrn, int trans_color)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);

    if ((trans_color != -1) || (info->XAAForceTransBlit == TRUE)) {
	ACCEL_PREAMBLE;

	BEGIN_ACCEL( 3 );

	OUT_ACCEL_REG( RADEON_CLR_CMP_CLR_SRC, trans_color );
	OUT_ACCEL_REG( RADEON_CLR_CMP_MASK,    RADEON_CLR_CMP_MSK );
	/* Mmmm, Seems as though the transparency compare is opposite to r128
	 * It should only draw when source != trans_color,
	 * this is the opposite of that. */
	OUT_ACCEL_REG( RADEON_CLR_CMP_CNTL,    (RADEON_SRC_CMP_EQ_COLOR |
						RADEON_CLR_CMP_SRC_SOURCE) );

	FINISH_ACCEL();
    }
}


/* Setup for XAA screen-to-screen copy.

   Tests: xtest CH06/fllrctngl (also tests transparency).
*/
static void RADEONSetupForScreenToScreenCopy(ScrnInfoPtr pScrn,
					     int xdir, int ydir, int rop,
					     unsigned int planemask,
					     int trans_color)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    info->xdir = xdir;
    info->ydir = ydir;

    BEGIN_ACCEL( 3 );

    OUT_ACCEL_REG( RADEON_DP_GUI_MASTER_CNTL, info->dp_gui_master_cntl_clipping =
					      (info->dp_gui_master_cntl
					       | RADEON_GMC_BRUSH_NONE
					       | RADEON_GMC_SRC_DATATYPE_COLOR
					       | RADEON_ROP[rop].rop
					       | RADEON_DP_SRC_SOURCE_MEMORY) );
    OUT_ACCEL_REG( RADEON_DP_WRITE_MASK,      planemask );
    OUT_ACCEL_REG( RADEON_DP_CNTL,
		   ((xdir >= 0 ? RADEON_DST_X_LEFT_TO_RIGHT : 0) |
		    (ydir >= 0 ? RADEON_DST_Y_TOP_TO_BOTTOM : 0)) );

    FINISH_ACCEL();

    RADEONSetTransparency(pScrn, info->trans_color = trans_color);
}

/* Subsequent XAA screen-to-screen copy. */
static void RADEONSubsequentScreenToScreenCopy(ScrnInfoPtr pScrn,
					       int xa, int ya,
					       int xb, int yb,
					       int w, int h)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    if (info->xdir < 0) xa += w - 1, xb += w - 1;
    if (info->ydir < 0) ya += h - 1, yb += h - 1;

    BEGIN_ACCEL( 3 );

    OUT_ACCEL_REG( RADEON_SRC_Y_X,          (ya << 16) | xa );
    OUT_ACCEL_REG( RADEON_DST_Y_X,          (yb << 16) | xb );
    OUT_ACCEL_REG( RADEON_DST_HEIGHT_WIDTH, (h << 16) | w );

    FINISH_ACCEL();
}


/*
 * XAA scanline color expansion and image writes
 *
 * Without DRI:
 * Because of how the scratch buffer is initialized, this is really a
 * mainstore-to-screen color expansion.  Transparency is supported when `bg
 * == -1'.
 * Implementing the hybrid indirect/direct scheme improved performance in a
 * few areas:
 *
 * With DRI:
 * We use HOSTDATA_BLT CP packets, dividing the image in chunks that fit into
 * the indirect buffer if necessary.
 */
static void RADEONSetupForScanlineCPUToScreenColorExpandFill(ScrnInfoPtr pScrn,
							     int fg, int bg,
							     int rop,
							     unsigned int
							     planemask)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

#ifdef XF86DRI
    if (info->directRenderingEnabled) {
	BEGIN_ACCEL( 1 );
	OUT_ACCEL_REG(RADEON_DP_WRITE_MASK, planemask);
	FINISH_ACCEL();

#if X_BYTE_ORDER == X_BIG_ENDIAN
	BEGIN_ACCEL( 1 );
	OUT_ACCEL_REG(RADEON_RBBM_GUICNTL, RADEON_HOST_DATA_SWAP_32BIT);
	FINISH_ACCEL();
#endif

	info->scanline_fg  = fg;
	info->scanline_bg  = bg;

	info->scanline_dp_gui_master_cntl = (info->dp_gui_master_cntl
					     | RADEON_GMC_DST_CLIPPING
					     | RADEON_GMC_BRUSH_NONE
					     | (bg == -1
						? RADEON_GMC_SRC_DATATYPE_MONO_FG_LA
						: RADEON_GMC_SRC_DATATYPE_MONO_FG_BG)
					     | RADEON_ROP[rop].rop
#if X_BYTE_ORDER == X_LITTLE_ENDIAN
					     | RADEON_GMC_BYTE_LSB_TO_MSB
#endif
					     | RADEON_DP_SRC_SOURCE_HOST_DATA);
	return;
    }
#endif	/* XF86DRI */

#if X_BYTE_ORDER == X_LITTLE_ENDIAN
    RADEONWaitForFifo(pScrn, 4);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
				       | RADEON_GMC_DST_CLIPPING
				       | RADEON_GMC_BRUSH_NONE
				       | (bg == -1
					  ? RADEON_GMC_SRC_DATATYPE_MONO_FG_LA
					  : RADEON_GMC_SRC_DATATYPE_MONO_FG_BG)
				       | RADEON_ROP[rop].rop
				       | RADEON_GMC_BYTE_LSB_TO_MSB
				       | RADEON_DP_SRC_SOURCE_HOST_DATA));
#else
    RADEONWaitForFifo(pScrn, 5);
    OUTREG(RADEON_RBBM_GUICNTL, RADEON_HOST_DATA_SWAP_NONE);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
				       | RADEON_GMC_DST_CLIPPING
				       | RADEON_GMC_BRUSH_NONE
				       | (bg == -1
					  ? RADEON_GMC_SRC_DATATYPE_MONO_FG_LA
					  : RADEON_GMC_SRC_DATATYPE_MONO_FG_BG)
				       | RADEON_ROP[rop].rop
				       | RADEON_DP_SRC_SOURCE_HOST_DATA));
#endif
    OUTREG(RADEON_DP_WRITE_MASK,      planemask);
    OUTREG(RADEON_DP_SRC_FRGD_CLR,    fg);
    OUTREG(RADEON_DP_SRC_BKGD_CLR,    bg);
}

/* Subsequent XAA indirect CPU-to-screen color expansion.  This is only
   called once for each rectangle. */
#ifdef XF86DRI
static void RADEONMMIOSubsequentScanlineCPUToScreenColorExpandFill(ScrnInfoPtr
#else
static void RADEONSubsequentScanlineCPUToScreenColorExpandFill(ScrnInfoPtr
#endif
							       pScrn,
							       int x, int y,
							       int w, int h,
							       int skipleft)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    info->scanline_h      = h;
    info->scanline_words  = (w + 31) >> 5;

#ifdef __alpha__
    /* always use indirect for Alpha */
    if (0)
#else
    if ((info->scanline_words * h) <= 9)
#endif
    {
	/* Turn on direct for less than 9 dword colour expansion */
	info->scratch_buffer[0]
	    = (unsigned char *)(ADDRREG(RADEON_HOST_DATA_LAST)
				- (info->scanline_words - 1));
	info->scanline_direct = 1;
    } else {
	/* Use indirect for anything else */
	info->scratch_buffer[0]            = info->scratch_save;
	info->scanline_direct = 0;
    }

    RADEONWaitForFifo(pScrn, 4 + (info->scanline_direct ?
					(info->scanline_words * h) : 0) );
    OUTREG(RADEON_SC_TOP_LEFT,      (y << 16)       | ((x+skipleft) & 0xffff));
    /* MMmm, we don't need the -1 on both y+h or x+w, why ? */
    OUTREG(RADEON_SC_BOTTOM_RIGHT,  ((y+h) << 16)   | ((x+w) & 0xffff));
    OUTREG(RADEON_DST_Y_X,          (y << 16)       | (x & 0xffff));
    /* Have to pad the width here and use clipping engine */
    OUTREG(RADEON_DST_HEIGHT_WIDTH, (h << 16)       | ((w + 31) & ~31));
}

/* This is called once for each scanline for color expansion or image writes. */
#ifdef XF86DRI
static void RADEONMMIOSubsequentScanline(ScrnInfoPtr pScrn, int bufno)
#else
static void RADEONSubsequentScanline(ScrnInfoPtr pScrn, int bufno)
#endif
{
    RADEONInfoPtr   info        = RADEONPTR(pScrn);
    unsigned char   *RADEONMMIO = info->MMIO;
    CARD32          *p          = (pointer)info->scratch_buffer[bufno];
    int             i;
    int             left        = info->scanline_words;
    volatile CARD32 *d;

    if (info->scanline_direct) return;
    --info->scanline_h;
    while (left) {
	write_mem_barrier();
	if (left <= 8) {
	  /* Last scanline - finish write to DATA_LAST */
	  if (info->scanline_h == 0) {
	    RADEONWaitForFifo(pScrn, left);
				/* Unrolling doesn't improve performance */
	    for (d = ADDRREG(RADEON_HOST_DATA_LAST) - (left - 1); left; --left)
		*d++ = *p++;
	    return;
	  } else {
	    RADEONWaitForFifo(pScrn, left);
				/* Unrolling doesn't improve performance */
	    for (d = ADDRREG(RADEON_HOST_DATA7) - (left - 1); left; --left)
		*d++ = *p++;
	  }
	} else {
	    RADEONWaitForFifo(pScrn, 8);
				/* Unrolling doesn't improve performance */
	    for (d = ADDRREG(RADEON_HOST_DATA0), i = 0; i < 8; i++)
		*d++ = *p++;
	    left -= 8;
	}
    }
}

/* Setup for XAA indirect image write. */
static void RADEONSetupForScanlineImageWrite(ScrnInfoPtr pScrn,
					     int rop,
					     unsigned int planemask,
					     int trans_color,
					     int bpp,
					     int depth)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    info->scanline_bpp = bpp;

    BEGIN_ACCEL( 1 );
    OUT_ACCEL_REG(RADEON_DP_WRITE_MASK,      planemask);
    FINISH_ACCEL();

#ifdef XF86DRI
    if (info->directRenderingEnabled) {
#if X_BYTE_ORDER == X_BIG_ENDIAN
	BEGIN_ACCEL( 1 );
	OUT_ACCEL_REG(RADEON_RBBM_GUICNTL, (bpp == 16) ? RADEON_HOST_DATA_SWAP_HDW
						       : RADEON_HOST_DATA_SWAP_NONE);
	FINISH_ACCEL();
#endif

	info->scanline_dp_gui_master_cntl = (info->dp_gui_master_cntl
					     | RADEON_GMC_DST_CLIPPING
					     | RADEON_GMC_BRUSH_NONE
					     | RADEON_GMC_SRC_DATATYPE_COLOR
					     | RADEON_ROP[rop].rop
					     | RADEON_DP_SRC_SOURCE_HOST_DATA);
    } else
#endif
    {
#if X_BYTE_ORDER == X_BIG_ENDIAN
	RADEONWaitForFifo(pScrn, 1);
	if (bpp == 16)
	    OUTREG(RADEON_RBBM_GUICNTL, RADEON_HOST_DATA_SWAP_16BIT);
	else if (bpp == 32)
	    OUTREG(RADEON_RBBM_GUICNTL, RADEON_HOST_DATA_SWAP_32BIT);
	else	/* 8 bpp */
	    OUTREG(RADEON_RBBM_GUICNTL, RADEON_HOST_DATA_SWAP_NONE);
#endif

	RADEONWaitForFifo(pScrn, 1);
	OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
					   | RADEON_GMC_DST_CLIPPING
					   | RADEON_GMC_BRUSH_NONE
					   | RADEON_GMC_SRC_DATATYPE_COLOR
					   | RADEON_ROP[rop].rop
					   | RADEON_DP_SRC_SOURCE_HOST_DATA));
    }

    RADEONSetTransparency(pScrn, trans_color);
}

/* Subsequent XAA indirect image write. This is only called once for each
   rectangle. */
#ifdef XF86DRI
static void RADEONMMIOSubsequentScanlineImageWriteRect(ScrnInfoPtr pScrn,
#else
static void RADEONSubsequentScanlineImageWriteRect(ScrnInfoPtr pScrn,
#endif
						   int x, int y,
						   int w, int h,
						   int skipleft)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           shift       = 0; /* 32bpp */

    if (pScrn->bitsPerPixel == 8) shift = 3;
    else if (pScrn->bitsPerPixel == 16) shift = 1;

    info->scanline_h      = h;
    info->scanline_words  = (w * info->scanline_bpp + 31) >> 5;

#ifdef __alpha__
    /* always use indirect for Alpha */
    if (0)
#else
    if ((info->scanline_words * h) <= 9)
#endif
    {
	/* Turn on direct for less than 9 dword colour expansion */
	info->scratch_buffer[0]
	    = (unsigned char *)(ADDRREG(RADEON_HOST_DATA_LAST)
				- (info->scanline_words - 1));
	info->scanline_direct = 1;
    } else {
	/* Use indirect for anything else */
	info->scratch_buffer[0]            = info->scratch_save;
	info->scanline_direct = 0;
    }

    RADEONWaitForFifo(pScrn, 4 + (info->scanline_direct ?
					(info->scanline_words * h) : 0) );
    OUTREG(RADEON_SC_TOP_LEFT,      (y << 16)       | ((x+skipleft) & 0xffff));
    /* MMmm, we don't need the -1 on both y+h or x+w, why ? */
    OUTREG(RADEON_SC_BOTTOM_RIGHT,  ((y+h) << 16)   | ((x+w) & 0xffff));
    OUTREG(RADEON_DST_Y_X,          (y << 16)       | (x & 0xffff));
    /* Have to pad the width here and use clipping engine */
    OUTREG(RADEON_DST_HEIGHT_WIDTH, (h << 16)       | ((w + shift) & ~shift));
}

#ifdef XF86DRI

/* Helper function to write out a HOSTDATA_BLT packet into the indirect buffer
   and set the XAA scratch buffer address appropriately */
static void RADEONCPScanlinePacket(ScrnInfoPtr pScrn, int bufno)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    int chunk_words = info->scanline_hpass * info->scanline_words;
    RING_LOCALS;

    RADEONCP_REFRESH( pScrn, info );

    BEGIN_RING( chunk_words+9 );

    OUT_RING( CP_PACKET3( RADEON_CP_PACKET3_CNTL_HOSTDATA_BLT, chunk_words+9-2 ) );
    OUT_RING( info->scanline_dp_gui_master_cntl );
    OUT_RING( (info->scanline_y << 16) | (info->scanline_x1clip & 0xffff) );
    OUT_RING( ((info->scanline_y+info->scanline_hpass) << 16) | (info->scanline_x2clip & 0xffff) );
    OUT_RING( info->scanline_fg );
    OUT_RING( info->scanline_bg );
    OUT_RING( (info->scanline_y << 16) | (info->scanline_x & 0xffff));
    OUT_RING( (info->scanline_hpass << 16) | (info->scanline_w & 0xffff));
    OUT_RING( chunk_words );

    info->scratch_buffer[bufno] = (unsigned char *) &__head[__count];
    __count += chunk_words;

    ADVANCE_RING();

    info->scanline_y += info->scanline_hpass;
    info->scanline_h -= info->scanline_hpass;

    if ( RADEON_VERBOSE )
          xf86DrvMsg( pScrn->scrnIndex, X_INFO,
		      "%s: hpass=%d, words=%d => chunk_words=%d, y=%d, h=%d\n",
		      __FUNCTION__, info->scanline_hpass, info->scanline_words,
		      chunk_words, info->scanline_y, info->scanline_h );
}

#define BUFSIZE ( info->indirectBuffer->total/4-9 )

/* These are only called once for each rectangle. */
static void RADEONSubsequentScanlineCPUToScreenColorExpandFill(ScrnInfoPtr pScrn,
							       int x, int y,
							       int w, int h,
							       int skipleft)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);

#ifdef RADEON_DRI_REINIT
    if (!info->directRenderingEnabled) {
	RADEONMMIOSubsequentScanlineCPUToScreenColorExpandFill(pScrn, x, y, w, h, skipleft);
	return;
    }
#endif

    info->scanline_x      = x;
    info->scanline_y      = y;
    /* Have to pad the width here and use clipping engine */
    info->scanline_w      = (w + 31) & ~31;
    info->scanline_h      = h;

    info->scanline_x1clip = x+skipleft;
    info->scanline_x2clip = x+w;

    info->scanline_words  = info->scanline_w / 32;
    info->scanline_hpass  = min(h,(BUFSIZE/info->scanline_words));

    if ( RADEON_VERBOSE )
        xf86DrvMsg( pScrn->scrnIndex, X_INFO,
		    "%s: x=%d, y=%d, w=%d, h=%d, skipleft=%d => x1clip=%d, x2clip=%d, hpass=%d, words=%d\n",
		    __FUNCTION__, x, y, w, h, skipleft, info->scanline_x1clip, info->scanline_x2clip,
		    info->scanline_hpass, info->scanline_words );

    RADEONCPScanlinePacket(pScrn, 0);
}

static void RADEONSubsequentScanlineImageWriteRect(ScrnInfoPtr pScrn,
						   int x, int y,
						   int w, int h,
						   int skipleft)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    int           pad         = 0; /* 32bpp */

#ifdef RADEON_DRI_REINIT
    if (!info->directRenderingEnabled) {
	RADEONMMIOSubsequentScanlineImageWriteRect(pScrn, x, y, w, h, skipleft);
	return;
    }
#endif

    if (pScrn->bitsPerPixel == 8) pad = 3;
    else if (pScrn->bitsPerPixel == 16) pad = 1;

    info->scanline_x      = x;
    info->scanline_y      = y;
    /* Have to pad the width here and use clipping engine */
    info->scanline_w      = (w + pad) & ~pad;
    info->scanline_h      = h;

    info->scanline_x1clip = x+skipleft;
    info->scanline_x2clip = x+w;

    info->scanline_words  = (w * info->scanline_bpp + 31) / 32;
    info->scanline_hpass  = min(h,(BUFSIZE/info->scanline_words));

    if ( RADEON_VERBOSE )
        xf86DrvMsg( pScrn->scrnIndex, X_INFO,
		    "%s: x=%d, y=%d, w=%d, h=%d, skipleft=%d => x1clip=%d, x2clip=%d, hpass=%d, words=%d\n",
		    __FUNCTION__, x, y, w, h, skipleft, info->scanline_x1clip, info->scanline_x2clip,
		    info->scanline_hpass, info->scanline_words );

    RADEONCPScanlinePacket(pScrn, 0);
}

/* This is called once for each scanline. */
static void RADEONSubsequentScanline(ScrnInfoPtr pScrn,
				       int bufno)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);

#ifdef RADEON_DRI_REINIT
    if (!info->directRenderingEnabled) {
	RADEONMMIOSubsequentScanline(pScrn, bufno);
	return;
    }
#endif

    if ( RADEON_VERBOSE )
        xf86DrvMsg( pScrn->scrnIndex, X_INFO,
		    "%s enter: scanline_hpass=%d, scanline_h=%d\n",
		    __FUNCTION__, info->scanline_hpass, info->scanline_h );

    if (--info->scanline_hpass) {
        info->scratch_buffer[bufno] += 4 * info->scanline_words;
    }
    else if (info->scanline_h) {
        info->scanline_hpass = min(info->scanline_h,(BUFSIZE/info->scanline_words));
        RADEONCPScanlinePacket(pScrn, bufno);
    }

    if ( RADEON_VERBOSE )
        xf86DrvMsg( pScrn->scrnIndex, X_INFO,
		    "%s exit: scanline_hpass=%d, scanline_h=%d\n",
		    __FUNCTION__, info->scanline_hpass, info->scanline_h );
}

#endif	/* XF86DRI */


/* unlike r128, Radeon don't have the Last-Pel controlling bit in DP_CNTL_XDIR_YDIR_YMAJOR
   for line drawing, so we have to do it using our own extrapolation routine*/
static void LastLinePel(int *X1, int *Y1, int *X2, int *Y2)
{
	int tg, deltax, deltay;
	int xa = *X1, ya = *Y1, xb = *X2, yb = *Y2;

	deltax = xb - xa;
	deltay = yb - ya;

    	if(deltax == 0) 
		tg = 40;
       	else
		tg = labs((deltay<<4) / deltax);

	if((tg >= 7) && (tg <= 39))
	{
		if(deltax > 0)xb++;
		else xb--;
		if(deltay > 0)yb++;
		else yb--;
	}
	else
	{
		if(labs(deltax) > labs(deltay))
		{
			if(deltax > 0) xb++;
			else xb--;
		}
		else
		{
			if(deltay > 0) yb++;
			else yb--;
		}
		   
	}
}

/* Setup for XAA solid lines. */
static void RADEONSetupForSolidLine(ScrnInfoPtr pScrn,
				    int color, int rop, unsigned int planemask)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    BEGIN_ACCEL( 3 );
    OUT_ACCEL_REG(RADEON_DP_GUI_MASTER_CNTL, info->dp_gui_master_cntl_clipping =
					     (info->dp_gui_master_cntl
					      | RADEON_GMC_BRUSH_SOLID_COLOR
					      | RADEON_GMC_SRC_DATATYPE_COLOR
					      | RADEON_ROP[rop].pattern));
    OUT_ACCEL_REG(RADEON_DP_BRUSH_FRGD_CLR,  color);
    OUT_ACCEL_REG(RADEON_DP_WRITE_MASK,      planemask);

    FINISH_ACCEL();

    info->trans_color = -1;
}


/* Subsequent XAA solid TwoPointLine line.

   Tests: xtest CH06/drwln, ico, Mark Vojkovich's linetest program

   [See http://www.xfree86.org/devel/archives/devel/1999-Jun/0102.shtml for
   Mark Vojkovich's linetest program, posted 2Jun99 to devel@xfree86.org.]
*/
#if 0	/* This is broken */
static void RADEONSubsequentSolidTwoPointLine(ScrnInfoPtr pScrn,
					      int xa, int ya, int xb, int yb,
					      int flags)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    BEGIN_ACCEL( 2 );

    if (!(flags & OMIT_LAST))
	LastLinePel(&xa, &ya, &xb, &yb);

    OUT_ACCEL_REG(RADEON_DST_LINE_START,           (ya << 16) | xa);
    OUT_ACCEL_REG(RADEON_DST_LINE_END,             (yb << 16) | xb);

    FINISH_ACCEL();
}
#endif

/* Subsequent XAA solid horizontal and vertical lines */
static void RADEONSubsequentSolidHorVertLine(ScrnInfoPtr pScrn,
					     int x, int y, int len, int dir )
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    BEGIN_ACCEL( 3 );

    OUT_ACCEL_REG(RADEON_DP_CNTL, (RADEON_DST_X_LEFT_TO_RIGHT
				   | RADEON_DST_Y_TOP_TO_BOTTOM));
	
    if (dir == DEGREES_0) {
	OUT_ACCEL_REG( RADEON_DST_Y_X,          (y << 16) | x );
	OUT_ACCEL_REG( RADEON_DST_WIDTH_HEIGHT, (len << 16) | 1 );		
    } else {
	OUT_ACCEL_REG( RADEON_DST_Y_X,          (y << 16) | x );
	OUT_ACCEL_REG( RADEON_DST_WIDTH_HEIGHT, (1 << 16) | len );		
    }

    FINISH_ACCEL();
}


/* Setup for XAA dashed lines.

   Tests: xtest CH05/stdshs, XFree86/drwln

   NOTE: Since we can only accelerate lines with power-of-2 patterns of
   length <= 32.
*/
static void RADEONSetupForDashedLine(ScrnInfoPtr pScrn,
				     int fg, int bg,
				     int rop, unsigned int planemask,
				     int length, unsigned char *pattern)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    CARD32        pat         = *(CARD32 *)(pointer)pattern;
    ACCEL_PREAMBLE;

#if X_BYTE_ORDER == X_BIG_ENDIAN
# define PAT_SHIFT(pat, shift) (pat >> shift)
#else
# define PAT_SHIFT(pat, shift) (pat << shift)
#endif

    switch (length) {
    case  2: pat |= PAT_SHIFT(pat, 2);	/* fall through */
    case  4: pat |= PAT_SHIFT(pat, 4);	/* fall through */
    case  8: pat |= PAT_SHIFT(pat, 8);	/* fall through */
    case 16: pat |= PAT_SHIFT(pat, 16);
    }

    BEGIN_ACCEL( (bg == -1) ? 5 : 6 );

    OUT_ACCEL_REG(RADEON_DP_GUI_MASTER_CNTL, info->dp_gui_master_cntl_clipping =
					     (info->dp_gui_master_cntl
					      | (bg == -1
						 ? RADEON_GMC_BRUSH_32x1_MONO_FG_LA
						 : RADEON_GMC_BRUSH_32x1_MONO_FG_BG)
					      | RADEON_ROP[rop].pattern
					      | RADEON_GMC_BYTE_LSB_TO_MSB));
    OUT_ACCEL_REG(RADEON_DP_WRITE_MASK,      planemask);
    OUT_ACCEL_REG(RADEON_DP_BRUSH_FRGD_CLR,  fg);
    if (bg != -1) {
	OUT_ACCEL_REG(RADEON_DP_BRUSH_BKGD_CLR, bg);
    }
    OUT_ACCEL_REG(RADEON_BRUSH_DATA0,        pat);

    FINISH_ACCEL();

    info->trans_color = -1;
}

/* Subsequent XAA dashed line. */
static void RADEONSubsequentDashedTwoPointLine(ScrnInfoPtr pScrn,
					       int xa, int ya,
					       int xb, int yb,
					       int flags,
					       int phase)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    if (!(flags & OMIT_LAST))
	LastLinePel(&xa, &ya, &xb, &yb);

    BEGIN_ACCEL(6);

    OUT_ACCEL_REG(RADEON_DST_LINE_START,   (ya << 16) | xa);
    OUT_ACCEL_REG(RADEON_DST_LINE_PATCOUNT, phase);
    OUT_ACCEL_REG(RADEON_DST_LINE_END,     (yb << 16) | xb);

    FINISH_ACCEL();
}


/* Hardware clipping functions */
static void RADEONSetClippingRectangle(ScrnInfoPtr pScrn,
				       int xa, int ya, int xb, int yb)
{
	RADEONInfoPtr   info        = RADEONPTR(pScrn);
	unsigned long tmp1 = 0, tmp2 = 0;
	ACCEL_PREAMBLE;

	/* set clipping rectangle */
	if(xa < 0)
	{
		tmp1 = -xa;
		tmp1 |= RADEON_SC_SIGN_MASK_LO;
	}
	else tmp1 = xa;

	if(ya < 0)
	{
		tmp1 |= ((-ya) << 16);
		tmp1 |= RADEON_SC_SIGN_MASK_HI;
	}
	else tmp1 |= (ya << 16);

	if(xb < 0)
	{
		tmp2 = -xb;
		tmp2 |= RADEON_SC_SIGN_MASK_LO;
	}
	else tmp2 = xb;

	if(yb < 0)
	{
		tmp2 |= ((-yb) << 16);
		tmp2 |= RADEON_SC_SIGN_MASK_HI;
	}
	else tmp2 |= (yb << 16);

	BEGIN_ACCEL( 3 );

	OUT_ACCEL_REG(RADEON_SC_TOP_LEFT, tmp1);
	OUT_ACCEL_REG(RADEON_SC_BOTTOM_RIGHT, tmp2);
	OUT_ACCEL_REG(RADEON_DP_GUI_MASTER_CNTL, info->dp_gui_master_cntl_clipping =
						 (info->dp_gui_master_cntl_clipping
						  | RADEON_GMC_DST_CLIPPING) );

	FINISH_ACCEL();

	RADEONSetTransparency(pScrn, info->trans_color);
}

static void
RADEONDisableClipping(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr   info        = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    BEGIN_ACCEL( 3 );

    OUT_ACCEL_REG(RADEON_DP_GUI_MASTER_CNTL, info->dp_gui_master_cntl_clipping =
					     (info->dp_gui_master_cntl_clipping
					      & ~(CARD32)(RADEON_GMC_DST_CLIPPING)) );
    OUT_ACCEL_REG(RADEON_SC_TOP_LEFT, 0);
    OUT_ACCEL_REG(RADEON_SC_BOTTOM_RIGHT, (RADEON_DEFAULT_SC_RIGHT_MAX
					   | RADEON_DEFAULT_SC_BOTTOM_MAX) );

    FINISH_ACCEL();

    RADEONSetTransparency(pScrn, info->trans_color);
}


#ifdef XF86DRI

/* Point the DST_PITCH_OFFSET register at the current buffer.  This
 * allows us to interact with the back and depth buffers.  All CP 2D
 * acceleration commands use the DST_PITCH_OFFSET register.
 */
void RADEONSelectBuffer(ScrnInfoPtr pScrn, int buffer)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    ACCEL_PREAMBLE;

    switch (buffer) {
    case RADEON_BACK:
	info->dst_pitch_offset = info->backPitchOffset;
	break;
    case RADEON_DEPTH:
	info->dst_pitch_offset = info->depthPitchOffset;
	break;
    default:
    case RADEON_FRONT:
	info->dst_pitch_offset = info->frontPitchOffset;
	break;
    }

    BEGIN_ACCEL( 2 );

    OUT_ACCEL_REG( RADEON_DEFAULT_OFFSET, info->dst_pitch_offset );

    FINISH_ACCEL();
}

/* Get an indirect buffer for the CP 2D acceleration commands.
 */
drmBufPtr RADEONCPGetBuffer( ScrnInfoPtr pScrn )
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    drmDMAReq dma;
    drmBufPtr buf = NULL;
    int indx = 0;
    int size = 0;
    int ret, i = 0;

#if 0
    /* FIXME: pScrn->pScreen has not been initialized when this is first
       called from RADEONSelectBuffer via RADEONDRICPInit.  We could use
       the screen index from pScrn, which is initialized, and then get
       the screen from screenInfo.screens[index], but that is a hack. */
    dma.context = DRIGetContext(pScrn->pScreen);
#else
    dma.context = 0x00000001; /* This is the X server's context */
#endif
    dma.send_count = 0;
    dma.send_list = NULL;
    dma.send_sizes = NULL;
    dma.flags = 0;
    dma.request_count = 1;
    dma.request_size = RADEON_BUFFER_SIZE;
    dma.request_list = &indx;
    dma.request_sizes = &size;
    dma.granted_count = 0;

    while ( 1 ) {
	do {
	    ret = drmDMA( info->drmFD, &dma );
	    if ( ret && ret != -EAGAIN ) {
		xf86DrvMsg( pScrn->scrnIndex, X_ERROR,
			    "%s: CP GetBuffer %d\n", __FUNCTION__, ret );
	    }
	} while ( ( ret == -EAGAIN ) && ( i++ < RADEON_TIMEOUT ) );

	if ( ret == 0 ) {
	    buf = &info->buffers->list[indx];
	    buf->used = 0;
	    if ( RADEON_VERBOSE ) {
		xf86DrvMsg( pScrn->scrnIndex, X_INFO,
			    "   GetBuffer returning %d\n", buf->idx );
	    }
	    return buf;
	}

	xf86DrvMsg( pScrn->scrnIndex, X_ERROR,
		    "GetBuffer timed out, resetting engine...\n");
	RADEONEngineReset( pScrn );
	RADEONEngineRestore( pScrn );

	/* Always restart the engine when doing CP 2D acceleration */
	RADEONCP_RESET( pScrn, info );
	RADEONCP_START( pScrn, info );
    }
}

/* Flush the indirect buffer to the kernel for submission to the card.
 */
void RADEONCPFlushIndirect( ScrnInfoPtr pScrn, int discard )
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    drmBufPtr buffer = info->indirectBuffer;
    int start = info->indirectStart;
    drmRadeonIndirect indirect;

    if ( !buffer )
	return;

    if ( start == buffer->used && !discard )
	return;

    indirect.idx = buffer->idx;
    indirect.start = start;
    indirect.end = buffer->used;
    indirect.discard = discard;

    drmCommandWriteRead( info->drmFD, DRM_RADEON_INDIRECT,
	&indirect, sizeof(drmRadeonIndirect) );

    if ( discard )
        buffer = info->indirectBuffer = RADEONCPGetBuffer( pScrn );

    /* pad to an even number of dwords */
    if (buffer->used & 7)
        buffer->used = ( buffer->used+7 ) & ~7;

    info->indirectStart = buffer->used;
}

/* Flush and release the indirect buffer.
 */
void RADEONCPReleaseIndirect( ScrnInfoPtr pScrn )
{
    RADEONInfoPtr info = RADEONPTR(pScrn);
    drmBufPtr buffer = info->indirectBuffer;
    int start = info->indirectStart;
    drmRadeonIndirect indirect;

    info->indirectBuffer = NULL;
    info->indirectStart = 0;

    if ( !buffer )
	return;

    indirect.idx = buffer->idx;
    indirect.start = start;
    indirect.end = buffer->used;
    indirect.discard = 1;

    drmCommandWriteRead( info->drmFD, DRM_RADEON_INDIRECT,
	&indirect, sizeof(drmRadeonIndirect) );
}

#endif	/* XF86DRI */


/* Initialize XAA for supported acceleration and also initialize the
   graphics hardware for acceleration. */
Bool RADEONAccelInit(ScreenPtr pScreen)
{
    ScrnInfoPtr   pScrn = xf86Screens[pScreen->myNum];
    RADEONInfoPtr info  = RADEONPTR(pScrn);
    XAAInfoRecPtr a;

    if (!(a = info->accel = XAACreateInfoRec())) 
    {
        xf86DrvMsg(pScrn->scrnIndex, X_ERROR, 
            "XAACreateInfoRec Error\n");
        return FALSE;
    }

    a->Flags                            = (PIXMAP_CACHE
					   | OFFSCREEN_PIXMAPS
					   | LINEAR_FRAMEBUFFER);

				/* Sync */
#ifdef XF86DRI
    a->Sync                             = RADEONCPWaitForIdle;
#else
    a->Sync                             = RADEONWaitForIdle;
#endif

				/* Solid Filled Rectangle */
    a->PolyFillRectSolidFlags           = 0;
    a->SetupForSolidFill                = RADEONSetupForSolidFill;
    a->SubsequentSolidFillRect          = RADEONSubsequentSolidFillRect;

				/* Screen-to-screen Copy */
    a->ScreenToScreenCopyFlags          = 0;
    a->SetupForScreenToScreenCopy       = RADEONSetupForScreenToScreenCopy;
    a->SubsequentScreenToScreenCopy     = RADEONSubsequentScreenToScreenCopy;

				/* Indirect CPU-To-Screen Color Expand */
    a->ScanlineCPUToScreenColorExpandFillFlags = LEFT_EDGE_CLIPPING
		/* RADEON gets upset, when using HOST provided data
		 * without a source rop. To show run 'xtest's drwarc */
					       | ROP_NEEDS_SOURCE
					       | LEFT_EDGE_CLIPPING_NEGATIVE_X;
    a->NumScanlineColorExpandBuffers    = 1;
    a->ScanlineColorExpandBuffers       = info->scratch_buffer;
    info->scratch_save                  = xalloc(((pScrn->virtualX+31)/32*4)
					    + (pScrn->virtualX
					    * info->CurrentLayout.pixel_bytes));
    info->scratch_buffer[0]             = info->scratch_save;
    a->SetupForScanlineCPUToScreenColorExpandFill
	= RADEONSetupForScanlineCPUToScreenColorExpandFill;
    a->SubsequentScanlineCPUToScreenColorExpandFill
	= RADEONSubsequentScanlineCPUToScreenColorExpandFill;
    a->SubsequentColorExpandScanline    = RADEONSubsequentScanline;

				/* ImageWrite */
    a->NumScanlineImageWriteBuffers     = 1;
    a->ScanlineImageWriteBuffers        = info->scratch_buffer;
    a->SetupForScanlineImageWrite       = RADEONSetupForScanlineImageWrite;
    a->SubsequentScanlineImageWriteRect
	= RADEONSubsequentScanlineImageWriteRect;
    a->SubsequentImageWriteScanline     = RADEONSubsequentScanline;
    a->ScanlineImageWriteFlags          = CPU_TRANSFER_PAD_DWORD
		/* RADEON gets upset, when using HOST provided data
		 * without a source rop. To show run 'xtest's ptimg */
					| ROP_NEEDS_SOURCE
					| SCANLINE_PAD_DWORD
					| LEFT_EDGE_CLIPPING
					| LEFT_EDGE_CLIPPING_NEGATIVE_X;
#ifdef XF86DRI /* DMA should be faster anyway? */
    if (!info->directRenderingEnabled)
#endif
		/* Performance tests show that we shouldn't use GXcopy for
		 * uploads as a memcpy is faster */
	a->ScanlineImageWriteFlags      |= NO_GXCOPY;

				/* Lines */
    a->SetupForDashedLine               = RADEONSetupForDashedLine;
    a->SubsequentDashedTwoPointLine     = RADEONSubsequentDashedTwoPointLine;
    a->DashPatternMaxLength             = 32;
	/*ROP3 doesn't seem to work properly for dashedline with GXinvert*/
    a->DashedLineFlags                  = (LINE_PATTERN_LSBFIRST_LSBJUSTIFIED
					   | LINE_PATTERN_POWER_OF_2_ONLY
					   | ROP_NEEDS_SOURCE);

    a->SolidLineFlags 		        = 0;
    a->SetupForSolidLine                = RADEONSetupForSolidLine;
#if 0    /* TwoPoint lines are broken */
    a->SubsequentSolidTwoPointLine      = RADEONSubsequentSolidTwoPointLine;
#endif
    a->SubsequentSolidHorVertLine       = RADEONSubsequentSolidHorVertLine;
    a->SubsequentSolidBresenhamLine     = NULL;

    /* clipping, note without this, 
       all line accelerations will not be called */
    a->SetClippingRectangle             = RADEONSetClippingRectangle;
    a->DisableClipping                  = RADEONDisableClipping;
    a->ClippingFlags                    = HARDWARE_CLIP_SOLID_LINE
					| HARDWARE_CLIP_DASHED_LINE
				      /*| HARDWARE_CLIP_SOLID_FILL seems very slow with this on ???*/
					| HARDWARE_CLIP_MONO_8x8_FILL
					| HARDWARE_CLIP_SCREEN_TO_SCREEN_COPY;

    /* We'd have to call this according to Mark Vojkovich
       miSetZeroLineBias(pScreen, ?); */

				/* Mono 8x8 Pattern Fill (Color Expand) */
    a->SetupForMono8x8PatternFill
	= RADEONSetupForMono8x8PatternFill;
    a->SubsequentMono8x8PatternFillRect
	= RADEONSubsequentMono8x8PatternFillRect;
    a->Mono8x8PatternFillFlags          = (HARDWARE_PATTERN_PROGRAMMED_BITS
					   | HARDWARE_PATTERN_PROGRAMMED_ORIGIN
					   | HARDWARE_PATTERN_SCREEN_ORIGIN
					   | BIT_ORDER_IN_BYTE_MSBFIRST);

#if 0
				/* Color 8x8 Pattern Fill */
    a->SetupForColor8x8PatternFill
	= RADEONSetupForColor8x8PatternFill;
    a->SubsequentColor8x8PatternFillRect
	= RADEONSubsequentColor8x8PatternFillRect;
    a->Color8x8PatternFillFlags         =
					    HARDWARE_PATTERN_PROGRAMMED_ORIGIN
					   | HARDWARE_PATTERN_SCREEN_ORIGIN
					   | BIT_ORDER_IN_BYTE_LSBFIRST;
#endif

    if(xf86IsEntityShared(pScrn->entityList[0]))
    {
        DevUnion* pPriv;
        RADEONEntPtr pRADEONEnt;
        pPriv = xf86GetEntityPrivate(pScrn->entityList[0],
                gRADEONEntityIndex);
        pRADEONEnt = pPriv->ptr;

#ifdef XF86DRI
	if(!info->IsSecondary && info->directRenderingEnabled)
	    a->RestoreAccelState           = RADEONRestoreCPAccelState;
	else
#endif
	{
	    /*if there are more than one devices sharing this entity, we
	      have to assign this call back, otherwise the XAA will be
	      disabled */
	    if(pRADEONEnt->HasSecondary || pRADEONEnt->BypassSecondary)
		a->RestoreAccelState           = RADEONRestoreAccelState;
	}
    }

    RADEONEngineInit(pScrn);
    
    if(!XAAInit(pScreen, a))
    {
        xf86DrvMsg(pScrn->scrnIndex, X_ERROR, 
            "XAAInit Error\n");
        return FALSE;
    }    

    return TRUE;
}
