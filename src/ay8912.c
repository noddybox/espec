/*

    espec - Sinclair Spectrum emulator

    Copyright (C) 2027  Ian Cowburn (deathstation9000@gmail.com)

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

    AY sound emulation.  Based on code written by Google AI, so not sure of
    the original source.

*/
#include <string.h>

#include "ay8912.h"
#include "util.h"


/* ---------------------------------------- TYPES
*/
struct AY8912
{
    unsigned	clock;
    unsigned	freq;
    uint8_t	regs[16];
    uint32_t	tone_cnt[3];
    uint8_t	tone_out[3];
    uint32_t	noise_cnt;
    uint32_t	noise_lfsr;
    uint32_t	env_cnt;
    uint8_t	env_step;
    uint8_t	env_holding;
    double	tick_accum;
};


/* ---------------------------------------- STATIC DATA
*/

/* Logarithmic DAC volume table (16 levels)
*/
static const float vol_table[16] =
{
    0.0000f, 0.0137f, 0.0205f, 0.0291f,
    0.0423f, 0.0618f, 0.0847f, 0.1369f,
    0.1691f, 0.2647f, 0.3527f, 0.4499f,
    0.5704f, 0.6873f, 0.8482f, 1.0000f
};


/* ---------------------------------------- PRIVATE FUNCTIONS
*/
static void ay_tick(AY8912 *chip)
{
    /* 1. Tone generators (Channels A, B, C)
    */
    for (int i = 0; i < 3; i++)
    {
        uint16_t period = chip->regs[i * 2] |
				((chip->regs[i * 2 + 1] & 0x0F) << 8);
        if (period == 0) period = 1;
        if (++chip->tone_cnt[i] >= period)
	{
            chip->tone_cnt[i] = 0;
            chip->tone_out[i] ^= 1;
        }
    }

    /* 2. Noise generator (17-bit LFSR)
    */
    uint8_t noise_period = chip->regs[6] & 0x1F;
    if (noise_period == 0) noise_period = 1;
    if (++chip->noise_cnt >= (uint32_t)(noise_period * 2))
    {
        chip->noise_cnt = 0;
        uint32_t bit = ((chip->noise_lfsr >> 0) ^ (chip->noise_lfsr >> 3)) & 1;
        chip->noise_lfsr = (chip->noise_lfsr >> 1) | (bit << 16);
    }

    /* 3. Envelope generator
    */
    uint16_t env_period = chip->regs[11] | (chip->regs[12] << 8);
    if (env_period == 0) env_period = 1;
    if (!chip->env_holding && ++chip->env_cnt >= env_period)
    {
        chip->env_cnt = 0;
        if (++chip->env_step >= 32)
	{
            uint8_t shape = chip->regs[13] & 0x0F;
            if (!(shape & 0x08) || (shape & 0x01))
	    { // Hold or non-continue
                chip->env_step = 31;
                chip->env_holding = 1;
            }
	    else
	    {
                chip->env_step = 0;
            }
        }
    }
}

/* ---------------------------------------- EXPORTED FUNCTIONS
*/

AY8912 *AYCreate(unsigned clock, unsigned freq)
{
    const static AY8912 template = {0};
    AY8912 *ret;

    ret = Malloc(sizeof *ret);
    memcpy(ret, &template, sizeof *ret);

    ret->clock = clock;
    ret->freq = freq;
    ret->noise_lfsr = 1;

    return ret;
}

void AYWriteRegister(AY8912 *chip, uint8_t reg, uint8_t value)
{
    if (reg > 15)
    {
    	return;
    }

    chip->regs[reg] = value;

    /* Envelope shape write resets envelope
    */
    if (reg == 13)
    {
        chip->env_step = 0;
        chip->env_holding = 0;
        chip->env_cnt = 0;
    }
}

void AYRender(AY8912 *chip, float *buffer, size_t samples)
{
    double ticks_per_sample = (chip->clock / 8.0) / chip->freq;
    uint8_t mixer = chip->regs[7];
    uint8_t shape = chip->regs[13] & 0x0F;

    for (int s = 0; s < samples; s++)
    {
        chip->tick_accum += ticks_per_sample;
        while (chip->tick_accum >= 1.0)
	{
            ay_tick(chip);
            chip->tick_accum -= 1.0;
        }

        /* Compute current envelope level (0..15)
	*/
        uint8_t env_vol = chip->env_step & 0x0F;
        if (!(shape & 0x04)) env_vol = 15 - env_vol; // Attack bit

        float mix = 0.0f;
        uint8_t noise_bit = chip->noise_lfsr & 1;

        for (int ch = 0; ch < 3; ch++)
	{
            uint8_t tone_en  = !((mixer >> ch) & 1);
            uint8_t noise_en = !((mixer >> (ch + 3)) & 1);
            uint8_t out = (!tone_en || chip->tone_out[ch]) &&
	    				(!noise_en || noise_bit);

            if (out)
	    {
                uint8_t amp_reg = chip->regs[8 + ch];
                uint8_t level = (amp_reg & 0x10) ? env_vol : (amp_reg & 0x0F);
                mix += vol_table[level];
            }
        }

	/* Normalize 3 channels
	*/
        buffer[s] = mix / 3.0f;
    }
}
