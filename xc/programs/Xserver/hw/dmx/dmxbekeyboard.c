/* $XFree86$ */
/*

Portions Copyright 1993 by Davor Matic

Permission to use, copy, modify, distribute, and sell this software
and its documentation for any purpose is hereby granted without fee,
provided that the above copyright notice appear in all copies and that
both that copyright notice and this permission notice appear in
supporting documentation.  Davor Matic makes no representations about
the suitability of this software for any purpose.  It is provided "as
is" without express or implied warranty.

*/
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
 *   David H. Dawes <dawes@xfree86.org>
 *   Kevin E. Martin <kem@redhat.com>
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

/*
 * Based on xnest/Keyboard.c
 *
 * Modified for Xdmx.  This version assumes a single back end.
 */

#define NEED_EVENTS
#include "X.h"
#include "Xproto.h"
#include "keysym.h"
#include "screenint.h"
#include "inputstr.h"
#include "misc.h"
#include "scrnintstr.h"
#include "servermd.h"

#include "dmx.h"
#include "dmxlog.h"
#include "dmxinput.h"
#include "dmxbekeyboard.h"

#ifdef XKB
#include <X11/XKBlib.h>
#include <X11/extensions/XKB.h>
#define XKB_IN_SERVER
#include <X11/extensions/XKBsrv.h>
#include <X11/extensions/XKBconfig.h>

#ifndef XKB_BASE_DIRECTORY
#define	XKB_BASE_DIRECTORY	"/usr/X11R6/lib/X11/xkb/"
#endif
#ifndef XKB_CONFIG_FILE
#define	XKB_CONFIG_FILE		"X0-config.keyboard"
#endif
#ifndef XKB_DFLT_RULES_FILE
#define	XKB_DFLT_RULES_FILE	"xfree86"
#endif
#ifndef XKB_DFLT_KB_LAYOUT
#define	XKB_DFLT_KB_LAYOUT	"us"
#endif
#ifndef XKB_DFLT_KB_MODEL
#define	XKB_DFLT_KB_MODEL	"pc101"
#endif
#ifndef XKB_DFLT_KB_VARIANT
#define	XKB_DFLT_KB_VARIANT	NULL
#endif
#ifndef XKB_DFLT_KB_OPTIONS
#define	XKB_DFLT_KB_OPTIONS	NULL
#endif

extern Bool noXkbExtension;
#endif

static void dmxBell(int volume, DeviceIntPtr pDev, pointer ctrl, int cls)
{
    DMXInputInfo *dmxInput = pDev->public.devicePrivate;
    Display      *dsp     = dmxInput->display;

    XBell(dsp, volume);
}

static void dmxChangeKeyboardControl(DeviceIntPtr pDev, KeybdCtrl *ctrl)
{
#if 0
  unsigned long value_mask;
  XKeyboardControl values;
  int i;

  value_mask = KBKeyClickPercent |
               KBBellPercent |
	       KBBellPitch |
	       KBBellDuration |
	       KBAutoRepeatMode;

  values.key_click_percent = ctrl->click;
  values.bell_percent = ctrl->bell;
  values.bell_pitch = ctrl->bell_pitch;
  values.bell_duration = ctrl->bell_duration;
  values.auto_repeat_mode = ctrl->autoRepeat ? 
                             AutoRepeatModeOn : AutoRepeatModeOff;

  XChangeKeyboardControl(xnestDisplay, value_mask, &values);

  /*
  value_mask = KBKey | KBAutoRepeatMode;
  At this point, we need to walk through the vector and compare it
  to the current server vector.  If there are differences, report them.
  */

  value_mask = KBLed | KBLedMode;
  for (i = 1; i <= 32; i++) {
    values.led = i;
    values.led_mode = (ctrl->leds & (1 << (i - 1))) ? LedModeOn : LedModeOff;
    XChangeKeyboardControl(xnestDisplay, value_mask, &values);
  }
#endif
}

