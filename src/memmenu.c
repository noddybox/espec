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

    Provides the memory menu

*/
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#include "memmenu.h"
#include "spec.h"
#include "gfx.h"
#include "gui.h"
#include "util.h"
#include "exit.h"
#include "expr.h"
#include "file.h"
#include "config.h"

#include <SDL.h>

#define WHITE		GFXRGB(255,255,255)
#define BLACK		GFXRGB(0,0,0)
#define RED		GFXRGB(255,100,100)
#define GREEN		GFXRGB(100,255,100)
#define BLUE		GFXRGB(100,100,255)

#define MAX_MEM_CHANGE	1024
#define RAMSTART	0x4000
#define RAMSIZE		0xc000


/* ---------------------------------------- TYPES
*/
typedef struct
{
    int		no;
    int		*active;
    char	**expr;
} Breakpoint;


typedef struct
{
    Z80Word	addr;
    Z80Byte	val;
} MemChange;


typedef struct
{
    Z80Byte	ram[RAMSIZE];
} MemImage;


typedef struct
{
    Z80State	s;
    int		raw_mem;
    int		change_count;
} Trace;


/* ---------------------------------------- STATIC DATA
*/
static FILE		*trace=NULL;
static int		first_trace;
static Z80Byte		trace_mem[0x10000];
static MemImage		trace_current_mem;

static Breakpoint	bpoint={0,NULL,NULL};
static const char	*raised=NULL;
static int		lodged=FALSE;

static char		bpoint_file[MAX_PATH_BUFF] = ".";
static const char	*bpoint_ext = "brk";
static const char	*bpoint_magic = "!BRKPT";

static Z80		*trace_cpu;

/* ---------------------------------------- PROTOS
*/
static int		Instruction(Z80 *z80, Z80Val data);
static int		Expand(void *client, const char *p, long *res);


/* ---------------------------------------- PRIVATE FUNCTIONS
*/
static int StrEq(const char *a, const char *b)
{
    while(*a && *b && tolower(*a)==tolower(*b))
    {
        a++;
        b++;
    }

    if (*a || *b)
        return FALSE;
    else
        return TRUE;
}


static int GetLabel(const char *label, Z80Word *result)
{
    const Z80Label *labels = SPECGetLabel();

    for(int f = 0; labels[f].label; f++)
    {
    	if (StrEq(label, labels[f].label))
	{
	    *result = labels[f].address;
	    return TRUE;
	}
    }

    return FALSE;
}


static int Expand(void *client, const char *p, long *res)
{
    Z80State state;
    Z80 *cpu;
    int ok=TRUE;

    cpu=client;

    Z80GetState(cpu, &state);

    if (StrEq(p,"AF"))
    	*res=state.AF.w;
    else if (StrEq(p,"BC"))
    	*res=state.BC.w;
    else if (StrEq(p,"DE"))
    	*res=state.DE.w;
    else if (StrEq(p,"HL"))
    	*res=state.HL.w;
    else if (StrEq(p,"IX"))
    	*res=state.IX.w;
    else if (StrEq(p,"IY"))
    	*res=state.IY.w;
    else if (StrEq(p,"SP"))
    	*res=state.SP;
    else if (StrEq(p,"PC"))
    	*res=state.PC;
    else if (StrEq(p,"A"))
    	*res=state.AF.b.hi;
    else if (StrEq(p,"F"))
    	*res=state.AF.b.lo;
    else if (StrEq(p,"B"))
    	*res=state.BC.b.hi;
    else if (StrEq(p,"C"))
    	*res=state.BC.b.lo;
    else if (StrEq(p,"D"))
    	*res=state.DE.b.hi;
    else if (StrEq(p,"E"))
    	*res=state.DE.b.lo;
    else if (StrEq(p,"H"))
    	*res=state.HL.b.hi;
    else if (StrEq(p,"L"))
    	*res=state.HL.b.lo;
    else if (StrEq(p,"AF_"))
    	*res=state.AF_.w;
    else if (StrEq(p,"BC_"))
    	*res=state.BC_.w;
    else if (StrEq(p,"DE_"))
    	*res=state.DE_.w;
    else if (StrEq(p,"HL_"))
    	*res=state.HL_.w;
    else if (StrEq(p,"A_"))
    	*res=state.AF_.b.hi;
    else if (StrEq(p,"F_"))
    	*res=state.AF_.b.lo;
    else if (StrEq(p,"B_"))
    	*res=state.BC_.b.hi;
    else if (StrEq(p,"C_"))
    	*res=state.BC_.b.lo;
    else if (StrEq(p,"D_"))
    	*res=state.DE_.b.hi;
    else if (StrEq(p,"E_"))
    	*res=state.DE_.b.lo;
    else if (StrEq(p,"H_"))
    	*res=state.HL_.b.hi;
    else if (StrEq(p,"L_"))
	*res=state.HL_.b.lo;
    else if (StrEq(p,"IM"))
	*res=state.IM;
    else if (StrEq(p,"R"))
	*res=state.R;
    else if (StrEq(p,"IFF1"))
	*res=state.IFF1;
    else if (StrEq(p,"IFF2"))
	*res=state.IFF2;
    else if (StrEq(p,"IRQ"))
	*res=state.irq;
    else if (StrEq(p,"NMI"))
	*res=state.nmi;
    else if (*p == '#')
    {
	long n;

	if (ExprEval(p + 1, &n, Expand, client))
	{
	    *res = Z80ReadMemoryByte(cpu, n);
	}
	else
	{
	    ok = FALSE;
	}
    }
    else if (*p == '@')
    {
	long n;

	if (ExprEval(p + 1, &n, Expand, client))
	{
	    *res = Z80ReadMemoryWord(cpu, n);
	}
	else
	{
	    ok = FALSE;
	}
    }
    else
    {
	Z80Word n;

	if (GetLabel(p, &n))
	{
	    *res = n;
	}
	else
	{
	    ok = FALSE;
	}
    }

    return ok;
}


static int BreaksActive(void)
{
    int f;
    int ret=FALSE;

    for(f=0;f<bpoint.no && !ret;f++)
    	ret|=bpoint.active[f];

    return ret;
}


static void SetCallback(Z80 *z80)
{
    if ((trace || BreaksActive()) && !lodged)
    {
	Z80LodgeCallback(z80,eZ80_Instruction,Instruction);
	lodged=TRUE;
    }
}


