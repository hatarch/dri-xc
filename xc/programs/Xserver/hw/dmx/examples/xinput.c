/* $XFree86$ */
/*
 * Copyright 2001,2002 Red Hat Inc., Durham, North Carolina.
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

#include <stdio.h>
#include <stdlib.h>
#include <X11/Xlib.h>
#include <X11/XKBlib.h>
#include <X11/extensions/XInput.h>
#include <X11/extensions/XKB.h>
#include <X11/extensions/XKBstr.h>
#include <sys/time.h>

int main(int argc, char **argv)
{
    Display              *display = NULL;
    int                  device   = -1;
    int                  count;
    int                  i, j;
    XDeviceInfo          *devInfo;
    XExtensionVersion    *ext;

    if (argc == 2 || argc == 3) {
        if (!(display = XOpenDisplay(argv[1]))) {
            printf("Cannot open display %s\n", argv[1]);
            return -1;
        }
        if (argc == 3) device = strtol(argv[2], NULL, 0);
    } else {
        printf("Usage: %s display [device]\n", argv[0]);
        return -1;
    }

    if (!display && !(display = XOpenDisplay(NULL))) {
        printf("Cannot open default display\n");
        return -1;
    }

    ext = XGetExtensionVersion(display, INAME);
    if (!ext || ext == (XExtensionVersion *)NoSuchExtension) {
        printf("No XInputExtension\n");
        return -1;
    }
    printf("%s version %d.%d\n",
           INAME, ext->major_version, ext->minor_version);

    if (!(devInfo = XListInputDevices(display, &count)) || !count) {
        printf("Cannot list devices\n");
        return -1;
    }

    for (i = 0; i < count; i++) {
        XAnyClassPtr any;
        const char   *kind   = "Unknown";
        int          has_key = 0;
        
        switch (devInfo[i].use) {
        case IsXPointer:         kind = "XPointer";         break;
        case IsXKeyboard:        kind = "XKeyboard";        break;
        case IsXExtensionDevice: kind = "XExtensionDevice"; break;
        }
        printf("%2lu %-20.20s %-16.16s",
               devInfo[i].id, devInfo[i].name ? devInfo[i].name : "", kind);

        for (j = 0, any = devInfo[i].inputclassinfo;
             j < devInfo[i].num_classes;
             any = (XAnyClassPtr)((char *)any + any->length), j++) {
            const char   *class = "unk";
            switch (any->class) {
            case KeyClass:       class = "key"; ++has_key; break;
            case ButtonClass:    class = "btn"; break;
            case ValuatorClass:  class = "val"; break;
            case FeedbackClass:  class = "fdb"; break;
            case ProximityClass: class = "prx"; break;
            case FocusClass:     class = "foc"; break;
            case OtherClass:     class = "oth"; break;
            }
            printf(" %s", class);
        }
        printf("\n");

        if (has_key) {
            XkbDescPtr           xkb;
            if ((xkb = XkbGetKeyboard(display,
                                      XkbAllComponentsMask,
                                      devInfo[i].id))) {
                printf("    Device id = %d\n", xkb->device_spec);
                printf("    Min keycode = 0x%02x\n", xkb->min_key_code);
                printf("    Max keycode = 0x%02x\n", xkb->max_key_code);
#define PRINTNAME(x)                                                     \
    printf("    %s = %s\n",                                              \
           #x, xkb->names->x ? XGetAtomName(display, xkb->names->x) : "")
                PRINTNAME(keycodes);
                PRINTNAME(geometry);
                PRINTNAME(symbols);
                PRINTNAME(types);
                PRINTNAME(compat);

                XkbGetIndicatorMap(display, ~0, xkb);
                printf("    %d indicators:\n",
                       xkb->indicators->phys_indicators);
                XkbGetNames(display, XkbIndicatorNamesMask, xkb);
                for (j = 0; j < xkb->indicators->phys_indicators; j++) {
                    printf("      %d: 0x%02x %s\n", j,
                           xkb->indicators->maps[j].flags,
                           xkb->names->indicators[j]
                           ? XGetAtomName(display, xkb->names->indicators[j])
                           : "");
                    xkb->indicators->maps[j].flags = 0;
                }
#if 0
                XkbSetIndicatorMap(display, 0xf, xkb);
#endif
                
                XkbFreeKeyboard(xkb, 0, True);
            }
        }

#if 0
        if (devInfo[i].use == IsXKeyboard) {
            int                   max;
            XkbComponentNamesRec  patterns = { "*", "*", "*", "*", "*", "*" };
            XkbComponentListPtr   list = XkbListComponents(display,
                                                           devInfo[i].id,
                                                           &patterns,
                                                           &max);
#define PRINT(x, y)                                                         \
            printf("%s = %d:\n", #x, list->x);                              \
            for (j =0 ; j < list->x; j++) printf("  %s\n", list->y[j].name)

            PRINT(num_keymaps, keymaps);
            PRINT(num_keycodes, keycodes);
            PRINT(num_types, types);
            PRINT(num_compat, compat);
            PRINT(num_symbols, symbols);
            PRINT(num_geometry, geometry);
            XkbFreeComponentList(list);
        }
#endif
    }
            

    if (device >=0){
        int         count = 0;
        XDevice     *dev;
        XEventClass event_list[100];
        int         event_type[100];
        char        *names[100];
        int         total = 0;

#define ADD(type)                                         \
        names[count] = #type;                             \
        type(dev, event_type[count], event_list[count]);  \
        if (event_type[count]) ++count
        

        dev = XOpenDevice(display, devInfo[device].id);
        ADD(DeviceKeyPress);
        ADD(DeviceKeyRelease);
        ADD(DeviceButtonPress);
        ADD(DeviceButtonRelease);
        ADD(DeviceMotionNotify);
        ADD(DeviceFocusIn);
        ADD(DeviceFocusOut);
        ADD(ProximityIn);
        ADD(ProximityOut);
        ADD(DeviceStateNotify);
        ADD(DeviceMappingNotify);
        ADD(ChangeDeviceNotify);
        
        for (i = 0; i < count; i++) {
            printf("Waiting for %s events of type %d (%lu) on 0x%08lx\n",
                   names[i],
                   event_type[i], event_list[i], DefaultRootWindow(display));
        }
        XSelectExtensionEvent(display, DefaultRootWindow(display),
                              event_list, count);
        
        for (;;) {
            XEvent event;
            XNextEvent(display, &event);
            for (i = 0; i < count; i++) {
                XDeviceMotionEvent *e = (XDeviceMotionEvent *)&event;
                if (event.type == event_type[i]) {
                    printf("%s (%d @ %d,%d; state=0x%04x, detail=%d)"
                           " axes_count=%d %d %d\n",
                           names[i],
                           e->type,
                           e->x, e->y,
                           e->state,
                           e->is_hint,
                           e->axes_count,
                           e->axis_data[0],
                           e->axis_data[1]);
                }
            }
            ++total;
#if 0
                                /* Used to check motion history for
                                 * extension devices. */
            if (!(total % 10)) {
                XDeviceTimeCoord *tc;
                int              n, m, a;
                struct timeval   tv;
                unsigned long    ms;
                gettimeofday(&tv, NULL);
                ms = tv.tv_sec * 1000 + tv.tv_usec / 1000;
                tc = XGetDeviceMotionEvents(display, dev, ms-1000, ms,
                                            &n, &m, &a);
                printf("Got %d events of mode %s with %d axes\n",
                       n, m == Absolute ? "Absolute" : "Relative", a);
                for (i = 0; i < n && i < 10; i++) {
                    printf("  %d: %lu %d %d\n",
                           i, tc[i].time, tc[i].data[0], tc[i].data[1]);
                }
                XFreeDeviceMotionEvents(tc);
            }
#endif                
        }
    }

    XCloseDisplay(display);
    return 0;
}
