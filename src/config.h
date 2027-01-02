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

    Config file

*/

#ifndef ESPEC_CONFIG_H
#define ESPEC_CONFIG_H


/* Integer settings
*/
typedef enum
{
    CONF_FULLSCREEN,
    CONF_FRAMES_PER_SEC,
    CONF_SCALE,
    CONF_VOLUME,
    CONF_KEMPSTON_JOYSTICK,
    CONF_FULLER_JOYSTICK,
    CONF_KEMPSTON_MOUSE,
    CONF_ZX_PRINTER,
    CONF_NUM_INT
} IConfigVar;


/* String settings
*/
typedef enum
{
    CONF_ROMFILE,
    CONF_TAPEDIR,
    CONF_SNAPDIR,
    CONF_TRACEFILE,
    CONF_NUM_STRING
} SConfigVar;


/* Enum settings
*/
typedef enum
{
    CONF_MODEL,
    CONF_NUM_ENUM
} EConfigVar;

typedef enum
{
    e48,
    ePlus3
} ModelEnum;


/* Read config file
*/
void		ConfigRead(void);


/* Get integer setting
*/
int		IConfig(IConfigVar v);


/* Get string setting
*/
const char	*SConfig(SConfigVar v);


/* Get enum setting
*/
int 		EConfig(EConfigVar v);


/* Set integer setting
*/
void		IConfigSet(IConfigVar v, int value);


/* Set string setting
*/
void		SConfigSet(SConfigVar v, const char *value);


/* Set enum setting
*/
void		EConfigSet(EConfigVar v, int value);


/* Description of integer config item
*/
const char	*IConfigDescription(IConfigVar var);


/* Description of string config item
*/
const char	*SConfigDescription(SConfigVar var);


/* Description of enum config item
*/
const char	*EConfigDescription(EConfigVar var);


/* Save config
*/
void		ConfigSave(void);


#endif