static void ClearCallback(Z80 *z80)
{
    if (!trace && !BreaksActive() && lodged)
    {
	Z80RemoveCallback(z80,eZ80_Instruction,Instruction);
	lodged=FALSE;
    }
}


static int AddBreak(Z80 *z80, const char *expr)
{
    bpoint.no++;
    bpoint.expr=Realloc(bpoint.expr,bpoint.no * sizeof(*bpoint.expr));
    bpoint.active=Realloc(bpoint.active,bpoint.no * sizeof(*bpoint.active));

    bpoint.expr[bpoint.no-1]=StrCopy(expr);
    bpoint.active[bpoint.no-1]=TRUE;

    SetCallback(z80);

    return bpoint.no-1;
}


static void DeleteBreak(Z80 *z80, int no)
{
    int f;

    if (no>=bpoint.no)
    	return;

    free(bpoint.expr[no]);

    for(f=no;f<bpoint.no-1;f++)
    {
	bpoint.expr[f]=bpoint.expr[f+1];
	bpoint.active[f]=bpoint.active[f+1];
    }

    bpoint.no--;

    if (bpoint.no==0)
    {
	free(bpoint.expr);
	bpoint.expr=NULL;
	bpoint.active=NULL;
    }
    else
    {
	bpoint.expr=Realloc(bpoint.expr,
			    bpoint.no * sizeof(*bpoint.expr));
	bpoint.active=Realloc(bpoint.active,
			      bpoint.no * sizeof(*bpoint.active));
    }

    ClearCallback(z80);
}


static void Centre(const char *p, int y, Uint32 col)
{
    GFXPrint((GFX_WIDTH-strlen(p)*8)/2,y,col,"%s",p);
}


static void CentrePaper(const char *p, int y, Uint32 pen, Uint32 paper)
{
    GFXPrintPaper((GFX_WIDTH-strlen(p)*8)/2,y,pen,paper,"%s",p);
}


static void DisplayMenu(void)
{
    static const char *menu[]=
    {
    	"1   - Disassemble/Hex dump  ",
    	"2   - Disassemble to file   ",
	"3   - Start/Stop trace log  ",
	"4   - Playback trace log    ",
	"5   - Add a new breakpoint  ",
	"6   - Set active breakpoints",
	"7   - Remove a breakpoint   ",
	"8   - Clear all breakpoints ",
	"9   - Monitor               ",
	"L   - Display defined labels",
	"R   - Reset                 ",
	"B   - Save breakpoints      ",
	"O   - Load breakpoints      ",
	"Z   - Load Z80 snapshot     ",
	"D   - Delete trace file     ",
	"X   - Exit (without confirm)",
    	"ESC - Return                ",
	NULL
    };

    int f;

    GFXClear(BLACK);

    Centre("MEMORY MENU",0,WHITE);
    Centre("Select an option",10,RED);

    f=0;

    while(menu[f])
    {
    	Centre(menu[f],25+f*10,WHITE);
	f++;
    }
}


static const char *FlagString(Z80Byte flag)
{
    static char s[]="76543210";
    static char c[]="SZ5H3PNC";
    int f;

    for(f=0;f<8;f++)
        if (flag&(1<<(7-f)))
            s[f]=c[f];
        else
            s[f]='-';

    return s;
}


void DisplayZ80State(Z80State *s, int y, Uint32 col)
{
    GFXPrintPaper(0,y,col,BLACK,
		  "PC=%4.4x  A=%2.2x     F=%s",
		  s->PC,s->AF.b.hi,FlagString(s->AF.b.lo));
    y+=8;
    GFXPrintPaper(0,y,col,BLACK,
    		  "BC=%4.4x  DE=%4.4x  HL=%4.4x",
		  s->BC.w,s->DE.w,s->HL.w);
    y+=8;
    GFXPrintPaper(0,y,col,BLACK,
    		  "IX=%4.4x  IY=%4.4x  SP=%4.4x",
		  s->IX.w,s->IY.w,s->SP);
    y+=8;
    GFXPrintPaper(0,y,col,BLACK,
    		  "AF'=%4.4x BC'=%4.4x DE'=%4.4x HL'=%4.4x",
		  s->AF_.w,s->BC_.w,s->DE_.w,s->HL_.w);
    y+=8;
    GFXPrintPaper(0,y,col,BLACK,
    		  "I=%2.2x     IM=%2.2x    R=%2.2x",
		  s->I,s->IM,s->R);
    y+=8;
    GFXPrintPaper(0,y,col,BLACK,
    		  "IFF1=%2.2x  IFF2=%2.2x",
		  s->IFF1,s->IFF2);
    y+=8;
    GFXPrintPaper(0,y,col,BLACK,
    		  "IRQ:%c NMI:%c CYCLE: %lu",
				  s->irq ? FONT_TICK : ' ',
		  		  s->nmi ? FONT_TICK : ' ',
				  s->cycle);
}


static int EnterAddress(const char *prompt, Z80 *z80, Z80Word *w, int seed)
{
    const char *p;
    long l;
    char buff[80] = {0};

    if (seed)
    {
    	snprintf(buff, sizeof buff, "0x%4.4x", *w);
    }

    p=GUIInputString(prompt ? prompt : "Address?", buff);

    if (p && *p)
    {
	if (ExprEval(p,&l,Expand,z80))
	{
	    *w=(Z80Word)l;
	    return TRUE;
	}
	else
	{
	    GUIMessage(eMessageBox,"ERROR","%s",ExprError());
	}
    }

    return FALSE;
}


static int EnterLong(const char *prompt, long *l)
{
    const char *p;

    p=GUIInputString(prompt ? prompt : "Value?","");

    if (p && *p)
    {
    	*l=strtol(p,NULL,0);
	return TRUE;
    }

    return FALSE;
}


