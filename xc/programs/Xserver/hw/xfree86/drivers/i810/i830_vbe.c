/*
 * A wrapper for vbeModes.c
 */

#ifdef XF_42_COMPAT
#define VBEFindSupportedDepths I830_VBEFindSupportedDepths
#define VBEGetModePool I830_VBEGetModePool
#define VBESetModeNames I830_VBESetModeNames
#define VBESetModeParameters I830_VBESetModeParameters
#define VBEValidateModes I830_VBEValidateModes
#define VBEPrintModes I830_VBEPrintModes

#include "vbeModes.c"
#endif

