/* $XFree86$ */

/* Register dummy core Keyboard and Pointer devices. */

#include "inputstr.h"
#include "input.h"
#include "keysym.h"
#include "mipointer.h"
#include "mi.h"
#include "scrnintstr.h"

static int nButtons = 3;
static unsigned char map[3] = {1, 2, 3};

/* 8 is the smallest legal key code. */
static KeySym keymap[] = {
    NoSymbol,	/* 0x08 */
};

static KeySymsRec keysyms = {
    keymap,		/* map */
    8,			/* min keycode */
    8,			/* max keycode */
    1			/* width */
};

/* XXX Does this need to be initialised? */
static CARD8 modmap[MAP_LENGTH];

static int
MouseOnOff(DeviceIntPtr pDevice, int what)
{
    DevicePtr pDev = (DevicePtr)pDevice;

    switch (what) {
    case DEVICE_INIT:
	InitPointerDeviceStruct(pDev, map, nButtons, miPointerGetMotionEvents,
				(PtrCtrlProcPtr)NoopDDA,
				miPointerGetMotionBufferSize());
	break;

    case DEVICE_ON:
	pDev->on = TRUE;
	break;

    case DEVICE_OFF:
    case DEVICE_CLOSE:
	pDev->on = FALSE;
	break;
    }
    return Success;
}


static int
KeyboardOnOff(DeviceIntPtr pDevice, int what)
{
    DevicePtr pDev = (DevicePtr)pDevice;

    switch (what) {
    case DEVICE_INIT:
	InitKeyboardDeviceStruct(pDev, &keysyms, modmap,
				 (BellProcPtr)NoopDDA,
				 (KbdCtrlProcPtr)NoopDDA);
	break;

    case DEVICE_ON:
	pDev->on = TRUE;
	break;

    case DEVICE_OFF:
    case DEVICE_CLOSE:
	pDev->on = FALSE;
	break;
    }
    return Success;
}


void
InitInput(int argc, char **argv)
{
    DeviceIntPtr pKeyboard, pPointer;

    pPointer = AddInputDevice(MouseOnOff, TRUE);
    pKeyboard = AddInputDevice(KeyboardOnOff, TRUE);
    RegisterPointerDevice(pPointer);
    RegisterKeyboardDevice(pKeyboard);
    miRegisterPointerDevice(screenInfo.screens[0], pPointer);
    mieqInit(&pKeyboard->public, &pPointer->public);
}


Bool
LegalModifier(unsigned int key, DevicePtr pDev)
{
    return TRUE;
}

void
ProcessInputEvents()
{
}