static void DoDisassem(Z80 *z80, const Z80State *s)
{
    static int hexmode=FALSE;
    Z80Word pc=s->PC;
    int quit=FALSE;

    while(!quit)
    {
	SDL_Event *e;
	int is_text;
	Z80Word curr=0;
	Z80Word next=0;
	int f;

	GFXClear(BLACK);

    	Centre("DISASSEMBLY",0,WHITE);
    	Centre("Press F1 for help",9,RED);

	curr=pc;

	for(f=0;f<GFX_HEIGHT/8-8;f++)
	{
	    char s[80];
	    char *p;
	    int y;

	    y=24+f*8;

	    GFXPrint(0,y,GREEN,"%4.4x",curr);

	    if (hexmode)
	    {
		int n;
		char asc[9];

	    	for(n=0;n<8;n++)
		{
		    Z80Byte b;

		    b = Z80ReadMemoryByte(z80, curr);

		    GFXPrint(40+n*24,y,WHITE,"%2.2x",(int)b);

		    curr++;

		    if (isprint(b))
		    	asc[n]=b;
		    else
		    	asc[n]='.';
		}

		asc[8]=0;

		GFXPrint(40+8*24,y,RED,"%s",asc);
	    }
	    else
	    {
		char *save;

		strcpy(s,Z80Disassemble(z80,&curr,FALSE));

		p=strtok_r(s,";",&save);
		GFXPrint(40,y,WHITE,"%s",p);
	    }

	    if (f==0)
		next=curr;
	}

	GFXEndFrame(FALSE);

	e=GFXWaitKey(&is_text);

	if (!is_text)
	{
	    switch(e->key.keysym.sym)
	    {
		case SDLK_F1:
		    if (hexmode)
		    {
			GUIMessage(eMessageBox, "HEX MODE HELP","%s",
				    "ESC         - Exit              \n"
				    "H           - Switch disassembly\n"
				    "I           - Enter bytes       \n"
				    "L           - Load from file    \n"
				    "S           - Save to file      \n"
				    "Enter       - Enter address     \n"
				    "Up          - Prev line         \n"
				    "Down        - Next line         \n"
				    "Page Up     - Back 1 page       \n"
				    "Page Down   - Forward 1 page    \n"
				    "Left        - Back 1 byte       \n"
				    "Right       - Forward 1 bytes   ");
		    }
		    else
		    {
			GUIMessage(eMessageBox, "DISASSEMBLY HELP","%s",
				    "ESC         - Exit              \n"
				    "H           - Switch hex mode   \n"
				    "I           - Enter bytes       \n"
				    "L           - Load from file    \n"
				    "S           - Save to file      \n"
				    "Enter       - Enter address     \n"
				    "Up          - Prev byte         \n"
				    "Down        - Next op           \n"
				    "Page Up     - Back 1 page       \n"
				    "Page Down   - Forward 1 page    \n"
				    "Left        - Forward 1024 bytes\n"
				    "Right       - Back 1024 bytes   ");
		    }
		    break;

		case SDLK_ESCAPE:
		    quit=TRUE;
		    break;

		case SDLK_RETURN:
		case SDLK_KP_ENTER:
		    EnterAddress(NULL,z80,&pc,FALSE);
		    break;

		case SDLK_UP:
		    if (hexmode)
			pc-=8;
		    else
			pc--;
		    break;

		case SDLK_DOWN:
		    pc=next;
		    break;

		case SDLK_PAGEUP:
		    if (hexmode)
			pc-=21*8;
		    else
			pc-=21;
		    break;

		case SDLK_PAGEDOWN:
		    pc=curr;
		    break;

		case SDLK_LEFT:
		    if (hexmode)
		    {
		    	pc--;
		    }
		    else
		    {
			pc -= 1024;
		    }
		    break;

		case SDLK_RIGHT:
		    if (hexmode)
		    {
		    	pc++;
		    }
		    else
		    {
			pc += 1024;
		    }
		    break;

		default:
		    break;
	    }
	}
	else
	{
	    switch(toupper(GFX_TEXT_ASCII(e)))
	    {
		case 'H':
		    hexmode=!hexmode;
		    break;

		case 'I':
		{
		    char prompt[32];
		    const char *input;
		    char *copy = NULL;

		    snprintf(prompt, sizeof prompt, "0x%4.4x:",
		    			(unsigned int)pc);

		    input = GUIInputString(prompt, "");

		    if (input)
		    {
			copy = StrCopy(input);
		    }

		    if (copy)
		    {
			Z80Word poke = pc;
			char *save;
		    	char *p;

			p = strtok_r(copy, ",", &save);

			while(p)
			{
			    long val;

			    if (ExprEval(p, &val, Expand, z80))
			    {
			    	SPECPoke(z80, poke, (Z80Byte)val);
			    }
			    else
			    {
			    	GUIMessage(eMessageBox, "ERROR",
					    "Invalid expression: %s", p);
			    }

			    poke++;
			    p = strtok_r(NULL, ",", &save);
			}
		    }

		    free(copy);
		    break;
		}

		case 'L':
		{
		    static char fname[MAX_PATH_BUFF]=".";
		    FILE *fp;
		    Z80Word start = pc;

		    if (EnterAddress("Load to address?", z80, &start, TRUE) &&
			GUIFileSelect("SELECT FILE", TRUE, fname, fname, NULL))
		    {
			if (!(fp=fopen(fname,"rb")))
			{
			    GUIMessage(eMessageBox,"ERROR",
			    		"Couldn't open file:\n%s", fname);
			}
			else
			{
			    int c;

			    c = fgetc(fp);

			    while(c != EOF)
			    {
				SPECPoke(z80, start++, (Z80Byte)c);
				c = fgetc(fp);
			    }

			    fclose(fp);
			}
		    }

		    break;
		}

		case 'S':
		{
		    static char fname[MAX_PATH_BUFF]=".";
		    FILE *fp;
		    Z80Word start = pc;
		    Z80Word len;

		    if (EnterAddress("Save from address?", z80, &start, TRUE) &&
			EnterAddress("How many bytes?", z80, &len, FALSE) &&
			GUIFileSelect("SELECT FILE", FALSE, fname, fname, NULL))
		    {
			if (!(fp=fopen(fname,"wb")))
			{
			    GUIMessage(eMessageBox,"ERROR",
			    		"Couldn't create file:\n%s", fname);
			}
			else
			{
			    while(len--)
			    {
			    	fputc(Z80ReadMemoryByte(z80, start++), fp);
			    }

			    fclose(fp);
			}
		    }

		    break;
		}

		default:
		    break;
	    }
	}
    }
}


