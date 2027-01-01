/*

    espec - Sinclair Spectrum emulator

    Copyright (C) 202y  Ian Cowburn (deathstation9000@gmail.com)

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

    AY sound emulation.  Only handles output ports.

*/
#ifndef ESPEC_AY8912_H
#define ESPEC_AY8912_H

#include <stddef.h>
#include <stdint.h>

struct AY8912;
typedef struct AY8912 AY8912;

/* Create a chip instance.  Pass in the clock frequency for the AY chip in
   clock.  The spectrum uses 1773400.  The audio sample frequency should be
   passed in frequency.
*/
AY8912	*AYCreate(unsigned clock, unsigned frequency);

/* Write to a register.
*/
void	AYWriteRegister(AY8912 *chip, uint8_t reg, uint8_t value);

/* Render output to a sample.  len is the number of samples/floats
*/
void	AYRender(AY8912 *chip, float *buffer, size_t len);

#endif
