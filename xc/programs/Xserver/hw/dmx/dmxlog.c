/* $XFree86$ */
/*
 * Copyright 2001 Red Hat Inc., Durham, North Carolina.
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
 * NON-INFRINGEMENT.  IN NO EVENT SHALL RED HAT AND/OR THEIR SUPPLIERS
 * BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
 * ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

/*
 * Authors:
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

#include "dmx.h"
#include "dmxlog.h"
#include "dmxinput.h"
#ifdef XINPUT
#include "XI.h"
#include "XIproto.h"
#endif

/* This isn't declared in any header files.  It should probably be in
 * Xserver/include/os.h  */
extern void VFatalError(const char *msg, va_list args);

static dmxLogLevel dmxCurrentLogLevel = dmxDebug;

dmxLogLevel dmxSetLogLevel(dmxLogLevel newLevel)
{
    dmxLogLevel oldLevel = dmxCurrentLogLevel;
    if (newLevel < dmxDebug) newLevel = dmxDebug;
    if (newLevel > dmxFatal) newLevel = dmxFatal;
    dmxCurrentLogLevel = newLevel;
    return oldLevel;
}

dmxLogLevel dmxGetLogLevel(void)
{
    return dmxCurrentLogLevel;
}

#if 0
void dmxOpenLogFile(const char *filename)
{
}

void dmxCloseLogFile(void)
{
}
#endif

#ifdef DMX_LOG_STANDALONE
void ErrorF(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
}

void VFatalError(const char *format, va_list args)
{
    vfprintf(stderr, format, args);
    exit(1);
}

void VErrorF(const char *format, va_list args)
{
    vfprintf(stderr, format, args);
}
#endif

static void dmxHeader(dmxLogLevel logLevel, DMXInputInfo *dmxInput,
                      DMXScreenInfo *dmxScreen)
{
    const char *type = "??";

    switch (logLevel) {
    case dmxDebug:   type = ".."; break;
    case dmxInfo:    type = "II"; break;
    case dmxWarning: type = "**"; break;
    case dmxError:   type = "!!"; break;
    case dmxFatal:   type = "Fatal Error"; break;
    }

    if (dmxInput && dmxScreen) {
        ErrorF("(%s) dmx[i%d/%s;o%d/%s]: ", type,
               dmxInput->index, dmxInput->name,
               dmxScreen->index, dmxScreen->name);
    } else if (dmxScreen) {
        ErrorF("(%s) dmx[o%d/%s]: ", type,
               dmxScreen->index, dmxScreen->name);
    } else if (dmxInput) {
        const char *pt = strchr(dmxInput->name, ',');
        int        len = pt ? pt-dmxInput->name : strlen(dmxInput->name);

        ErrorF("(%s) dmx[i%d/%*.*s]: ", type,
               dmxInput->index, len, len, dmxInput->name);
    } else {
        ErrorF("(%s) dmx: ", type);
    }
}

static void dmxMessage(dmxLogLevel logLevel, const char *format, va_list args)
{
    if (logLevel == dmxFatal || logLevel >= dmxCurrentLogLevel) {
        if (logLevel == dmxFatal) VFatalError(format, args);
        else VErrorF(format, args);
    }
}

void dmxLog(dmxLogLevel logLevel, const char *format, ...)
{
    va_list args;
    
    dmxHeader(logLevel, NULL, NULL);
    va_start(args, format);
    dmxMessage(logLevel, format, args);
    va_end(args);
}

void dmxLogCont(dmxLogLevel logLevel, const char *format, ...)
{
    va_list args;

    va_start(args, format);
    dmxMessage(logLevel, format, args);
    va_end(args);
}

#ifndef DMX_LOG_STANDALONE
void dmxLogOutput(DMXScreenInfo *dmxScreen, const char *format, ...)
{
    va_list args;

    dmxHeader(dmxInfo, NULL, dmxScreen);
    va_start(args, format);
    dmxMessage(dmxInfo, format, args);
    va_end(args);
}

void dmxLogOutputCont(DMXScreenInfo *dmxScreen, const char *format, ...)
{
    va_list args;

    va_start(args, format);
    dmxMessage(dmxInfo, format, args);
    va_end(args);
}

void dmxLogOutputWarning(DMXScreenInfo *dmxScreen, const char *format, ...)
{
    va_list args;

    dmxHeader(dmxWarning, NULL, dmxScreen);
    va_start(args, format);
    dmxMessage(dmxWarning, format, args);
    va_end(args);
}

void dmxLogInput(DMXInputInfo *dmxInput, const char *format, ...)
{
    va_list args;

    dmxHeader(dmxInfo, dmxInput, NULL);
    va_start(args, format);
    dmxMessage(dmxInfo, format, args);
    va_end(args);
}

void dmxLogInputCont(DMXInputInfo *dmxInput, const char *format, ...)
{
    va_list args;

    va_start(args, format);
    dmxMessage(dmxInfo, format, args);
    va_end(args);
}

void dmxLogArgs(dmxLogLevel logLevel, int argc, char **argv)
{
    int i;
    for (i = 0; i < argc; i++)
        dmxLog(logLevel, "   Arg[%d] = \"%s\"\n", i, argv[i]);
}