static void DoDisassemFile(Z80 *z80, const Z80State *s)
{
    static char fname[MAX_PATH_BUFF]=".";
    FILE *fp;
    Z80Word start;
    Z80Word len;
    Z80Word prev;
    const char *p;

    if (EnterAddress("Disassemble from?",z80,&start,FALSE) &&
	EnterAddress("For how many bytes?",z80,&len,FALSE) &&
	GUIFileSelect("SELECT FILE", FALSE, fname, fname, NULL))
    {
	if (!(fp=fopen(fname,"w")))
	{
	    GUIMessage(eMessageBox,"ERROR","Couldn't create file:\n%s",fname);
	    return;
	}

	prev=len;

	while(len<=prev)
	{
	    Z80Word orig=start;

	    fprintf(fp,"%4.4x: %s\n",orig,Z80Disassemble(z80,&start,FALSE));
	    prev=len;
	    len-=(start-orig);
	}

	fclose(fp);
    }
}


static int GetChanges(Z80Byte *to, const Z80Byte *from,
		      MemChange *changes, int *count)
{
    *count = 0;

    for(int f = 0; f < RAMSIZE; f++)
    {
    	if (to[f] != from[f])
	{
	    to[f] = from[f];

	    if (*count < MAX_MEM_CHANGE)
	    {
	    	changes[*count].addr = f;
		changes[*count].val = from[f];
		(*count)++;
	    }
	}
    }

    return *count < MAX_MEM_CHANGE;
}


static void AddTrace(Z80 *z80)
{
    Trace t;

    Z80GetState(z80, &t.s);

    if (first_trace)
    {
    	first_trace = FALSE;
	memcpy(trace_current_mem.ram, SPECCurrentRam(), RAMSIZE);
	t.raw_mem = TRUE;
	t.change_count = 0;
	fwrite(&t, sizeof t, 1, trace);
	fwrite(&trace_current_mem, sizeof trace_current_mem, 1, trace);
    }
    else
    {
    	if (memcmp(trace_current_mem.ram, SPECCurrentRam(), RAMSIZE) == 0)
	{
	    t.raw_mem = FALSE;
	    t.change_count = 0;
	    fwrite(&t, sizeof t, 1, trace);
	}
	else
	{
	    MemChange changes[MAX_MEM_CHANGE];
	    int count;

	    if (GetChanges(trace_current_mem.ram, SPECCurrentRam(),
			    changes, &count))
	    {
		t.raw_mem = FALSE;
		t.change_count = count;
		fwrite(&t, sizeof t, 1, trace);
		fwrite(changes, sizeof changes[0], count, trace);
	    }
	    else
	    {
		t.raw_mem = TRUE;
		t.change_count = 0;
		fwrite(&t, sizeof t, 1, trace);
		fwrite(&trace_current_mem, sizeof trace_current_mem, 1, trace);
	    }
	}
    }
}


static int Instruction(Z80 *z80, Z80Val data)
{
    int f;

    if (trace)
    {
	AddTrace(z80);
    }

    for(f=0;f<bpoint.no;f++)
	if (bpoint.active[f])
	{
	    long l;

	    if (strstr(bpoint.expr[f], "=="))
	    {
		if (ExprEval(bpoint.expr[f],&l,Expand,z80))
		{
		    if (l)
			raised=bpoint.expr[f];
		}
	    }
	    else
	    {
		if (ExprEval(bpoint.expr[f],&l,Expand,z80))
		{
		    if (l == Z80GetPC(z80))
			raised=bpoint.expr[f];
		}
	    }
	}

    return TRUE;
}


static void EnableTrace(Z80 *z80, Z80State *s)
{
    if (!trace)
    {
    	trace = fopen(SConfig(CONF_TRACEFILE), "wb");

	if (trace)
	{
	    GUIMessage(eMessageBox,"NOTICE","Created trace log");
	    SetCallback(z80);
	    first_trace = TRUE;
	    memset(trace_current_mem.ram, 0, RAMSIZE);
	}
	else
	{
	    GUIMessage(eMessageBox,"ERROR","Failed to create trace log");
	}
    }
}


static void DisableTrace(Z80 *z80)
{
    if (trace)
    {
	GUIMessage(eMessageBox,"NOTICE","Closing current trace log");
    	fclose(trace);
	trace=NULL;
	ClearCallback(z80);
    }
}


static void DisplayMemStack(Z80 *cpu, int x, int y, const char *name,
			    Z80Word start, int count, Z80Word expect,
			    int as_byte)
{
    int f;

    GFXPrint(x,y,GREEN,"%s",name);

    for(f = 0; f < count; f++)
    {
	Uint32 paper;

	if (start == expect)
	{
	    paper = RED;
	}
	else
	{
	    paper = BLACK;
	}

    	GFXPrintPaper(x, y + f * 8 + 12, GREEN, paper, "%4.4x", start);

	if (as_byte)
	{
	    GFXPrintPaper(x + 32, y + f * 8 + 12, WHITE, paper, " %2.2x", 
				(unsigned)Z80ReadMemoryByte(cpu, start));

	    start++;
	}
	else
	{
	    GFXPrintPaper(x + 32, y + f * 8 + 12, WHITE, paper, " %4.4x", 
				(unsigned)Z80ReadMemoryWord(cpu, start));

	    start += 2;
	}
    }
}


static void DisplayMemStackBare(const Z80Byte *memory, int x, int y,
				const char *name, Z80Word start, int count,
				Z80Word expect, int as_byte)
{
    int f;

    GFXPrint(x,y,GREEN,"%s",name);

    for(f = 0; f < count; f++)
    {
	Uint32 paper;

	if (start == expect)
	{
	    paper = RED;
	}
	else
	{
	    paper = BLACK;
	}

    	GFXPrintPaper(x, y + f * 8 + 12, GREEN, paper, "%4.4x", start);

	if (as_byte)
	{
	    GFXPrintPaper(x + 32, y + f * 8 + 12, WHITE, paper, " %2.2x", 
				(unsigned)memory[start]);

	    start++;
	}
	else
	{
	    GFXPrintPaper(x + 32, y + f * 8 + 12, WHITE, paper, " %4.4x", 
				(unsigned)memory[start] |
				 (unsigned)memory[start + 1] << 8);

	    start += 2;
	}
    }
}


static long TraceStepCount(FILE *fp)
{
    Trace t;
    long steps = 0;

    rewind(fp);

    while(fread(&t, sizeof t, 1, fp) == 1)
    {
    	if (t.raw_mem)
	{
	    fseek(fp, sizeof(MemImage), SEEK_CUR);
	}
	else if (t.change_count)
	{
	    fseek(fp, sizeof(MemChange) * t.change_count, SEEK_CUR);
	}

	steps++;
    }

    rewind(fp);

    return steps;
}


