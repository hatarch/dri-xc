/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/rendition/vloaduc.h,v 1.2 1999/04/17 07:06:39 dawes Exp $ */

/*
 * file vloaduc.h
 *
 * loads microcode
 */

#ifndef _VLOADUC_H_
#define _VLOADUC_H_



/*
 * includes
 */

#include "vos.h"
#include "vtypes.h"



/*
 * defines 
 */



/*
 * function prototypes
 */

int v_load_ucfile(struct v_board_t *board, char *file_name);



#endif /* #ifndef _VLOADUC_H_ */

/*
 * end of file vloaduc.h
 */
