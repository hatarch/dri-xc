.\" $XFree86: xc/programs/Xserver/hw/xfree86/drivers/tdfx/tdfx.cpp,v 1.4 2000/06/14 02:13:15 dawes Exp $ 
.\" shorthand for double quote that works everywhere.
.ds q \N'34'
.TH TDFX __drivermansuffix__ "Version 4.0.1"  "XFree86"
.SH NAME
tdfx \- 3Dfx video driver
.SH SYNOPSIS
.nf
.B "Section \*qDevice\*q"
.BI "  Identifier \*q"  devname \*q
.B  "  Driver \*qtdfx\*q"
\ \ ...
.B EndSection
.fi
.SH DESCRIPTION
.B tdfx 
is an XFree86 driver for 3Dfx video cards.
It supports the Voodoo Banshee, Voodoo3, Voodoo4 and Voodoo5
cards.
.SH SUPPORTED HARDWARE
The
.B tdfx
driver supports...
.SH CONFIGURATION DETAILS
Please refer to XF86Config(__filemansuffix__) for general configuration
details.  This section only covers configuration details specific to this
driver.
.PP
The following driver
.B Options
are supported:
.TP
.BI "Option \*qSLIAAMode\*q \*q" string \*q
Enable the Scan Line Interleave and AntiAlias mode.  The possible
choices for the
.I string
are
.IP "Plain" 0.5i
No SLI, one sample per pixel (so no antialiasing).
.IP "SLI" 0.5i
Use SLI, one sample per pixel (so no antialiasing).  This is the
default value.  If there is only one chip, this mode degrades to Plain.
.IP "TwoSample" 0.5i
Use two samples per pixel.  For one chip, each pixel is rendered
twice with slightly jittered coordinates each time, and the results
are averaged.  For two chips, each chip renders each pixel once
with slightly differently jittered coordinates, and the results
combined.  For four chips, each pair of chips act like the two
chip case, rendering each pixel slightly jittered.  The results
of the two pairs are then combined with SLI.
.IP "FourSample" 0.5i
Use four samples per pixel.  This is only possible with two or
more chips.  With one chip, this mode degrades to TwoSample.
For two chips, each chip renders each pixel twice
with slightly jittered coordinates, 
and the resulting four values are combined.  For four chips, each
chip renders each pixel once with slightly jittered coordinate,
and the results are combined.
.SH "SEE ALSO"
XFree86(1), XF86Config(__filemansuffix__), xf86config(1), Xserver(1), X(__miscmansuffix__)
.SH AUTHORS
Authors include: ...