static int LoadStep(FILE *fp, long step, Trace *t)
{
    rewind(fp);

    do
    {
	if (fread(t, sizeof *t, 1, fp) != 1)
	{
	    return FALSE;
	}

    	if (t->raw_mem)
	{
	    MemImage img;

	    fread(&img, sizeof img, 1, fp);
	    memcpy(trace_mem + RAMSTART, img.ram, RAMSIZE);
	}
	else if (t->change_count)
	{
	    MemChange change[MAX_MEM_CHANGE];

	    fread(change, sizeof change[0], t->change_count, fp);

	    for(int f = 0; f < t->change_count; f++)
	    {
	    	trace_mem[RAMSTART + change[f].addr] = change[f].val;
	    }
	}
    } while(step--);

    rewind(fp);

    return TRUE;
}


static void PlaybackViewer(const Z80State *s)
{
    static int hexmode = FALSE;
    Z80Word pc = s->PC;
    int quit = FALSE;

    while(!quit)
    {
	SDL_Event *e;
	int is_text;
	Z80Word curr=0;
	Z80Word next=0;
	int f;

	GFXClear(BLACK);

    	Centre("TRACE MEMORY VIEWER",0,WHITE);
    	Centre("Press F1 for help",9,RED);

	curr = pc;

	for(f=0;f<GFX_HEIGHT/8-8;f++)
	{
	    char s[80];
	    char *p;
	    int y;

	    y=24+f*8;

	    GFXPrint(0,y,GREEN,"%4.4x",curr);

	    if (hexmode)
	    {
		int n;
		char asc[9];

	    	for(n=0;n<8;n++)
		{
		    Z80Byte b = trace_mem[curr];

		    GFXPrint(40+n*24,y,WHITE,"%2.2x",(unsigned)b);

		    curr++;

		    if (isprint(b))
		    	asc[n]=b;
		    else
		    	asc[n]='.';
		}

		asc[8]=0;

		GFXPrint(40+8*24,y,RED,"%s",asc);
	    }
	    else
	    {
		char *save;

		strcpy(s, Z80Disassemble(trace_cpu, &curr, FALSE));

		p=strtok_r(s, ";", &save);
		GFXPrint(40, y, WHITE, "%s", p);
	    }

	    if (f == 0)
		next=curr;
	}

	GFXEndFrame(FALSE);

	e = GFXWaitKey(&is_text);

	if (!is_text)
	{
	    switch(e->key.keysym.sym)
	    {
		case SDLK_F1:
		    if (hexmode)
		    {
			GUIMessage(eMessageBox, "HEX MODE HELP","%s",
				    "ESC         - Exit              \n"
				    "H           - Switch disassembly\n"
				    "Enter       - Enter address     \n"
				    "Up          - Prev line         \n"
				    "Down        - Next line         \n"
				    "Page Up     - Back 1 page       \n"
				    "Page Down   - Forward 1 page    \n"
				    "Left        - Back 1 byte       \n"
				    "Right       - Forward 1 bytes   ");
		    }
		    else
		    {
			GUIMessage(eMessageBox, "DISASSEMBLY HELP","%s",
				    "ESC         - Exit              \n"
				    "H           - Switch hex mode   \n"
				    "Enter       - Enter address     \n"
				    "Up          - Prev byte         \n"
				    "Down        - Next op           \n"
				    "Page Up     - Back 1 page       \n"
				    "Page Down   - Forward 1 page    \n"
				    "Left        - Forward 1024 bytes\n"
				    "Right       - Back 1024 bytes   ");
		    }
		    break;

		case SDLK_ESCAPE:
		    quit = TRUE;
		    break;

		case SDLK_RETURN:
		case SDLK_KP_ENTER:
		{
		    const char *p = GUIInputString("Address?", "");

		    if (p && *p)
		    {
		    	pc = (Z80Word)strtol(p, NULL, 0);
		    }

		    break;
		}

		case SDLK_UP:
		    if (hexmode)
			pc-=8;
		    else
			pc--;
		    break;

		case SDLK_DOWN:
		    pc=next;
		    break;

		case SDLK_PAGEUP:
		    if (hexmode)
			pc-=21*8;
		    else
			pc-=21;
		    break;

		case SDLK_PAGEDOWN:
		    pc=curr;
		    break;

		case SDLK_LEFT:
		    if (hexmode)
		    {
		    	pc--;
		    }
		    else
		    {
			pc -= 1024;
		    }
		    break;

		case SDLK_RIGHT:
		    if (hexmode)
		    {
		    	pc++;
		    }
		    else
		    {
			pc += 1024;
		    }
		    break;

		default:
		    break;
	    }
	}
	else
	{
	    switch(toupper(GFX_TEXT_ASCII(e)))
	    {
		case 'H':
		    hexmode=!hexmode;
		    break;

		default:
		    break;
	    }
	}
    }
}


static void PlaybackSearch(FILE *fp, long *pos, long max)
{
    Trace t;
    const char *expr;
    long l;
    long current = *pos;
    int scale = max / GFX_WIDTH;

    if (scale < 1)
    {
    	scale = 1;
    }

    expr = GUIInputString("Expression?","");

    if (!expr || !*expr)
    {
    	return;
    }

    GFXRect(0, GFX_HEIGHT - 10, GFX_WIDTH, 10, BLACK, TRUE);

    while(LoadStep(fp, current, &t))
    {
	SDL_Event *key;

	key = GFXGetKey();

	if (key && key->key.state != SDL_PRESSED &&
		key->key.keysym.sym == SDLK_ESCAPE)
	{
	    return;
	}

	GFXRect(0, GFX_HEIGHT - 10, current / scale, 10, GREEN, TRUE);
	GFXEndFrame(FALSE);

    	Z80SetState(trace_cpu, &t.s);

	if (ExprEval(expr, &l, Expand, trace_cpu))
	{
	    if (l == 1)
	    {
	    	*pos = current;
		return;
	    }
	}
	else
	{
	    GUIMessage(eMessageBox,"INVALID EXPRESSION","%s",ExprError());
	    return;
	}

	current++;
    }

    GUIMessage(eMessageBox, "NOTICE","Expression not found");
}


