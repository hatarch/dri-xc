/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/sis/sis_opt.c,v 1.5 2001/04/19 12:40:33 alanh Exp $ */

#include "xf86.h"
#include "xf86PciInfo.h"

#include "sis.h"

typedef enum {
    OPTION_SW_CURSOR,
    OPTION_HW_CURSOR,
    OPTION_PCI_RETRY,
    OPTION_RGB_BITS,
    OPTION_NOACCEL,
    OPTION_TURBOQUEUE,
    OPTION_FAST_VRAM,
    OPTION_SET_MEMCLOCK,
    OPTION_FORCE_CRT2TYPE,
	OPTION_SHADOW_FB,
    OPTION_ROTATE
} SISOpts;

static OptionInfoRec SISOptions[] = {
    { OPTION_SW_CURSOR,         "SWcursor",     OPTV_BOOLEAN,   {0}, FALSE },
    { OPTION_HW_CURSOR,         "HWcursor",     OPTV_BOOLEAN,   {0}, FALSE },
    { OPTION_PCI_RETRY,         "PciRetry",     OPTV_BOOLEAN,   {0}, FALSE },
    { OPTION_RGB_BITS,          "rgbbits",      OPTV_INTEGER,   {0}, -1    },
    { OPTION_NOACCEL,           "NoAccel",      OPTV_BOOLEAN,   {0}, FALSE },
    { OPTION_TURBOQUEUE,        "TurboQueue",   OPTV_BOOLEAN,   {0}, FALSE },
    { OPTION_SET_MEMCLOCK,      "SetMClk",      OPTV_FREQ,      {0}, -1    },
    { OPTION_FAST_VRAM,         "FastVram",     OPTV_BOOLEAN,   {0}, FALSE },
    { OPTION_FORCE_CRT2TYPE,    "ForceCRT2Type",OPTV_ANYSTR,    {0}, FALSE },
    { OPTION_SHADOW_FB,         "ShadowFB",     OPTV_BOOLEAN,   {0}, FALSE },
    { OPTION_ROTATE,            "Rotate",       OPTV_ANYSTR,    {0}, FALSE },
    { -1,                       NULL,           OPTV_NONE,      {0}, FALSE }
};

void SiSOptions(ScrnInfoPtr pScrn);
OptionInfoPtr SISAvailableOptions(int chipid, int busid);