int dmxKeyboardProc(DeviceIntPtr pDevice, int onoff)
{
    DMXInputInfo    *dmxInput = pDevice->public.devicePrivate;
    Display         *dsp      = dmxInput->display;
    Window          win       = dmxInput->window;
    DevicePtr       pDev      = &pDevice->public;
    XModifierKeymap *modifier_keymap;
    KeySym          *keymap;
    int             mapWidth;
    int             min_keycode, max_keycode;
    KeySymsRec      keySyms;
    CARD8           modmap[MAP_LENGTH];
    int             i, j;
    XKeyboardState  values;

    switch (onoff) {
    case DEVICE_INIT: 
	modifier_keymap = XGetModifierMapping(dsp);
	XDisplayKeycodes(dsp, &min_keycode, &max_keycode);
#ifdef _XSERVER64
	{
	    KeySym64 *keymap64;
	    int i, len;
	    keymap64 = XGetKeyboardMapping(dsp,
					   min_keycode,
					   max_keycode - min_keycode + 1,
					   &mapWidth);
	    len = (max_keycode - min_keycode + 1) * mapWidth;
	    keymap = (KeySym *)xalloc(len * sizeof(KeySym));
	    for(i = 0; i < len; ++i)
		keymap[i] = keymap64[i];
	    XFree(keymap64);
	}
#else
	keymap = XGetKeyboardMapping(dsp,
				     min_keycode,
				     max_keycode - min_keycode + 1,
				     &mapWidth);
#endif
      
	for (i = 0; i < MAP_LENGTH; i++)
	    modmap[i] = 0;
	for (j = 0; j < 8; j++)
	    for(i = 0; i < modifier_keymap->max_keypermod; i++) {
	    CARD8 keycode;
	    if ((keycode = modifier_keymap->
		    modifiermap[j * modifier_keymap->max_keypermod + i]))
		modmap[keycode] |= 1<<j;
	    }
	XFreeModifiermap(modifier_keymap);
      
	keySyms.minKeyCode = min_keycode;
	keySyms.maxKeyCode = max_keycode;
	keySyms.mapWidth = mapWidth;
	keySyms.map = keymap;

#ifdef XKB
	if (1 || noXkbExtension) {
XkbError:
#endif
	    XGetKeyboardControl(dsp, &values);

	    memmove((char *) defaultKeyboardControl.autoRepeats,
		    (char *) values.auto_repeats, sizeof(values.auto_repeats));

	    InitKeyboardDeviceStruct(pDev, &keySyms, modmap,
				     dmxBell, dmxChangeKeyboardControl);
#ifdef XKB
	} else {
	    FILE *file;
	    XkbConfigRtrnRec config;

	    XkbComponentNamesRec names;
	    char *rules, *model, *layout, *variants, *options;

	    XkbDescPtr xkb;
	    int op, event, error, major, minor;

	    if (XkbQueryExtension(dsp,
				  &op, &event, &error, &major, &minor) == 0) {
		dmxLog(dmxError,
                       "Unable to initialize XKEYBOARD extension.\n");
		goto XkbError;
            }
	    xkb = XkbGetKeyboard(dsp,
                                 XkbGBN_AllComponentsMask, XkbUseCoreKbd);
	    if (xkb == NULL || xkb->geom == NULL) {
		dmxLog(dmxError, "Couldn't get keyboard.\n");
		goto XkbError;
	    }
	    XkbGetControls(dsp, XkbAllControlsMask, xkb);

	    memset(&names, 0, sizeof(XkbComponentNamesRec));
	    rules = XKB_DFLT_RULES_FILE;
	    model = XKB_DFLT_KB_MODEL;
	    layout = XKB_DFLT_KB_LAYOUT;
	    variants = XKB_DFLT_KB_VARIANT;
	    options = XKB_DFLT_KB_OPTIONS;
	    if (XkbInitialMap) {
		if ((names.keymap = strchr(XkbInitialMap, '/')) != NULL)
		    ++names.keymap;
		else
		    names.keymap = XkbInitialMap;
	    }

	    if ((file = fopen(XKB_BASE_DIRECTORY XKB_CONFIG_FILE, "r"))
		  != NULL) {
		if (XkbCFParse(file, XkbCFDflts, xkb, &config) == 0) {
		    dmxLog(dmxError, "Error parsing config file.\n");
		    fclose(file);
		    goto XkbError;
		}
		if (config.rules_file)
		    rules = config.rules_file;
		if (config.model)
		    model = config.model;
		if (config.layout)
		    layout = config.layout;
		if (config.variant)
		    variants = config.variant;
		if (config.options)
		    options = config.options;

		fclose(file);
	    }

	    XkbSetRulesDflts(rules, model, layout, variants, options);
	    XkbInitKeyboardDeviceStruct((pointer)pDev, &names, &keySyms,
                                        modmap, dmxBell,
                                        dmxChangeKeyboardControl);
	    XkbDDXChangeControls((pointer)pDev, xkb->ctrls, xkb->ctrls);
	    XkbFreeKeyboard(xkb, 0, False);
	}
#endif
#ifdef _XSERVER64
	xfree(keymap);
#else
	XFree(keymap);
#endif
	break;
    case DEVICE_ON: 
	pDev->on = TRUE;
	*dmxInput->pEventMask |= DMX_KEYBOARD_EVENT_MASK;
	XSelectInput(dsp, win, *dmxInput->pEventMask);
	break;
    case DEVICE_OFF: 
    case DEVICE_CLOSE: 
	pDev->on = FALSE;
	*dmxInput->pEventMask &= ~DMX_KEYBOARD_EVENT_MASK;
	XSelectInput(dsp, win, *dmxInput->pEventMask);
	break;
    }
    return Success;
}