static void PlaybackTrace(Z80 *z80)
{
    const int stack_display_size = 4;
    FILE *fp;
    int quit;
    long prev_pos;
    long pos;
    long max_pos;
    Z80Word pc;
    Trace t;
    int regdisp = 0;

    fp = fopen(SConfig(CONF_TRACEFILE), "rb");

    if (!fp)
    {
	GUIMessage(eMessageBox,"ERROR","Couldn't open trace file");
	return;
    }

    max_pos = TraceStepCount(fp);

    if (max_pos == 0)
    {
	GUIMessage(eMessageBox,"ERROR","Empty trace file");
	fclose(fp);
	return;
    }

    pos = 0;
    prev_pos = pos;
    pc = 0;
    quit = FALSE;

    while(!quit)
    {
	SDL_Event *e;
	int is_text;
	int f;

	GFXClear(BLACK);

    	Centre("TRACE PLAYBACK",0,WHITE);
    	Centre("Press F1 for help",9,RED);

	LoadStep(fp, pos, &t);

	DisplayZ80State(&t.s,136,WHITE);

	for(f=0;f<10;f++)
	{
	    char *save;
	    char str[80];
	    char *p;
	    int paper;
	    int y;

	    y=24+f*8;

	    if (f==0)
		paper=RED;
	    else
		paper=BLACK;

	    GFXPrintPaper(0,y,GREEN,paper,"%4.4x ",t.s.PC);

	    strcpy(str,Z80Disassemble(trace_cpu,&t.s.PC,FALSE));
	    p=strtok_r(str,";",&save);
	    GFXPrintPaper(40,y,WHITE,paper,"%s",str);
	}

	DisplayMemStackBare(trace_mem, 0, 204, "MEM (SP)",
			    t.s.SP - stack_display_size * 2,
			    stack_display_size * 2 + 1,
			    t.s.SP, FALSE);

	DisplayMemStackBare(trace_mem, 100, 204, "MEM (HL)",
			    t.s.HL.w - stack_display_size,
			    stack_display_size * 2 + 1,
			    t.s.HL.w, TRUE);

	switch(regdisp)
	{
	    case 0:
		DisplayMemStackBare(trace_mem, 200, 204, "MEM (DE)",
				    t.s.DE.w - stack_display_size,
				    stack_display_size * 2 + 1,
				    t.s.DE.w, TRUE);
		break;
	    case 1:
		DisplayMemStackBare(trace_mem, 200, 204, "MEM (IX)",
				    t.s.IX.w - stack_display_size,
				    stack_display_size * 2 + 1,
				    t.s.IX.w, TRUE);
		break;
	    case 2:
		DisplayMemStackBare(trace_mem, 200, 204, "MEM (IY)",
				    t.s.IY.w - stack_display_size,
				    stack_display_size * 2 + 1,
				    t.s.IY.w, TRUE);
		break;
	    case 3:
		DisplayMemStackBare(trace_mem, 200, 204, "MEM (BC)",
				    t.s.BC.w - stack_display_size,
				    stack_display_size * 2 + 1,
				    t.s.BC.w, TRUE);
		break;
	}

	GFXPrint(0,112,GREEN,"Current step: %ld",pos+1);
	GFXPrint(0,120,GREEN,"Total steps : %ld",max_pos);

	prev_pos=pos;

	GFXEndFrame(FALSE);

	e=GFXWaitKey(&is_text);

	if (!is_text)
	{
	    switch(e->key.keysym.sym)
	    {
		case SDLK_F1:
		    GUIMessage
			(eMessageBox,"PLAYBACK HELP","%s",
			   "ESC       - Exit                     \n"
			   "Enter     - Step number              \n"
			   "E         - Search for expression    \n"
			   "R         - Change register display  \n"
			   "M         - Memory viewer            \n"
			   "Up        - Prev step                \n"
			   "Down      - Next step                \n"
			   "Page Up   - Back 50 steps            \n"
			   "Page Down - Forward 50 steps         \n"
			   "Left      - Back 1000 steps          \n"
			   "Right     - Forward 1000 steps       ");
		    break;

		case SDLK_ESCAPE:
		    quit=TRUE;
		    break;

		case SDLK_RETURN:
		case SDLK_KP_ENTER:
		    if (EnterLong("Step number?",&pos))
		    {
			pos--;
		    }
		    break;

		case SDLK_UP:
		    pos--;
		    break;

		case SDLK_DOWN:
		    pos++;
		    break;

		case SDLK_PAGEUP:
		    pos-=50;
		    break;

		case SDLK_PAGEDOWN:
		    pos+=50;
		    break;

		case SDLK_LEFT:
		    pos-=1000;
		    break;

		case SDLK_RIGHT:
		    pos+=1000;
		    break;

		default:
		    break;
	    }
	}
	else
	{
	    switch(toupper(GFX_TEXT_ASCII(e)))
	    {
		case '\n':
		    break;

		case 'E':
		    PlaybackSearch(fp, &pos, max_pos);
		    break;

		case 'R':
		    regdisp = (regdisp + 1) % 4;
		    break;

		case 'M':
		    PlaybackViewer(&t.s);
		    break;

		default:
		    break;
	    }
	}

	/* Check position before next loop
	*/
	if (pos<0)
	    pos=0;

	if (pos>=max_pos)
	    pos=max_pos-1;
    }

    fclose(fp);
}


static int DoAddBreakpoint(Z80 *z80)
{
    const char *expr;
    long l;

    expr=GUIInputString("Expression?","");

    if (!expr || !*expr)
    	return -1;

    if (ExprEval(expr,&l,Expand,z80))
    {
	return AddBreak(z80,expr);
    }
    else
    {
	GUIMessage(eMessageBox,"INVALID EXPRESSION","%s",ExprError());
	return -1;
    }
}


static void DoActiveBreakpoint(Z80 *z80)
{
    if (bpoint.no==0)
    {
	GUIMessage(eMessageBox,"NOTICE","No breakpoints to set");
	return;
    }

    GFXClear(BLACK);

    GUIListOption("SELECT ACTIVE BREAKPOINTS",
		  bpoint.no,GUI_LIST_CAST(bpoint.expr),bpoint.active);
}


static void DoRemoveBreakpoint(Z80 *z80)
{
    int sel;

    if (bpoint.no==0)
    {
	GUIMessage(eMessageBox,"NOTICE","No breakpoints to delete");
	return;
    }

    GFXClear(BLACK);

    sel=GUIListSelect("BREAKPOINT TO DELETE",bpoint.no,
		      GUI_LIST_CAST(bpoint.expr));

    while (sel!=-1)
    {
	DeleteBreak(z80,sel);
	sel=GUIListSelect("BREAKPOINT TO DELETE",bpoint.no,
			  GUI_LIST_CAST(bpoint.expr));
    }
}


