#ifndef __XF86DRI_GLINT_H__
#define __XF86DRI_GLINT_H__

typedef struct _drmGLINTInit {
    drmHandle hControlRegs0;
    drmHandle hControlRegs1;
    drmHandle hControlRegs2;
    drmHandle hControlRegs3;
} drmGLINTInit;

extern int drmGLINTInitDMA(int drmFD, drmGLINTInit *init);

#endif
