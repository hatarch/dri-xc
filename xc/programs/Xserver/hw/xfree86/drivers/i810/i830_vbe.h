/*
 * $XFree86$
 *
 * This header is for 4.2 compatibility only.
 */

#ifndef _I830_VBE_H
#define _I830_VBE_H

#ifdef XF_42_COMPAT
typedef int (*FindSupportedDepthProc)(vbeInfoPtr pVbe, VbeInfoBlock *vbe,
				      int *flags24, int modeTypes);
typedef DisplayModePtr (*GetModePoolProc)(ScrnInfoPtr pScrn, vbeInfoPtr pVbe,
					  VbeInfoBlock *vbe, int modeTypes);
typedef void (*SetModeNamesProc)(DisplayModePtr pMode);
typedef void (*SetModeParametersProc)(ScrnInfoPtr pScrn, vbeInfoPtr pVbe);
typedef int (*ValidateModesProc)(ScrnInfoPtr scrp, DisplayModePtr availModes,
				 char **modeNames, ClockRangePtr clockRanges,
				 int *linePitches, int minPitch, int maxPitch,
				 int pitchInc, int minHeight, int maxHeight,
				 int virtualX, int virtualY, int apertureSize,
				 LookupModeFlags strategy);
typedef void (*PrintModesProc)(ScrnInfoPtr scrp);

extern int I830_VBEFindSupportedDepths(vbeInfoPtr pVbe, VbeInfoBlock *vbe,
				      int *flags24, int modeTypes);
extern DisplayModePtr I830_VBEGetModePool(ScrnInfoPtr pScrn, vbeInfoPtr pVbe,
					  VbeInfoBlock *vbe, int modeTypes);
extern void I830_VBESetModeNames(DisplayModePtr pMode);
extern void I830_VBESetModeParameters(ScrnInfoPtr pScrn, vbeInfoPtr pVbe);
extern int I830_VBEValidateModes(ScrnInfoPtr scrp, DisplayModePtr availModes,
				 char **modeNames, ClockRangePtr clockRanges,
				 int *linePitches, int minPitch, int maxPitch,
				 int pitchInc, int minHeight, int maxHeight,
				 int virtualX, int virtualY, int apertureSize,
				 LookupModeFlags strategy);
extern  void I830_VBEPrintModes(ScrnInfoPtr scrp);
#endif

#endif /* _I830_VBE_H */