static void DoClearBreakpoint(Z80 *z80)
{
    if (GUIMessage(eYesNoBox,"BREAKPOINTS","Clear all breakpoints"))
    {
	int f;

	for(f=0;f<bpoint.no;f++)
	    free(bpoint.expr[f]);

	free(bpoint.expr);
	bpoint.expr=NULL;
	bpoint.no=0;

	ClearCallback(z80);
    }
}


static void DoMonitor(Z80 *z80)
{
    const int stack_display_size = 4;
    static int overlay=FALSE;
    int quit=FALSE;
    int running=FALSE;
    int update=TRUE;
    int step=FALSE;
    int trigger=-1;
    int regdisp=0;

    SPECEnableScreen(FALSE);

    while(!quit)
    {
	const char *brkpoint;
	SDL_Event *keyevent;
	SDL_Event *textevent;
	Z80State s;
	int f;

	step=FALSE;

	if (update)
	{
	    if (overlay)
		SPECShowScreen();
	    else
		GFXClear(BLACK);

	    CentrePaper("MONITOR",0,WHITE,BLACK);
	    CentrePaper("Press F1 for help",9,RED,BLACK);

	    Z80GetState(z80,&s);

	    DisplayZ80State(&s,128,WHITE);

	    DisplayMemStack(z80, 0, 192, "MEM (SP)",
	    			s.SP - stack_display_size * 2,
				stack_display_size * 2 + 1,
				s.SP, FALSE);

	    DisplayMemStack(z80, 100, 192, "MEM (HL)",
			    s.HL.w - stack_display_size,
			    stack_display_size * 2 + 1,
			    s.HL.w, TRUE);

	    switch(regdisp)
	    {
	    	case 0:
		    DisplayMemStack(z80, 200, 192, "MEM (DE)",
				    s.DE.w - stack_display_size,
				    stack_display_size * 2 + 1,
				    s.DE.w, TRUE);
		    break;
	    	case 1:
		    DisplayMemStack(z80, 200, 192, "MEM (IX)",
				    s.IX.w - stack_display_size,
				    stack_display_size * 2 + 1,
				    s.IX.w, TRUE);
		    break;
	    	case 2:
		    DisplayMemStack(z80, 200, 192, "MEM (IY)",
				    s.IY.w - stack_display_size,
				    stack_display_size * 2 + 1,
				    s.IY.w, TRUE);
		    break;
	    	case 3:
		    DisplayMemStack(z80, 200, 192, "MEM (BC)",
				    s.BC.w - stack_display_size,
				    stack_display_size * 2 + 1,
				    s.BC.w, TRUE);
		    break;
	    }

	    for(f=0;f<10;f++)
	    {
		char str[80];
		char *save;
		char *p;
		int paper;
		int y;

		y=24+f*8;

		if (f==0)
		    paper=RED;
		else
		    paper=BLACK;

		GFXPrintPaper(0,y,GREEN,paper,"%4.4x ",s.PC);

		strcpy(str,Z80Disassemble(z80,&s.PC,FALSE));
		p=strtok_r(str,";",&save);
		GFXPrintPaper(40,y,WHITE,paper,"%s",str);
	    }

	    GFXEndFrame(FALSE);
	}

	if (running)
	{
	    keyevent = GFXGetKey();
	    textevent = GFXGetTextKey();

	    if (keyevent && keyevent->key.state != SDL_PRESSED)
	    	keyevent = NULL;
	}
	else
	{
	    SDL_Event *e;
	    int is_text;

	    e = GFXWaitKey(&is_text);

	    if (is_text)
	    {
	    	textevent = e;
		keyevent = NULL;
	    }
	    else
	    {
	    	keyevent = e;
		textevent = NULL;
	    }
	}

	if (keyevent)
	{
	    switch(keyevent->key.keysym.sym)
	    {
		case SDLK_F1:
		    GUIMessage
			(eMessageBox,"PLAYBACK HELP","%s",
			   "ESC   - Exit                     \n"
			   "ENTER - Single step processor    \n"
			   "R     - Run till break or stop   \n"
			   "SPACE - Stop running             \n"
			   "M     - Change register display  \n"
			   "5     - Add a new breakpoint     \n"
			   "6     - Set active breakpoints   \n"
			   "7     - Remove a breakpoint      \n"
			   "8     - Clear all breakpoints    ");
		    break;

		case SDLK_RETURN:
		case SDLK_KP_ENTER:
		    step=TRUE;
		    break;

		case SDLK_ESCAPE:
		    quit=TRUE;
		    break;

		default:
		    break;
	    }
	}

	if (textevent)
	{
	    switch(toupper(GFX_TEXT_ASCII(textevent)))
	    {
		case '\n':
		    break;

		case 'R':
		    running=TRUE;
		    break;

		case SDLK_SPACE:
		    running=FALSE;
		    break;

		case 'M':
		    regdisp=(regdisp+1)%4;
		    break;

		case '5':
		    DoAddBreakpoint(z80);
		    break;

		case '6':
		    DoActiveBreakpoint(z80);
		    break;

		case '7':
		    DoRemoveBreakpoint(z80);
		    break;

		case '8':
		    DoClearBreakpoint(z80);
		    break;

		default:
		    break;
	    }
	}

	if (running || step)
	    Z80SingleStep(z80);

	if (running && (brkpoint=Break()))
	{
	    GUIMessage(eMessageBox,"BREAKPOINT","%s",brkpoint);
	    running=FALSE;
	    update=TRUE;

	    if (trigger!=-1)
	    {
	    	DeleteBreak(z80,trigger);
		trigger=-1;
	    }
	}
    }

    if (trigger!=-1)
    {
	DeleteBreak(z80,trigger);
    }

    SPECEnableScreen(TRUE);
}


static int SortNames(const void *a, const void *b)
{
    const char *sa;
    const char *sb;

    sa = *(const char **)a;
    sb = *(const char **)b;

    return strcmp(sa, sb);
}


