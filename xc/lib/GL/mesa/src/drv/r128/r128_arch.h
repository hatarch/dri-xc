/* $XFree86$ */

/*
 * Authors:
 *   Michel Daenzer <daenzerm@student.ethz.ch>
 *
 */

#ifndef _R128_ARCH_H_
#define _R128_ARCH_H_


/* This header file is for architectural abstractions */


/* byte order aka endianness */

#include <endian.h>

#define R128_BIG_ENDIAN		__BIG_ENDIAN
#define R128_LITTLE_ENDIAN	__LITTLE_ENDIAN

#define R128_BYTE_ORDER		__BYTE_ORDER


#endif /* _R128_ARCH_H_ */
