/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/rendition/vboard.h,v 1.2 1999/04/17 07:06:36 dawes Exp $ */
/*
 * vboard.h
 *
 * functions to interact with a Verite board
 */

#ifndef _VBOARD_H_
#define _VBOARD_H_


/*
 * includes
 */

#include "vtypes.h"



/*
 * function prototypes
 */

int v_initboard(struct v_board_t *board);
int v_resetboard(struct v_board_t *board);
int v_getmemorysize(struct v_board_t *board);



#endif /* #define _VBOARD_H_ */

/*
 * end of file vboard.h
 */