static void DoDisplayLabels(void)
{
    const Z80Label *labels = SPECGetLabel();
    int no = 0;
    char **list;

    for(no = 0; labels[no].label; no++);

    list = Malloc(sizeof *list * no);

    for(int f = 0; f < no; f++)
    {
    	list[f] = Malloc(80);

	sprintf(list[f], "%-30.30s %4.4x",
				labels[f].label,
				(unsigned int)labels[f].address);
    }

    qsort(list, no, sizeof *list, SortNames);

    GUIDisplayList("LABELS", no, GUI_LIST_CAST(list));

    for(int f = 0; f < no; f++)
    {
	free(list[f]);
    }

    free(list);
}


static void DoSaveBreakpoints(void)
{
    if (bpoint.no == 0)
    {
	GUIMessage(eMessageBox,"ERROR","No breakpoints to save");
	return;
    }

    if (GUIFileSelect("SELECT BREAKPOINTS TO SAVE", FALSE, bpoint_file,
		      bpoint_file, bpoint_ext))
    {
    	void *fp;
	int f;

	fp = FILEOpen(bpoint_file, TRUE, bpoint_magic);

	if (!fp)
	{
	    return;
	}

	FILEWriteNumber(fp, bpoint.no);

	for(f = 0; f < bpoint.no; f++)
	{
	    FILEWriteNumber(fp, bpoint.active[f]);
	    FILEWriteString(fp, bpoint.expr[f]);
	}

	FILEClose(fp);
    }
}


static void DoLoadBreakpoints(Z80 *z80)
{
    if (GUIFileSelect("SELECT BREAKPOINTS TO LOAD", FALSE, bpoint_file,
		      bpoint_file, bpoint_ext))
    {
	void *fp;
	int start = 0;
	long no;
	int f;

	fp = FILEOpen(bpoint_file, FALSE, bpoint_magic);

	if (!fp)
	{
	    return;
	}

	if (bpoint.no)
	{
	    if (GUIMessage(eYesNoBox, "BREAKPOINTS", "Add to breakpoints?"))
	    {
		start = bpoint.no;
	    }
	    else
	    {
		for (f = 0; f < bpoint.no; f++)
		{
		    free(bpoint.expr[f]);
		}

		free(bpoint.expr);
		free(bpoint.active);

		bpoint.expr = NULL;
		bpoint.active = NULL;
		bpoint.no = 0;
	    }
	}

	no = FILEReadNumber(fp);

	bpoint.no += no;
	bpoint.expr = Realloc(bpoint.expr, bpoint.no * sizeof *bpoint.expr);
	bpoint.active = Realloc(bpoint.active, bpoint.no *
						    sizeof *bpoint.active);

	for(f = 0; f < no; f++)
	{
	    bpoint.active[start + f] = FILEReadNumber(fp);
	    bpoint.expr[start + f] = FILEReadString(fp);
	}

	FILEClose(fp);
	SetCallback(z80);
    }
}


static void DoLoadZ80Snapshot(Z80 *z80)
{
    static char path[MAX_PATH_BUFF] = "";

    if (GUIFileSelect("SELECT Z80 TO LOAD", TRUE,
			  path[0] ? path : SConfig(CONF_SNAPDIR),
			  path, "z80"))
    {
	SPECLoadZ80(z80, path);
    }
}


static Z80Byte TraceReadMemory(Z80 *cpu, Z80Word address)
{
    return trace_mem[address];
}

static Z80Byte TraceDummyRead(Z80 *cpu, Z80Word address)
{
    return 0;
}

static void TraceDummyWrite(Z80 *cpu, Z80Word address, Z80Byte value)
{
}

static void TraceExit(const char *p)
{
    Exit("%s\n", p);
}


/* ---------------------------------------- EXPORTED INTERFACES
*/
int MemoryMenu(Z80 *z80)
{
    SDL_Event *e;
    int is_text;
    int done=FALSE;
    int quit=FALSE;
    Z80State s;

    if (!trace_cpu)
    {
    	trace_cpu = Z80Init(TraceReadMemory,
			    TraceDummyWrite,
			    TraceDummyRead,
			    TraceDummyWrite,
			    TraceReadMemory,
			    TraceExit);

	for(int f = 0; f < RAMSTART; f++)
	{
	    trace_mem[f] = Z80ReadMemoryByte(z80, f);
	}
    }

    Z80GetState(z80,&s);

    GFXSetTextInput(TRUE);

    while(!done)
    {
	DisplayMenu();
	DisplayZ80State(&s,GFX_HEIGHT-70,RED);
	GFXEndFrame(FALSE);

	e=GFXWaitKey(&is_text);

	if (!is_text)
	{
	    switch(e->key.keysym.sym)
	    {
		case SDLK_ESCAPE:
		    done=TRUE;
		    break;

		default:
		    break;
	    }
	}
	else
	{
	    switch(toupper(GFX_TEXT_ASCII(e)))
	    {
		case '1':
		    DoDisassem(z80,&s);
		    break;

		case '2':
		    DoDisassemFile(z80,&s);
		    break;

		case '3':
		    if (!trace)
			EnableTrace(z80,&s);
		    else
			DisableTrace(z80);
		    break;

		case '4':
		    DisableTrace(z80);
		    PlaybackTrace(z80);
		    break;

		case '5':
		    DoAddBreakpoint(z80);
		    break;

		case '6':
		    DoActiveBreakpoint(z80);
		    break;

		case '7':
		    DoRemoveBreakpoint(z80);
		    break;

		case '8':
		    DoClearBreakpoint(z80);
		    break;

		case '9':
		    DoMonitor(z80);
		    break;

		case 'R':
		    if (GUIMessage(eYesNoBox,"RESET","Sure?"))
		    {
			Z80Reset(z80);
			SPECReset(z80);
		    }
		    break;

		case 'X':
		    done=TRUE;
		    quit=TRUE;
		    break;

		case 'L':
		    DoDisplayLabels();
		    break;

		case 'B':
		    DoSaveBreakpoints();
		    break;

		case 'O':
		    DoLoadBreakpoints(z80);
		    break;

		case 'Z':
		    DoLoadZ80Snapshot(z80);
		    break;

		case 'D':
		    if (trace)
		    {
		    	fclose(trace);
			trace = NULL;
		    }

		    remove(SConfig(CONF_TRACEFILE));
		    break;

		default:
		    break;
	    }
	}
    }

    GFXSetTextInput(FALSE);

    return quit;
}


const char *Break(void)
{
    const char *ret;

    ret=raised;
    raised=NULL;

    return ret;
}
