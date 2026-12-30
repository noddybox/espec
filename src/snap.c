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
#include <string.h>

#include "snap.h"
#include "util.h"


/* ---------------------------------------- MACROS
*/
#define ROMLEN 0x4000


/* ---------------------------------------- PRIVATE FUNCTIONS
*/
static Z80Word GetLSBWord(FILE *fp)
{
    if (fp)
    {
        int c1,c2;

        c1=getc(fp);
        c2=getc(fp);

        if (c1==EOF || c2==EOF)
            return 0;

        return c1+(c2<<8);
    }
    else
        return 0;
}


static Z80Word GetLSBWordAt(FILE *fp, long offset)
{
    if (fp)
    {
	fseek(fp, offset, SEEK_SET);
    }

    return GetLSBWord(fp);
}


static void PutLSBWord(FILE *fp, Z80Word w)
{
    if (fp)
    {
	putc(w&0xff,fp);
	putc(w>>8,fp);
    }
}


static Z80Byte GetByte(FILE *fp)
{
    int c;

    if (!fp || (c=getc(fp))==EOF)
        return 0;

    return c;
}


static int GetByteAt(FILE *fp, long offset)
{
    if (fp)
    {
	int c;

	fseek(fp, offset, SEEK_SET);

	c = getc(fp);

	return c == EOF ? 0 : c;
    }

    return 0;
}


static void PutByte(FILE *fp, Z80Byte b)
{
    putc(b,fp);
}


static void Z80Decompress(Z80Byte *buff, long bufflen, SNAP_Poke poke,
			  Z80Word addr, Z80Word len)
{
    size_t si;

    si = 0;

    while(si < bufflen)
    {
    	if ((si - bufflen) > 3 && buff[si] == 0x00 && buff[si + 1] == 0xed &&
		buff[si + 2] == 0xed && buff[si + 3] == 0x00)
	{
	    return;
	}
    	else if ((si - bufflen) > 3 && buff[si] == 0xed && buff[si + 1] == 0xed)
	{
	    int count = buff[si + 2];
	    int value = buff[si + 3];

	    for(; count; count--)
	    {
		if (poke)
		{
		    poke(addr++, value);
		}
	    }

	    si += 4;
	}
	else
	{
	    if (poke)
	    {
		poke(addr++, buff[si++]);
	    }
	}
    }
}



/* ---------------------------------------- TAP INTERFACES
*/
int TAPLoad(FILE *fp, Z80Byte id, Z80Word *addr, Z80Word *len, SNAP_Poke poke)
{
    Z80Word blen;
    Z80Byte type,b,csum,tape_csum;

    b=0;

    if (!fp)
    {
    	return FALSE;
    }

    /* Get length (wrapping file if at eof)
    */
    blen=GetLSBWord(fp);

    if (feof(fp))
    {
    	rewind(fp);
	blen=GetLSBWord(fp);
    }

    type=GetByte(fp);
    csum=id;

    /* Knock of block type from length
    */
    blen--;

    /* Have we found the requested block?
    */
    if (id==type)
    {
	while(blen && *len)
	{
	    b=GetByte(fp);
	    csum^=b;

	    poke(*addr,b);

	    (*addr)++;
	    (*len)--;
	    blen--;
	}

	/* Get the checksum
	*/
	if (blen)
	{
	    tape_csum=GetByte(fp);
	    blen--;
	}
	else
	    tape_csum=b;

	/* In case we've been request less bytes than the block size
	*/
	while(blen--)
	    fgetc(fp);

	/* Check the checksum
	*/
	return csum==tape_csum;
    }
    else
    {
    	/* If it's the wrong type, skip it
	*/
	while(blen--)
	    fgetc(fp);

	return FALSE;
    }
}


int TAPSave(FILE *fp, Z80Byte id, Z80Word *addr, Z80Word *len, SNAP_Peek peek)
{
    Z80Byte csum;

    if (!fp)
    	return FALSE;

    /* Write out the length and ID byte
    */
    PutLSBWord(fp,(*len)+2);
    PutByte(fp,id);

    /* Write out data and calc checksum
    */
    csum=id;

    while(*len)
    {
	Z80Byte b;

	b=peek(*addr);

    	PutByte(fp,b);
	csum^=b;
	(*addr)++;
	(*len)--;
    }

    PutByte(fp,csum);

    fflush(fp);

    return TRUE;
}


TAPContent *TAPListContents(FILE *fp, int *no)
{
    TAPContent *result = NULL;
    Z80Word len;
    long pos;

    *no = 0;
    pos = ftell(fp);
    rewind(fp);

    while((len = GetLSBWord(fp)) != 0)
    {
    	if (fgetc(fp) == 0 && len == 19)
	{
	    TAPContent *current;
	    unsigned char header[17];
	    int param;

	    fread(header, 1, 17, fp);
	    fgetc(fp);

	    result = Realloc(result, ++(*no) * sizeof *result);
	    current = result + (*no) - 1;

	    memcpy(current->filename, header + 1, 10);
	    current->filename[10] = 0;

	    param = header[13] | (int)header[14] << 8;
	    current->length = header[11] | (int)header[12] << 8;

	    switch(header[0])
	    {
	    	case 0:
		    current->type = TAP_PROGRAM_TYPE;
		    current->start_line = param >= 0x8000 ? -1 : param;
		    break;
	    	case 1:
		    current->type = TAP_NUMBER_ARRAY_TYPE;
		    break;
	    	case 2:
		    current->type = TAP_CHAR_ARRAY_TYPE;
		    break;
	    	case 3:
		    current->type = TAP_CODE_TYPE;
		    current->load_address = param;
		    break;
		default:
		    current->type = TAP_INVALID_TYPE;
		    break;
	    }
	}
	else
	{
	    fseek(fp, len - 1, SEEK_CUR);
	}
    }

    fseek(fp, pos, SEEK_SET);
    return result;
}