void
SiSOptions(ScrnInfoPtr pScrn)
{
    SISPtr  pSiS = SISPTR(pScrn);
    MessageType     from;
    double          temp;
    char *strptr;

    /* Collect all of the relevant option flags (fill in pScrn->options) */
    xf86CollectOptions(pScrn, NULL);

    /* Process the options */
    xf86ProcessOptions(pScrn->scrnIndex, pScrn->options, SISOptions);

    /* initalize some defaults */
    pSiS->FastVram = TRUE;
    pSiS->UsePCIRetry = TRUE;
    pSiS->TurboQueue = TRUE;
    pSiS->HWCursor = TRUE;
    pSiS->Rotate = FALSE;
    pSiS->ShadowFB = FALSE;
    switch(pSiS->Chipset) {
        case PCI_CHIP_SIS530:
            pSiS->TurboQueue = FALSE; /* FIXME ? */
            break;
        default:
            break;
    }

#if 0 /* we only work with a depth greater or equal to 8 */
    if (pScrn->depth <= 8)  {
        if (xf86GetOptValInteger(SISOptions, OPTION_RGB_BITS,
                                &pScrn->rgbBits))
        {
            xf86DrvMsg(pScrn->scrnIndex, X_CONFIG,
                    "Bits per RGB set to %d\n", pScrn->rgbBits);
        }
    }
#endif

    /* sw/hw cursor */
    from = X_DEFAULT;
    if (xf86GetOptValBool(SISOptions, OPTION_HW_CURSOR, &pSiS->HWCursor)) {
        from = X_CONFIG;
    }
    if (xf86ReturnOptValBool(SISOptions, OPTION_SW_CURSOR, FALSE)) {
        from = X_CONFIG;
        pSiS->HWCursor = FALSE;
    }
    xf86DrvMsg(pScrn->scrnIndex, from, "Using %s cursor\n", 
                                pSiS->HWCursor ? "HW" : "SW");

    /* Accel */
    if (xf86ReturnOptValBool(SISOptions, OPTION_NOACCEL, FALSE)) {
        pSiS->NoAccel = TRUE;
        xf86DrvMsg(pScrn->scrnIndex, X_CONFIG, "Acceleration disabled\n");
    }

    /* PCI retry */
    from = X_DEFAULT;
    if (xf86GetOptValBool(SISOptions, OPTION_PCI_RETRY, &pSiS->UsePCIRetry)) {
        from = X_CONFIG;
    }
    xf86DrvMsg(pScrn->scrnIndex, from, "PCI retry %s\n",
                         pSiS->UsePCIRetry ? "enabled" : "disabled");

    /* Mem clock */
    if (xf86GetOptValFreq(SISOptions, OPTION_SET_MEMCLOCK, OPTUNITS_MHZ,
                                                            &temp)) {
        pSiS->MemClock = (int)(temp * 1000.0);
        xf86DrvMsg(pScrn->scrnIndex, X_CONFIG, 
                    "Memory clock set to %.3f MHz\n", pSiS->MemClock/1000.0);
    }

    /* fast VRAM */
    from = X_DEFAULT;
    if (xf86GetOptValBool(SISOptions, OPTION_FAST_VRAM, &pSiS->FastVram)) {
        from = X_CONFIG;
    }
    xf86DrvMsg(pScrn->scrnIndex, from, "Fast VRAM %s\n",
                         pSiS->FastVram ? "enabled" : "disabled");

    /* Turbo QUEUE */
    from = X_DEFAULT;
    if (xf86GetOptValBool(SISOptions, OPTION_TURBOQUEUE, &pSiS->TurboQueue)) {
        from = X_CONFIG;
    }
    xf86DrvMsg(pScrn->scrnIndex, from, "TurboQueue %s\n", 
                        pSiS->TurboQueue ? "enabled" : "disabled");

    /* CRT2 type */
    pSiS->ForceCRT2Type = CRT2_DEFAULT;
    strptr = (char *)xf86GetOptValString(SISOptions, OPTION_FORCE_CRT2TYPE);
    if (strptr != NULL)
    {
        if (!xf86strcmp(strptr,"TV"))
            pSiS->ForceCRT2Type = CRT2_TV;
        if (!xf86strcmp(strptr,"LCD"))
            pSiS->ForceCRT2Type = CRT2_LCD;
        if (!xf86strcmp(strptr,"VGA"))
            pSiS->ForceCRT2Type = CRT2_VGA;

        if (pSiS->ForceCRT2Type != CRT2_DEFAULT)
            xf86DrvMsg(pScrn->scrnIndex, X_CONFIG,
                    "CRT2 Type set to: %s\n", strptr);
    }

    /* ShadowFB */
    from = X_DEFAULT;
    if (xf86GetOptValBool(SISOptions, OPTION_SHADOW_FB, &pSiS->ShadowFB)) {
        from = X_CONFIG;
    }
	if (pSiS->ShadowFB) {
		pSiS->NoAccel = TRUE;
    	xf86DrvMsg(pScrn->scrnIndex, from, 
				"Using \"Shadow Frame Buffer\" - acceleration disabled\n");
	}

    /* Rotate */
    if ((strptr = (char *)xf86GetOptValString(SISOptions, OPTION_ROTATE))) {
        if(!xf86NameCmp(strptr, "CW")) {
            pSiS->ShadowFB = TRUE;
            pSiS->NoAccel = TRUE;
            pSiS->HWCursor = FALSE;
            pSiS->Rotate = 1;
            xf86DrvMsg(pScrn->scrnIndex, X_CONFIG,
                "Rotating screen clockwise - acceleration disabled\n");
        } else
        if (!xf86NameCmp(strptr, "CCW")) {
            pSiS->ShadowFB = TRUE;
            pSiS->NoAccel = TRUE;
            pSiS->HWCursor = FALSE;
            pSiS->Rotate = -1;
            xf86DrvMsg(pScrn->scrnIndex, X_CONFIG,
                "Rotating screen counter clockwise - acceleration disabled\n");
        } else {
            xf86DrvMsg(pScrn->scrnIndex, X_CONFIG,
                    "\"%s\" is not a valid value for Option \"Rotate\"\n", strptr);
            xf86DrvMsg(pScrn->scrnIndex, X_INFO,
                    "Valid options are \"CW\" or \"CCW\"\n");
        }
    }
}

OptionInfoPtr
SISAvailableOptions(int chipid, int busid)
{
    return SISOptions;
}
