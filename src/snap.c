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


static void PutByte(FILE *fp, Z80Byte b)
{
    putc(b,fp);
}



/* ---------------------------------------- INTERFACES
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