/* ---------------------------------------- Z80 SNAPSHOT INTERFACES
*/
const char *SNAPZ80Load(const char *path, Z80 *z80,
			SNAP_Poke poke, SNAP_Set setting)
{
    static char error[1204];
    FILE *fp;
    Z80State state;
    Z80Byte flags;
    int v23 = FALSE;
    long mem_start;
    long file_length;
    Z80Val cycles;

    Z80GetState(z80, &state);

    fp = fopen(path, "rb");

    if (!fp)
    {
    	snprintf(error, sizeof error, "Couldn't open:\n%s", path);
	return error;
    }

    fseek(fp, 0, SEEK_END);
    file_length = ftell(fp);

    state.PC = GetLSBWordAt(fp, 6);
    v23 = state.PC == 0;

    state.AF.w = GetByteAt(fp, 0) << 8 | GetByteAt(fp, 1);
    state.BC.w = GetLSBWordAt(fp, 2);
    state.DE.w = GetLSBWordAt(fp, 13);
    state.HL.w = GetLSBWordAt(fp, 4);
    state.SP = GetLSBWordAt(fp, 8);
    state.AF_.w = GetByteAt(fp, 21) << 8 | GetByteAt(fp, 22);
    state.BC_.w = GetLSBWordAt(fp, 15);
    state.DE_.w = GetLSBWordAt(fp, 17);
    state.HL_.w = GetLSBWordAt(fp, 19);
    state.IY.w = GetLSBWordAt(fp, 23);
    state.IX.w = GetLSBWordAt(fp, 25);
    state.IFF1 = GetByteAt(fp, 27);
    state.IFF2 = GetByteAt(fp, 28);
    state.IM = GetByteAt(fp, 29) & 0x03;
    state.I = GetByteAt(fp, 10);

    flags = GetByteAt(fp, 12);

    state.R = (GetByteAt(fp, 11) | 0x7f) | (flags & 0x01) << 7;

    mem_start = 30;

    if (v23)
    {
	if (GetByteAt(fp, 34) > 1)
	{
	    snprintf(error, sizeof error, "Unsupported hardware model");
	    fclose(fp);
	    return error;
	}

	state.PC = GetLSBWordAt(fp, 32);
	mem_start += GetLSBWordAt(fp, 30) + 2;

	cycles = GetLSBWordAt(fp, 55);
	cycles |= ((Z80Val)GetByteAt(fp, 57)) << 16;
    }
    else
    {
    	cycles = 0;
    }

    fseek(fp, mem_start, SEEK_SET);

    if (v23)
    {
	int len = GetLSBWord(fp);
	int page = GetByte(fp);

    	while(len > 0)
	{
	    Z80Word addr;

	    switch(page)
	    {
	    	case 4:
		    addr = 0x8000;
		    break;
		case 5:
		    addr = 0xc000;
		    break;
		case 8:
		    addr = 0x4000;
		    break;
		default:
		    addr = 0;
		    break;
	    }

	    if (len == 0xffff)
	    {
		for(int f; f < 0x4000; f++)
		{
		    Z80Byte b = GetByte(fp);

		    if (addr > 0)
		    {
		    	poke(addr++, b);
		    }
		}
	    }
	    else
	    {
		Z80Byte *buff;

		buff = Malloc(len);

		for(int f = 0; f < len; f++)
		{
		    buff[f] = GetByte(fp);
		}

		Z80Decompress(buff, len, addr == 0 ? NULL:poke, addr, 0x4000);

		free(buff);
	    }

	    len = GetLSBWord(fp);
	    page = GetByte(fp);
	}
    }
    else
    {
    	int compressed = flags & 0x20;

	if (!compressed)
	{
	    Z80Word addr;

	    if ((file_length - mem_start) < 0xc000)
	    {
		snprintf(error, sizeof error, "Uncompressed data too short");
		fclose(fp);
		return error;
	    }

	    if ((file_length - mem_start) > 0xc000)
	    {
		snprintf(error, sizeof error, "Uncompressed data too long");
		fclose(fp);
		return error;
	    }

	    addr = 0x4000;

	    while(addr > 0)
	    {
	    	poke(addr++, GetByte(fp));
	    }
	}
	else
	{
	    Z80Byte *buff;
	    long len = file_length - mem_start;

	    buff = Malloc(len);

	    for(long f = 0; f < file_length - mem_start; f++)
	    {
	    	buff[f] = GetByte(fp);
	    }

	    Z80Decompress(buff, len, poke, 0x4000, 0xc000);

	    free(buff);
	}
    }

    fclose(fp);

    setting(z80, SNAP_Z80_SET_BORDER, (flags >> 1) & 7);
    setting(z80, SNAP_Z80_SET_CYCLES, cycles);

    Z80SetState(z80, &state);

    return NULL;
}
