/*

    espec - Sinclair Spectrum emulator

    Copyright (C) 2003  Ian Cowburn (deathstation9000@gmail.com)

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA

    -------------------------------------------------------------------------

    Utilities for handling snapshots

*/

#ifndef ESPEC_SNAP_H
#define ESPEC_SNAP_H

#include <stdlib.h>
#include <stdio.h>

#include "z80.h"

/* ---------------------------------------- TYPES
*/

typedef Z80Byte	(*SNAP_Peek)(Z80Word address);
typedef void	(*SNAP_Poke)(Z80Word address, Z80Byte val);

typedef enum
{
    TAP_PROGRAM_TYPE,
    TAP_NUMBER_ARRAY_TYPE,
    TAP_CHAR_ARRAY_TYPE,
    TAP_CODE_TYPE,
    TAP_INVALID_TYPE
} TAPContentType;

typedef struct
{
    TAPContentType	type;
    char		filename[11];	/* Space padded -- always 10 chars */
    int			start_line;	/* For PROGRAM blocks.  -1 == none */
    int			load_address;	/* For CODE blocks */
    int			length;
} TAPContent;

typedef enum
{
    SNAP_Z80_SET_BORDER,
    SNAP_Z80_SET_CYCLES
} Z80HardwareSetting;

typedef void	(*SNAP_Set)(Z80 *cpu, Z80HardwareSetting setting, Z80Val val);


/* ---------------------------------------- TAP FILE INTERFACES
*/


/* Loads a block from a TAP file.  Returns FALSE for failure.
*/
int		TAPLoad(FILE *fp, Z80Byte id, Z80Word *addr,
			Z80Word *len, SNAP_Poke poke);


/* Saves a block to a TAP file.  Returns FALSE for failure
   (which it never does as long as fp is not NULL).
*/
int		TAPSave(FILE *fp, Z80Byte id, Z80Word *addr,
			Z80Word *len, SNAP_Peek peek);


/* Returns a list of the contents of the passed TAP file, NULL if there is no
   content.  A non-NULL return must be freed after use.  fp can point to any
   location in the file and will be restored after use.  no contains the number
   of items in the returned array, zero if none.
*/
TAPContent	*TAPListContents(FILE *fp, int *no);


/* ---------------------------------------- Z80 FILE INTERFACES
*/


/* Load a Z80 snapshot file.  If loading fails then an error reason is
   returned, otherwise NULL is returned.
*/
const char	*SNAPZ80Load(const char *path, Z80 *z80,
			    SNAP_Poke poke, SNAP_Set setting);


#endif