void dmxLogVisual(DMXScreenInfo *dmxScreen, XVisualInfo *vi, int defaultVisual)
{
    const char  *class = "Unknown";

    switch (vi->class) {
    case StaticGray:  class = "StaticGray "; break;
    case GrayScale:   class = "GrayScale  "; break;
    case StaticColor: class = "StaticColor"; break;
    case PseudoColor: class = "PseudoColor"; break;
    case TrueColor:   class = "TrueColor  "; break;
    case DirectColor: class = "DirectColor"; break;
    }

    if (dmxScreen) {
        dmxLogOutput(dmxScreen,
                     "0x%02x %s %2db %db/rgb %3d 0x%04x 0x%04x 0x%04x%s\n",
                     vi->visualid, class, vi->depth, vi->bits_per_rgb,
                     vi->colormap_size,
                     vi->red_mask, vi->green_mask, vi->blue_mask,
                     defaultVisual ? " *" : "");
    } else {
        dmxLog(dmxInfo,
               "  0x%02x %s %2db %db/rgb %3d 0x%04x 0x%04x 0x%04x%s\n",
               vi->visualid, class, vi->depth, vi->bits_per_rgb,
               vi->colormap_size,
               vi->red_mask, vi->green_mask, vi->blue_mask,
               defaultVisual ? " *" : "");
    }
}

#ifdef XINPUT
const char *dmxXInputEventName(int type)
{
    switch (type) {
    case XI_DeviceValuator:          return "XI_DeviceValuator";
    case XI_DeviceKeyPress:          return "XI_DeviceKeyPress";
    case XI_DeviceKeyRelease:        return "XI_DeviceKeyRelease";
    case XI_DeviceButtonPress:       return "XI_DeviceButtonPress";
    case XI_DeviceButtonRelease:     return "XI_DeviceButtonRelease";
    case XI_DeviceMotionNotify:      return "XI_DeviceMotionNotify";
    case XI_DeviceFocusIn:           return "XI_DeviceFocusIn";
    case XI_DeviceFocusOut:          return "XI_DeviceFocusOut";
    case XI_ProximityIn:             return "XI_ProximityIn";
    case XI_ProximityOut:            return "XI_ProximityOut";
    case XI_DeviceStateNotify:       return "XI_DeviceStateNotify";
    case XI_DeviceMappingNotify:     return "XI_DeviceMappingNotify";
    case XI_ChangeDeviceNotify:      return "XI_ChangeDeviceNotify";
    case XI_DeviceKeystateNotify:    return "XI_DeviceKeystateNotify";
    case XI_DeviceButtonstateNotify: return "XI_DeviceButtonstateNotify";
    default:                         return "unknown";
    }
}

#if 0
static struct {
    const char *name;
    dmxXIType  type;
} dmxXInputTypeList[] = {
    { XI_KEYBOARD,    dmxXIKeyboard },
    { XI_MOUSE,       dmxXIMouse },
    { XI_TABLET,      dmxXITablet },
    { XI_TOUCHSCREEN, dmxXITouchscreen },
    { XI_TOUCHPAD,    dmxXITouchpad },
    { XI_BARCODE,     dmxXIBarcode },
    { XI_BUTTONBOX,   dmxXIButtonbox },
    { XI_KNOB_BOX,    dmxXIKnobBox },
    { XI_ONE_KNOB,    dmxXIOneKnob },
    { XI_NINE_KNOB,   dmxXINineKnob },
    { XI_TRACKBALL,   dmxXITrackball },
    { XI_QUADRATURE,  dmxXIQuadrature },
    { XI_ID_MODULE,   dmxXIIdModule },
    { XI_SPACEBALL,   dmxXISpaceball },
    { XI_DATAGLOVE,   dmxXIDataglove },
    { XI_EYETRACKER,  dmxXIEyetracker },
    { XI_CURSORKEYS,  dmxXICursorkeys },
    { XI_FOOTMOUSE,   dmxXIFootmouse },
    { DMX_XI_UNKNOWN, dmxXIUnknown }
};
#endif
#endif
#endif

const char *dmxEventName(int type)
{
    switch (type) {
    case KeyPress:         return "KeyPress"; 
    case KeyRelease:       return "KeyRelease";
    case ButtonPress:      return "ButtonPress";
    case ButtonRelease:    return "ButtonRelease";
    case MotionNotify:     return "MotionNotify";
    case EnterNotify:      return "EnterNotify";
    case LeaveNotify:      return "LeaveNotify";
    case FocusIn:          return "FocusIn";
    case FocusOut:         return "FocusOut";
    case KeymapNotify:     return "KeymapNotify";
    case Expose:           return "Expose";
    case GraphicsExpose:   return "GraphicsExpose";
    case NoExpose:         return "NoExpose";
    case VisibilityNotify: return "VisibilityNotify";
    case CreateNotify:     return "CreateNotify";
    case DestroyNotify:    return "DestroyNotify";
    case UnmapNotify:      return "UnmapNotify";
    case MapNotify:        return "MapNotify";
    case MapRequest:       return "MapRequest";
    case ReparentNotify:   return "ReparentNotify";
    case ConfigureNotify:  return "ConfigureNotify";
    case ConfigureRequest: return "ConfigureRequest";
    case GravityNotify:    return "GravityNotify";
    case ResizeRequest:    return "ResizeRequest";
    case CirculateNotify:  return "CirculateNotify";
    case CirculateRequest: return "CirculateRequest";
    case PropertyNotify:   return "PropertyNotify";
    case SelectionClear:   return "SelectionClear";
    case SelectionRequest: return "SelectionRequest";
    case SelectionNotify:  return "SelectionNotify";
    case ColormapNotify:   return "ColormapNotify";
    case ClientMessage:    return "ClientMessage";
    case MappingNotify:    return "MappingNotify";
    default:               return "<unknown>";
    }
}

