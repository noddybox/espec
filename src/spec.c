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

    Provides the emulation for the Spectrum

*/
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "spec.h"
#include "snap.h"
#include "gfx.h"
#include "gui.h"
#include "config.h"
#include "exit.h"
#include "tape.h"
#include "audio.h"
#include "joystick.h"
#include "mouse.h"
#include "file.h"
#include "util.h"

#define HIBYTE(w)	((w)>>8)
#define LOBYTE(w)	((w)&0xff)

#define SETBIT(v,b)	(v)|=(1<<(b))
#define CLRBIT(v,b)	(v)&=~(1<<(b))

#define YESNO(x)	((x) ? 'Y':'N')

/* ---------------------------------------- STATICS
*/
static const int	ROMLEN=0x4000;
static const int	ROM_SAVE=0x4c6;
static const int	ROM_LOAD=0x562;

static int selected_in_tape_counter = 0;
static int selected_out_tape_counter = 0;

#define LOAD_PATCH	0xf0
#define SAVE_PATCH	0xf1

/* The SPEC screen
*/
#define			SCR_W	256
#define			SCR_H	192
#define			TXT_W	32
#define			TXT_H	24
#define			SCRDATA	0x4000
#define			ATTR	0x5800

#define			ATTR_AT(x,y)	mem[ATTR+(x)+((y)/8)*32]

static const int	OFF_X=(GFX_WIDTH-SCR_W)/2;
static const int	OFF_Y=(GFX_HEIGHT-SCR_H)/2;

static Z80Byte		mem[0x10000];

/* Number of cycles per scan lines and scan line control
*/
#define SCAN_CYCLES	224
#define FRAME_CYCLES	69888

static int		scanline=0;
static int		enable_screen=TRUE;


/* GFX vars
*/
#define			FLASH	16	/* Frames per flash */

static int		flash=0;
static int		flashctr=0;

static int		border=0;

#define			TOPL	64	/* Scanlines before 'first' line */
#define			SCRL	SCR_H	/* Scanlines making up screen data */
#define			BOTL	56	/* Scanlines after 'last' line */

#define			TOTL	(TOPL+SCRL+BOTL)

#define 		NVAL	235	/* Normal RGB intensity */
#define 		BVAL	255	/* Bright RGB intensity */

static Z80Byte		*line[SCRL];	/* Accelerators to screen data */

static struct
{
    Uint32	col;
    int		r,g,b;
} coltable[16]=
{
    {0,     0x00,0x00,0x00},        /* BLACK */
    {0,     0x00,0x00,NVAL},        /* BLUE */
    {0,     NVAL,0x00,0x00},        /* RED */
    {0,     NVAL,0x00,NVAL},        /* MAGENTA */
    {0,     0x00,NVAL,0x00},        /* GREEN */
    {0,     0x00,NVAL,NVAL},        /* CYAN */
    {0,     NVAL,NVAL,0x00},        /* YELLOW */
    {0,     NVAL,NVAL,NVAL},        /* WHITE */

    {0,     0x00,0x00,0x00},        /* BLACK */
    {0,     0x00,0x00,BVAL},        /* BLUE */
    {0,     BVAL,0x00,0x00},        /* RED */
    {0,     BVAL,0x00,BVAL},        /* MAGENTA */
    {0,     0x00,BVAL,0x00},        /* GREEN */
    {0,     0x00,BVAL,BVAL},        /* CYAN */
    {0,     BVAL,BVAL,0x00},        /* YELLOW */
    {0,     BVAL,BVAL,BVAL},        /* WHITE */

};


/* Joysticks
*/
static Z80Byte		kempston = 0x00;
static Z80Byte		fuller = 0xff;

typedef struct
{
    Z80Byte	active;
    Z80Byte	row;
    Z80Byte	bit;
} Joykey;

static Joykey		joystick[JOY_NumButtons] = {{0}};

static int		defining_joykeys = FALSE;
static char 		joykey_file[MAX_PATH_BUFF];
static const char	*joyfile_ext = "joy48";
static const char	*joyfile_magic = "!JOY48";
static JoystickButton	last_joystick;


/* Mouse
*/
static struct
{
    int		move_x;
    int		move_y;
    Z80Byte	buttons;
} amx_mouse;

static struct
{
    Z80Byte	x;
    Z80Byte	y;
    Z80Byte	buttons;
} kempston_mouse;


/* ZX Printer
*/
static struct
{
    int			x;
    int			y;
    unsigned char	*bitmap;
    int			power;
    int			start_line;
} printer;

static const int	PRINTER_START_X = -2;
static const int	PRINTER_WIDTH = SCR_W;
static const int	PRINTER_PITCH = PRINTER_WIDTH / 8;

/* The keyboard
*/
static Z80Byte		matrix[8];

typedef struct
{
    SDL_Keycode	key;
    const char	*display;
    int		m1,b1,m2,b2;
} MatrixMap;

#define KY1(m,b)		m,1<<b,-1,-1
#define KY2(m1,b1,m2,b2)	m1,1<<b1,m2,1<<b2

static const MatrixMap keymap[]=
{
    {SDLK_1,		"1",		KY1(3,0)},
    {SDLK_2,		"2",		KY1(3,1)},
    {SDLK_3,		"3",		KY1(3,2)},
    {SDLK_4,		"4",		KY1(3,3)},
    {SDLK_5,		"5",		KY1(3,4)},
    {SDLK_6,		"6",		KY1(4,4)},
    {SDLK_7,		"7",		KY1(4,3)},
    {SDLK_8,		"8",		KY1(4,2)},
    {SDLK_9,		"9",		KY1(4,1)},
    {SDLK_0,		"0",		KY1(4,0)},

    {SDLK_a,		"A",		KY1(1,0)},
    {SDLK_b,		"B",		KY1(7,4)},
    {SDLK_c,		"C",		KY1(0,3)},
    {SDLK_d,		"D",		KY1(1,2)},
    {SDLK_e,		"E",		KY1(2,2)},
    {SDLK_f,		"F",		KY1(1,3)},
    {SDLK_g,		"G",		KY1(1,4)},
    {SDLK_h,		"H",		KY1(6,4)},
    {SDLK_i,		"I",		KY1(5,2)},
    {SDLK_j,		"J",		KY1(6,3)},
    {SDLK_k,		"K",		KY1(6,2)},
    {SDLK_l,		"L",		KY1(6,1)},
    {SDLK_m,		"M",		KY1(7,2)},
    {SDLK_n,		"N",		KY1(7,3)},
    {SDLK_o,		"O",		KY1(5,1)},
    {SDLK_p,		"P",		KY1(5,0)},
    {SDLK_q,		"Q",		KY1(2,0)},
    {SDLK_r,		"R",		KY1(2,3)},
    {SDLK_s,		"S",		KY1(1,1)},
    {SDLK_t,		"T",		KY1(2,4)},
    {SDLK_u,		"U",		KY1(5,3)},
    {SDLK_v,		"V",		KY1(0,4)},
    {SDLK_w,		"W",		KY1(2,1)},
    {SDLK_x,		"X",		KY1(0,2)},
    {SDLK_y,		"Y",		KY1(5,4)},
    {SDLK_z,		"Z",		KY1(0,1)},

    {SDLK_RETURN,	"Enter",	KY1(6,0)},
    {SDLK_SPACE,	"Space",	KY1(7,0)},

    {SDLK_BACKSPACE,	NULL,		KY2(0,0,4,0)},
    {SDLK_DELETE,	NULL,		KY2(0,0,4,0)},
    {SDLK_UP,		NULL,		KY2(0,0,4,3)},
    {SDLK_DOWN,		NULL,		KY2(0,0,4,4)},
    {SDLK_LEFT,		NULL,		KY2(0,0,3,4)},
    {SDLK_RIGHT,	NULL,		KY2(0,0,4,2)},

    {SDLK_LSHIFT,	"Caps Shift",	KY1(0,0)},
    {SDLK_RSHIFT,	"Symbol Shift",	KY1(7,1)},
    {SDLK_LCTRL,	"Caps Shift",	KY1(0,0)},
    {SDLK_RCTRL,	"Symbol Shift",	KY1(7,1)},
    {SDLK_LALT,		"Caps Shift",	KY1(0,0)},
    {SDLK_RALT,		"Symbol Shift",	KY1(7,1)},

    {SDLK_UNKNOWN,	NULL,	0,0,0,0},
};

/* Timers
*/
#define SCANLINE_TIMER	eZ80_Timer_1
#define AUDIO_TIMER	eZ80_Timer_2
#define PRINTER_TIMER	eZ80_Timer_3

/* Sound emulation
*/
#define AUDIO_FRAMES	2
#define AUDIO_SCALE	6		/* This is used as a shift value */
#define AUDIO_CYCLES	(AUDIO_FRAMES * FRAME_CYCLES)

static size_t		audio_sample_sz;

typedef struct SoundRecord
{
    Z80Val		cycle;
    Sint8		level;
    struct SoundRecord	*next;
} SoundRecord;

static struct
{
    SoundRecord		*head;
    SoundRecord		*tail;
    Sint8		last_level;
} sound;

/* ---------------------------------------- DEBUG FUNCTIONS
*/
#if 0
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


static void DumpZ80(Z80 *z80)
{
    Z80State s;

    Z80GetState(z80,&s);

    printf("---------------------------------\n");
    printf("PC=%4.4x  A=%2.2x     F=%s\n",s.PC,s.AF>>8,FlagString(s.AF&0xff));
    printf("BC=%4.4x  DE=%4.4x  HL=%4.4x\n",s.BC,s.DE,s.HL);
    printf("IX=%4.4x  IY=%4.4x  SP=%4.4x\n",s.IX,s.IY,s.SP);
    printf("I=%2.2x     IM=%2.2x    R=%2.2x\n",s.I,s.IM,s.R);
    printf("IFF1=%2.2x  IFF2=%2.2x\n",s.IFF1,s.IFF2);
    printf("%s\n",Z80Disassemble(z80,&s.PC));
}
#endif


/* ---------------------------------------- PRIVATE FUNCTIONS
*/
static void ClearKeys(void)
{
    int f;

    for(f = 0; f < 8; f++)
    {
        matrix[f] = 0xff;
    }
}

static void AddSoundRecord(Z80Val cycle, Sint8 level)
{
    SoundRecord *new = Malloc(sizeof *new);

    new->cycle = cycle;
    new->level = level;
    new->next = NULL;

    if (sound.tail)
    {
    	sound.tail->next = new;
	sound.tail = new;
    }
    else
    {
    	sound.head = new;
    	sound.tail = new;
    }
}

static void ClearSoundRecord(void)
{
    while(sound.head)
    {
    	SoundRecord *next = sound.head->next;
	free(sound.head);
	sound.head = next;
    }

    sound.tail = NULL;
}


static void DrawScanlineAt(int y, int sline)
{
    int aline;
    int f,r;
    int ink,paper,t;
    Z80Byte *scr;
    Z80Byte b;
    Z80Byte att;

    aline=sline-TOPL;

    GFXHLine(0,GFX_WIDTH-1,y,coltable[border].col);

    if (aline>=0 && aline<SCRL)
    {
	scr=line[aline];

	for(f=0;f<TXT_W;f++)
	{
	    att=ATTR_AT(f,aline);

	    ink=(att&0x07);
	    paper=(att&0x38)>>3;

	    if (att&0x40)
	    {
		ink+=8;
		paper+=8;
	    }

	    if ((att&0x80)&&(flash))
	    {
		t=ink;
		ink=paper;
		paper=t;
	    }

	    for(r=0,b=*scr++;r<8;r++)
		if (b&(1<<(7-r)))
		    GFXPlot(f*8+r+OFF_X,y,coltable[ink].col);
		else
		    GFXPlot(f*8+r+OFF_X,y,coltable[paper].col);
	}
    }
}

#define DrawScanline(y)	DrawScanlineAt(y,scanline)

static void RomPatch(void)
{
    static const Z80Byte save[]=
    {
    	0xed, SAVE_PATCH,	/* ED illegal op	*/
	0xc9,			/* RET 			*/
	0xff			/* End of patch		*/
    };

    static const Z80Byte load[]=
    {
	0x08,			/* EX AF,AF'		*/
    	0xed, LOAD_PATCH,	/* ED illegal op	*/
	0xc9,			/* RET 			*/
	0xff			/* End of patch		*/
    };

    int f;

    for(f=0;save[f]!=0xff;f++)
    	mem[ROM_SAVE+f]=save[f];

    for(f=0;load[f]!=0xff;f++)
    	mem[ROM_LOAD+f]=load[f];
}


Z80Byte SPECPeek(Z80 *cpu, Z80Word addr)
{
    return mem[addr];
}


Z80Byte SnapPeek(Z80Word addr)
{
    return mem[addr];
}


void SPECPoke(Z80 *cpu, Z80Word addr, Z80Byte val)
{
    if (addr>=ROMLEN)
      mem[addr]=val;
}


void SnapPoke(Z80Word addr, Z80Byte val)
{
    if (addr>=ROMLEN)
      mem[addr]=val;
}


static void SaveJoystick(const char *path)
{
    void *fp;
    int f;

    fp = FILEOpen(path, TRUE, joyfile_magic);

    if (!fp)
    {
    	return;
    }

    FILEWriteNumber(fp, JOY_NumButtons);

    for(f = 0; f < JOY_NumButtons; f++)
    {
	FILEWriteNumber(fp, joystick[f].active);
	FILEWriteNumber(fp, joystick[f].row);
	FILEWriteNumber(fp, joystick[f].bit);
    }

    FILEClose(fp);
}


static void LoadJoystick(const char *path)
{
    void *fp;
    long no;
    int f;

    fp = FILEOpen(path, FALSE, joyfile_magic);

    if (!fp)
    {
    	return;
    }

    no = FILEReadNumber(fp);

    if (no > JOY_NumButtons)
    {
    	GUIMessage(eMessageBox, "WARNING", "More buttons defined in file\n"
						"than expected");

	no = JOY_NumButtons;
    }

    for(f = 0; f < no; f++)
    {
	joystick[f].active = FILEReadNumber(fp);
	joystick[f].row = FILEReadNumber(fp);
	joystick[f].bit = FILEReadNumber(fp);
    }

    FILEClose(fp);
}


static int EDCallback(Z80 *z80, Z80Val data)
{
    Z80State state;

    switch((Z80Byte)data)
    {
    	case SAVE_PATCH:
	    Z80GetState(z80,&state);

	    if (!TAPEFile(TAP_OUT) && !selected_out_tape_counter)
            {
                /* Clear the keys as otherwise the ENTER up is consumed
                   by the GUI and the Spectrum thinks the ENTER key is being
                   held down.
                */
                ClearKeys();
                TAPESelectOutput();
                selected_out_tape_counter = 200;
            }

	    if (!TAPEFile(TAP_OUT))
	    {
		state.AF|=eZ80_Carry;
	    }
	    else
	    {
	    	if (TAPSave(TAPEFile(TAP_OUT),
			    HIBYTE(state.AF),
			    &state.IX,
			    &state.DE,
			    SnapPeek))
		{
		    state.AF|=eZ80_Carry;
		}
		else
		{
		    state.AF&=~eZ80_Carry;
		}
	    }

	    Z80SetState(z80,&state);

	    break;

    	case LOAD_PATCH:
	    Z80GetState(z80,&state);

	    if (!TAPEFile(TAP_IN) && !selected_in_tape_counter)
            {
                /* Clear the keys as otherwise the ENTER up is consumed
                   by the GUI and the Spectrum thinks the ENTER key is being
                   held down.
                */
                ClearKeys();
                TAPESelectInput();
                selected_in_tape_counter = 200;
            }

	    if (!TAPEFile(TAP_IN))
	    {
		state.AF|=eZ80_Carry;
	    }
	    else
	    {
	    	if (TAPLoad(TAPEFile(TAP_IN),
			    HIBYTE(state.AF),
			    &state.IX,
			    &state.DE,
			    SnapPoke))
		{
		    state.AF|=eZ80_Carry;
		    state.BC=0xb001;
		}
		else
		{
		    state.AF&=~eZ80_Carry;
		    state.BC=0xff01;
		}
	    }

	    Z80SetState(z80,&state);

	    break;

	default:
	    break;
    }

    return TRUE;
}


static void CheckSound(Z80 *z80)
{
    if (Z80GetTimer(z80, AUDIO_TIMER) > AUDIO_CYCLES)
    {
	static Sint8 *sample;
	SoundRecord *current = sound.head;
	int offset = 0;

	sample = Malloc(audio_sample_sz);

	memset(sample, 0, audio_sample_sz);

	if (current)
	{
	    int f;
	    int first_offset = current->cycle >> AUDIO_SCALE;

	    for(f = 0; f < first_offset; f++)
	    {
		sample[f] = sound.last_level;
	    }

	    while(current)
	    {
		int next_offset;

		if (current->next)
		{
		    next_offset = current->cycle >> AUDIO_SCALE;
		}
		else
		{
		    next_offset = audio_sample_sz;
		}

		for(f = offset; f < next_offset; f++)
		{
		    sample[f] = current->level;
		}

		offset = next_offset;
		sound.last_level = current->level;
		current = current->next;
	    }
	}

	AUDIOQueue(sample, audio_sample_sz);

	ClearSoundRecord();

	Z80SetTimer(z80, AUDIO_TIMER, 0);
	free(sample);
    }
}


static void CheckScanlines(Z80 *z80)
{
    Z80Val val;

    val = Z80GetTimer(z80, SCANLINE_TIMER);

    if (val > SCAN_CYCLES)
    {
	int y;

	Z80SetTimer(z80, SCANLINE_TIMER, val - SCAN_CYCLES);

	/* Increment scan line and check for frame flyback
	*/
	scanline++;

	if (scanline==TOTL)
	{
	    scanline=0;

	    flashctr++;

	    if (flashctr==FLASH)
	    {
	    	flash^=1;
		flashctr=0;
	    }

	    Z80Interrupt(z80,0xff);

	    if (enable_screen)
	    {
		GFXEndFrame(TRUE);
		GFXStartFrame();
	    }

            if (selected_in_tape_counter > 0)
            {
                selected_in_tape_counter--;
            }

            if (selected_out_tape_counter > 0)
            {
                selected_out_tape_counter--;
            }
	}

	/* Draw scanline
	*/
	y=scanline-TOPL+OFF_Y;

	if (y>=0 && y<GFX_HEIGHT && enable_screen)
	    DrawScanline(y);
    }
}


static void PrinterOutput(int burn)
{
    if (printer.x >= 0 && printer.x < PRINTER_WIDTH)
    {
	if (burn)
	{
	    unsigned char *ptr = printer.bitmap +
				 printer.y * PRINTER_PITCH + 
				 printer.x / 8;
	    int bit = 0x80 >> (printer.x % 8);

	    *ptr |= bit;
	}
    }
}

static void AdvancePrinter(void)
{
    printer.x++;

    if (printer.x > 0 && printer.x < PRINTER_WIDTH)
    {
    	printer.start_line = FALSE;
    }
    else if (printer.x == PRINTER_WIDTH)
    {
	printer.start_line = TRUE;
	printer.x = PRINTER_START_X;
	printer.y++;
	printer.bitmap = Realloc(printer.bitmap,
				 (printer.y + 1) * PRINTER_PITCH);
	memset(printer.bitmap + printer.y * PRINTER_PITCH,
		    0, PRINTER_PITCH);
    }
}


static int CheckTimers(Z80 *z80, Z80Val val)
{
    CheckSound(z80);
    CheckScanlines(z80);
    return TRUE;
}


static const char *JoystickMapping(JoystickButton button)
{
    const Joykey *joy = joystick + button;

    if (joy->active)
    {
	int f;

	for(f = 0; keymap[f].key != SDLK_UNKNOWN; f++)
	{
	    if (keymap[f].m1 == joy->row && keymap[f].b1 == joy->bit &&
	    	keymap[f].display)
	    {
	    	return keymap[f].display;
	    }
	}

	return "Unknown!";
    }

    return "No mapping";
}

static void HandleJoystick(JoystickButton button, int pressed)
{
    if (defining_joykeys)
    {
    	if (pressed)
	{
	    last_joystick = button;
	}
    }
    else
    {
	switch (button)
	{
	    case JOY_Right:
		if (pressed)
		{
		    SETBIT(kempston, 0);
		    CLRBIT(fuller, 3);
		}
		else
		{
		    CLRBIT(kempston, 0);
		    SETBIT(fuller, 3);
		}
		break;

	    case JOY_Left:
		if (pressed)
		{
		    SETBIT(kempston, 1);
		    CLRBIT(fuller, 2);
		}
		else
		{
		    CLRBIT(kempston, 1);
		    SETBIT(fuller, 2);
		}
		break;

	    case JOY_Up:
		if (pressed)
		{
		    SETBIT(kempston, 3);
		    CLRBIT(fuller, 0);
		}
		else
		{
		    CLRBIT(kempston, 3);
		    SETBIT(fuller, 0);
		}
		break;

	    case JOY_Down:
		if (pressed)
		{
		    SETBIT(kempston, 2);
		    CLRBIT(fuller, 1);
		}
		else
		{
		    CLRBIT(kempston, 2);
		    SETBIT(fuller, 1);
		}
		break;

	    case JOY_Button_A:
	    case JOY_Button_B:
	    case JOY_Button_X:
	    case JOY_Button_Y:
	    case JOY_Right_Shoulder:
	    case JOY_Left_Shoulder:
		if (pressed)
		{
		    SETBIT(kempston, 4);
		    CLRBIT(fuller, 7);
		}
		else
		{
		    CLRBIT(kempston, 4);
		    SETBIT(fuller, 7);
		}
		break;

	    default:
	    	break;
	}

	Joykey *joy = joystick + button;

	if (joy->active)
	{
	    if (pressed)
	    {
		matrix[joy->row] &= ~joy->bit;
	    }
	    else
	    {
		matrix[joy->row] |= joy->bit;
	    }
	}
    }
}


static void HandleMouseButton(MouseButton button, int pressed)
{
    if (IConfig(CONF_AMX_MOUSE))
    {
	int bit = 0;

	switch(button)
	{
	    case MOUSE_Left:
		bit = 7;
		break;
	    case MOUSE_Middle:
	    	bit = 6;
		break;
	    case MOUSE_Right:
	    	bit = 5;
		break;
	}

	if (pressed)
	{
	    CLRBIT(amx_mouse.buttons, bit);
	}
	else
	{
	    SETBIT(amx_mouse.buttons, bit);
	}
    }

    if (IConfig(CONF_KEMPSTON_MOUSE))
    {
	int bit = 0;

	switch(button)
	{
	    case MOUSE_Left:
		bit = 1;
		break;
	    case MOUSE_Middle:
	    	bit = 2;
		break;
	    case MOUSE_Right:
	    	bit = 0;
		break;
	}

	if (pressed)
	{
	    CLRBIT(kempston_mouse.buttons, bit);
	}
	else
	{
	    SETBIT(kempston_mouse.buttons, bit);
	}
    }
}


static void HandleMouseMove(int x, int y, int dx, int dy)
{
    if (IConfig(CONF_KEMPSTON_MOUSE))
    {
	kempston_mouse.x += (Z80Byte)dx;
	kempston_mouse.y -= (Z80Byte)dy;
    }
}


/* ---------------------------------------- EXPORTED INTERFACES
*/
void SPECInit(Z80 *z80)
{
    FILE *fp;

    if (!(fp=fopen(SConfig(CONF_ROMFILE),"rb")))
    {
	GUIMessage(eMessageBox,
		   "ERROR",
		   "Failed to open Spectrum ROM\n%s",
		   SConfig(CONF_ROMFILE));
	Exit("");
    }

    if (fread(mem,1,ROMLEN,fp)!=ROMLEN)
    {
    	fclose(fp);
	GUIMessage(eMessageBox,
		   "ERROR",
		   "ROM file must be %d bytes long",
		   ROMLEN);
	Exit("");
    }

    /* Patch the ROM
    */
    RomPatch();
    Z80LodgeCallback(z80,eZ80_EDHook,EDCallback);
    Z80LodgeCallback(z80,eZ80_Instruction,CheckTimers);

    JOYRegister(HandleJoystick);
    MOUSERegister(HandleMouseButton, HandleMouseMove);

    printer.bitmap = Malloc(PRINTER_PITCH);
    memset(printer.bitmap, 0, PRINTER_PITCH);

    amx_mouse.buttons = 0xe0;
    kempston_mouse.buttons = 0xff;

    SPECReset(z80);
}


void SPECKeyEvent(SDL_Event *e)
{
    const MatrixMap *m;

    if (e->key.repeat)
    {
        return;
    }

    m=keymap;

    while(m->key!=SDLK_UNKNOWN)
    {
    	if (e->key.keysym.sym==m->key)
	{
	    if (e->key.state==SDL_PRESSED)
	    {
	    	matrix[m->m1]&=~m->b1;

		if (m->m2!=-1)
		    matrix[m->m2]&=~m->b2;
	    }
	    else
	    {
	    	matrix[m->m1]|=m->b1;

		if (m->m2!=-1)
		    matrix[m->m2]|=m->b2;
	    }
	}

	m++;
    }
}


Z80Byte SPECReadPort(Z80 *z80, Z80Word port)
{
    Z80Byte lo = port&0xff;
    Z80Byte hi = port>>8;
    Z80Byte value = 0xff;

    /* Kempston joystick
    */
    if (lo == 0x1f && IConfig(CONF_KEMPSTON_JOYSTICK))
    {
	value = kempston;
    }

    /* Fuller joystick
    */
    if (lo == 0x7f && IConfig(CONF_FULLER_JOYSTICK))
    {
	value = fuller;
    }

    /* Kempston Mouse
    */
    if (lo == 0xdf && IConfig(CONF_KEMPSTON_MOUSE))
    {
	switch(hi)
	{
	    case 0xfa:
		value = kempston_mouse.buttons;
	    	break;

	    case 0xfb:
		value = kempston_mouse.x;
	    	break;

	    case 0xff:
		value = kempston_mouse.y;
	    	break;

	    default:
	    	break;
	}
    }

    /* AMX Mouse
    */
    if (IConfig(CONF_AMX_MOUSE))
    {
	switch(lo)
	{
	    case 0x1f:
	    	break;

	    case 0x3f:
	    	break;

	    case 0x5f:
	    	break;

	    case 0x7f:
	    	break;

	    case 0xdf:
		value = amx_mouse.buttons;
	    	break;

	    default:
	    	break;
	}
    }

    /* ZX Printer
    */
    if (!(lo & 0x04) && IConfig(CONF_ZX_PRINTER))
    {
	value = 0x3e;

	if (printer.power)
	{
	    value |= 0x01;

	    if (printer.start_line)
	    {
		value |= 0x80;
	    }

	    AdvancePrinter();
	}
    }

    /* ULA
    */
    if (!(lo & 0x01))
    {
	/* Key matrix
	*/
	value=0xff;

	for(int f=0; f<8; f++)
	{
	    if (!(hi&(1<<f)))
	    {
		value&=matrix[f];
	    }
	}

	value|=0xa0;

	/* TODO: Emulation of contention? */
    }

    return value;
}


void SPECWritePort(Z80 *z80, Z80Word port, Z80Byte val)
{
    Z80Byte lo=port&0xff;

    if (!(lo & 0x01))					/* ULA */
    {
	border=val&0x07;
	AddSoundRecord(Z80GetTimer(z80, AUDIO_TIMER),
			val & 0x10 ? IConfig(CONF_VOLUME) : 0);
    }

    if (!(lo & 0x04) && IConfig(CONF_ZX_PRINTER))	/* ZX Printer */
    {
	int last_power = printer.power;

	printer.power = !(val & 0x04);

	if (printer.power)
	{
	    if (!last_power)
	    {
		printer.x = PRINTER_START_X;
		printer.start_line = TRUE;
	    }
	    else
	    {
		PrinterOutput(val & 0x80);
	    }
	}
    }
}


const Z80Label *SPECGetLabel(void)
{
    static const Z80Label label[]=
    	{
	    {0x04c6,	"SAVE"},
	    {0x0562,	"LOAD"},
	    {0x5c00,	"KSTATE"},
	    {0x5c01,	"KSTATE+1"},
	    {0x5c02,	"KSTATE+2"},
	    {0x5c03,	"KSTATE+3"},
	    {0x5c04,	"KSTATE+4"},
	    {0x5c05,	"KSTATE+5"},
	    {0x5c06,	"KSTATE+6"},
	    {0x5c07,	"KSTATE+7"},
	    {0x5c08,	"LAST_K"},
	    {0x5c09,	"REPDEL"},
	    {0x5c0a,	"REPPER"},
	    {0x5c0b,	"DEFADD"},
	    {0x5c0c,	"DEFADD+1"},
	    {0x5c0d,	"K_DATA"},
	    {0x5c0e,	"TVDATA"},
	    {0x5c0f,	"TVDATA+1"},
	    {0x5c10,	"STRMS"},
	    {0x5c11,	"STRMS+1"},
	    {0x5c12,	"STRMS+2"},
	    {0x5c13,	"STRMS+3"},
	    {0x5c14,	"STRMS+4"},
	    {0x5c15,	"STRMS+5"},
	    {0x5c16,	"STRMS+6"},
	    {0x5c17,	"STRMS+7"},
	    {0x5c18,	"STRMS+8"},
	    {0x5c19,	"STRMS+9"},
	    {0x5c1a,	"STRMS+10"},
	    {0x5c1b,	"STRMS+11"},
	    {0x5c1c,	"STRMS+12"},
	    {0x5c1d,	"STRMS+13"},
	    {0x5c1e,	"STRMS+14"},
	    {0x5c1f,	"STRMS+15"},
	    {0x5c20,	"STRMS+16"},
	    {0x5c21,	"STRMS+17"},
	    {0x5c22,	"STRMS+18"},
	    {0x5c23,	"STRMS+19"},
	    {0x5c24,	"STRMS+20"},
	    {0x5c25,	"STRMS+21"},
	    {0x5c26,	"STRMS+22"},
	    {0x5c27,	"STRMS+23"},
	    {0x5c28,	"STRMS+24"},
	    {0x5c29,	"STRMS+25"},
	    {0x5c2a,	"STRMS+26"},
	    {0x5c2b,	"STRMS+27"},
	    {0x5c2c,	"STRMS+28"},
	    {0x5c2d,	"STRMS+29"},
	    {0x5c2e,	"STRMS+30"},
	    {0x5c2f,	"STRMS+31"},
	    {0x5c30,	"STRMS+32"},
	    {0x5c31,	"STRMS+33"},
	    {0x5c32,	"STRMS+34"},
	    {0x5c33,	"STRMS+35"},
	    {0x5c34,	"STRMS+36"},
	    {0x5c35,	"STRMS+37"},
	    {0x5c36,	"CHARS"},
	    {0x5c37,	"CHARS+1"},
	    {0x5c38,	"RASP"},
	    {0x5c39,	"PIP"},
	    {0x5c3a,	"ERR_NR"},
	    {0x5c3b,	"FLAGS"},
	    {0x5c3c,	"TV_FLAG"},
	    {0x5c3d,	"ERR_SP"},
	    {0x5c3e,	"ERR_SP+1"},
	    {0x5c3f,	"LIST_SP"},
	    {0x5c40,	"LIST_SP+1"},
	    {0x5c41,	"MODE"},
	    {0x5c42,	"NEWPPC"},
	    {0x5c43,	"NEWPPC+1"},
	    {0x5c44,	"NSPPC"},
	    {0x5c45,	"PPC"},
	    {0x5c46,	"PPC+1"},
	    {0x5c47,	"SUBPPC"},
	    {0x5c48,	"BORDCR"},
	    {0x5c49,	"E_PPC"},
	    {0x5c4a,	"E_PPC+1"},
	    {0x5c4b,	"VARS"},
	    {0x5c4c,	"VARS+1"},
	    {0x5c4d,	"DEST"},
	    {0x5c4e,	"DEST+1"},
	    {0x5c4f,	"CHANS"},
	    {0x5c50,	"CHANS+1"},
	    {0x5c51,	"CURCHL"},
	    {0x5c52,	"CURCHL+1"},
	    {0x5c53,	"PROG"},
	    {0x5c54,	"PROG+1"},
	    {0x5c55,	"NXTLIN"},
	    {0x5c56,	"NXTLIN+1"},
	    {0x5c57,	"DATADD"},
	    {0x5c58,	"DATADD+1"},
	    {0x5c59,	"E_LINE"},
	    {0x5c5a,	"E_LINE+1"},
	    {0x5c5b,	"K_CUR"},
	    {0x5c5c,	"K_CUR+1"},
	    {0x5c5d,	"CH_ADD"},
	    {0x5c5e,	"CH_ADD+1"},
	    {0x5c5f,	"X_PTR"},
	    {0x5c60,	"X_PTR+1"},
	    {0x5c61,	"WORKSP"},
	    {0x5c62,	"WORKSP+1"},
	    {0x5c63,	"STKBOT"},
	    {0x5c64,	"STKBOT+1"},
	    {0x5c65,	"STKEND"},
	    {0x5c66,	"STKEND+1"},
	    {0x5c67,	"BREG"},
	    {0x5c68,	"MEM"},
	    {0x5c69,	"MEM+1"},
	    {0x5c6a,	"FLAGS2"},
	    {0x5c6b,	"DF_SZ"},
	    {0x5c6c,	"S_TOP"},
	    {0x5c6d,	"S_TOP+1"},
	    {0x5c6e,	"OLDPPC"},
	    {0x5c6f,	"OLDPPC+1"},
	    {0x5c70,	"OSPCC"},
	    {0x5c71,	"FLAGX"},
	    {0x5c72,	"STRLEN"},
	    {0x5c73,	"STRLEN+1"},
	    {0x5c74,	"T_ADDR"},
	    {0x5c75,	"T_ADDR+1"},
	    {0x5c76,	"SEED"},
	    {0x5c77,	"SEED+1"},
	    {0x5c78,	"FRAMES"},
	    {0x5c79,	"FRAMES+1"},
	    {0x5c7a,	"FRAMES+2"},
	    {0x5c7b,	"UDG"},
	    {0x5c7c,	"UDG+1"},
	    {0x5c7d,	"COORDS_X"},
	    {0x5c7e,	"COORDS_Y"},
	    {0x5c7f,	"P_POSN"},
	    {0x5c80,	"PR_CC"},
	    {0x5c82,	"ECHO_E"},
	    {0x5c83,	"ECHO_E+1"},
	    {0x5c84,	"DF_CC"},
	    {0x5c85,	"DF_CC+1"},
	    {0x5c86,	"DFCCL"},
	    {0x5c87,	"DFCCL+1"},
	    {0x5c88,	"S_POSN_X"},
	    {0x5c89,	"S_POSN_Y"},
	    {0x5c8a,	"S_POSNL_X"},
	    {0x5c8b,	"S_POSNL_Y"},
	    {0x5c8c,	"SCR_CT"},
	    {0x5c8d,	"ATTR_P"},
	    {0x5c8e,	"MASK_P"},
	    {0x5c8f,	"ATTR_T"},
	    {0x5c90,	"MASK_T"},
	    {0x5c91,	"P_FLAG"},
	    {0x5c92,	"MEMBOT"},
	    {0x5c93,	"MEMBOT+1"},
	    {0x5c94,	"MEMBOT+2"},
	    {0x5c95,	"MEMBOT+3"},
	    {0x5c96,	"MEMBOT+4"},
	    {0x5c97,	"MEMBOT+5"},
	    {0x5c98,	"MEMBOT+6"},
	    {0x5c99,	"MEMBOT+7"},
	    {0x5c9a,	"MEMBOT+8"},
	    {0x5c9b,	"MEMBOT+9"},
	    {0x5c9c,	"MEMBOT+10"},
	    {0x5c9d,	"MEMBOT+11"},
	    {0x5c9e,	"MEMBOT+12"},
	    {0x5c9f,	"MEMBOT+13"},
	    {0x5ca0,	"MEMBOT+14"},
	    {0x5ca1,	"MEMBOT+15"},
	    {0x5ca2,	"MEMBOT+16"},
	    {0x5ca3,	"MEMBOT+17"},
	    {0x5ca4,	"MEMBOT+18"},
	    {0x5ca5,	"MEMBOT+19"},
	    {0x5ca6,	"MEMBOT+20"},
	    {0x5ca7,	"MEMBOT+21"},
	    {0x5ca8,	"MEMBOT+22"},
	    {0x5ca9,	"MEMBOT+23"},
	    {0x5caa,	"MEMBOT+24"},
	    {0x5cab,	"MEMBOT+25"},
	    {0x5cac,	"MEMBOT+26"},
	    {0x5cad,	"MEMBOT+27"},
	    {0x5cae,	"MEMBOT+28"},
	    {0x5caf,	"MEMBOT+29"},
	    {0x5cb2,	"RAMTOP"},
	    {0x5cb3,	"RAMTOP+1"},
	    {0x5cb4,	"P_RAMT"},
	    {0x5cb5,	"P_RAMT+1"},

	    {0x4000,	"SCREEN"},
	    {0x1800,	"SCREEN_LEN"},
	    {0x5800,	"ATTR"},
	    {0x0300,	"ATTR_LEN"},

	    {0x0c0a,	"PRINT_STRING"},
	    {0,		NULL}
	};

    return label;
}


const char *SPECInfo(Z80 *z80)
{
    static char buff[80]={0};

    return buff;
}


void SPECEnableScreen(int enable)
{
    enable_screen=enable;
}


void SPECShowScreen(void)
{
    int f;
    int y;

    for(f=0;f<TOTL;f++)
    {
	y=f-TOPL+OFF_Y;

	if (y>=0 && y<GFX_HEIGHT)
	    DrawScanlineAt(y,f);
    }
}


void SPECReset(Z80 *z80)
{
    int f;
    int c;
    int r;

    /* Set up the keyboard
    */
    for(f=0;f<8;f++)
    	matrix[f]=0x1f;

    /* Set up the colours
    */
    for(f=0;f<16;f++)
    	coltable[f].col=GFXRGB(coltable[f].r,coltable[f].g,coltable[f].b);

    scanline=0;
    flash=0;
    flashctr=0;

    /* Set up screen
    */
    c=0;
    r=0;
    for(f=0;f<SCRL;f++)
    {
    	line[f]=mem+SCRDATA+(c*8*TXT_W)+(r*TXT_W);

	c++;

	if ((c%8)==0)
	{
	    if (++r==8)
	    	r=0;
	    else
	    	c-=8;
	}
    }

    GFXStartFrame();
}


int SPECAudioFrequency(void)
{
    int freq = FRAME_CYCLES * IConfig(CONF_FRAMES_PER_SEC) >> AUDIO_SCALE;

    audio_sample_sz =
    	(int)((double)freq /
		(double)IConfig(CONF_FRAMES_PER_SEC) *
		    (double)AUDIO_FRAMES);

    return freq;
}


void SPECSetupJoystick(void)
{
    Uint32 white;
    Uint32 black;
    Uint32 red;
    Uint32 green;
    int f;

    if (!JOYConnected())
    {
	GUIMessage(eMessageBox, "ERROR","No joystick connected");
	return;
    }

    white = GFXRGB(255, 255, 255);
    black = GFXRGB(0, 0, 0);
    red = GFXRGB(255, 0, 0);
    green = GFXRGB(0, 255, 0);

    defining_joykeys = TRUE;

    GFXClear(black);

    GFXRect(0, 0, GFX_WIDTH, GFX_HEIGHT, red, TRUE);
    GFXRect(8, 8, GFX_WIDTH - 16, GFX_HEIGHT - 16, black, TRUE);

    GFXPrintCentre(10, green, black, "%s", "JOYSTICK MAPPING");
    GFXPrintCentre(26, white, black, "%s",
    				"Press joystick direction or button");
    GFXPrintCentre(34, white, black, "%s", "then key to map it onto.");
    GFXPrintCentre(42, white, black, "%s", "Press ESCAPE to finish.");

    GFXEndFrame(FALSE);

    while(TRUE)
    {
    	SDL_Event *e;
	JoystickButton button;
	const MatrixMap *map;

	last_joystick = JOY_NumButtons;

	GFXPrintPaper(10, GFX_HEIGHT - 20, green, black,
				"%s", "PRESS JOYSTICK");
	GFXEndFrame(FALSE);

	do
	{
	    e = GFXGetKey();

	    if (e && e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_ESCAPE)
	    {
		defining_joykeys = FALSE;
		return;
	    }
	} while(last_joystick == JOY_NumButtons);

	GFXPrintPaper(10, 60, white, black,
			    "Joystick: %-20.20s", JOYButtonName(last_joystick));
	GFXPrintPaper(10, GFX_HEIGHT - 20, green, black,
						"%s", "PRESS KEY     ");
	GFXEndFrame(FALSE);

	button = last_joystick;

	do
	{
	    map = NULL;
	    e = GFXGetKey();

	    if (e && e->type == SDL_KEYDOWN)
	    {
		if (e->key.keysym.sym == SDLK_ESCAPE)
		{
		    defining_joykeys = FALSE;
		    return;
		}

		for(f = 0; keymap[f].key != SDLK_UNKNOWN && !map; f++)
		{
		    if (keymap[f].key == e->key.keysym.sym && keymap[f].display)
		    {
			map = keymap + f;
		    }
		}
	    }
	} while(!map);

	GFXPrintPaper(10, 70, white, black, "Key: %-20.20s", map->display);
	GFXEndFrame(FALSE);

	joystick[button].active = TRUE;
	joystick[button].row = map->m1;
	joystick[button].bit = map->b1;
    }
}


void SPECSetupPredefinedJoystick(void)
{
    typedef struct
    {
	JoystickButton	button;
    	SDL_Keycode	key;
    } Keymapping;

    static const Keymapping cursor[] =
    {
    	{JOY_Up,		SDLK_7},
    	{JOY_Down,		SDLK_6},
    	{JOY_Left,		SDLK_5},
    	{JOY_Right,		SDLK_8},
    	{JOY_Button_A,		SDLK_0},
    	{JOY_Button_B,		SDLK_0},
    	{JOY_Button_X,		SDLK_0},
    	{JOY_Button_Y,		SDLK_0},
    	{JOY_Start,		SDLK_RETURN},
	{JOY_NumButtons,	SDLK_UNKNOWN}
    };

    static const Keymapping qaop[] =
    {
    	{JOY_Up,		SDLK_q},
    	{JOY_Down,		SDLK_a},
    	{JOY_Left,		SDLK_o},
    	{JOY_Right,		SDLK_p},
    	{JOY_Button_A,		SDLK_SPACE},
    	{JOY_Button_B,		SDLK_SPACE},
    	{JOY_Button_X,		SDLK_SPACE},
    	{JOY_Button_Y,		SDLK_SPACE},
    	{JOY_Start,		SDLK_RETURN},
	{JOY_NumButtons,	SDLK_UNKNOWN}
    };

    static const Keymapping iface2[] =
    {
    	{JOY_Up,		SDLK_9},
    	{JOY_Down,		SDLK_8},
    	{JOY_Left,		SDLK_6},
    	{JOY_Right,		SDLK_7},
    	{JOY_Button_A,		SDLK_0},
    	{JOY_Button_B,		SDLK_0},
    	{JOY_Button_X,		SDLK_0},
    	{JOY_Button_Y,		SDLK_0},
	{JOY_NumButtons,	SDLK_UNKNOWN}
    };

    static const GUIMenuItem menu[] =
    {
    	{0,	"Cursor Keys, 0 for fire",	cursor},
    	{1,	"QAOP with SPACE for fire",	qaop},
    	{2,	"Interface 2",			iface2},
	{0,	NULL,				NULL}
    };

    const GUIMenuItem *item;

    item = GUIMenu("SELECT PREDEFINED MAPPING", -1, menu);

    if (item)
    {
    	const Keymapping *map = item->client_data;
	int f;

	SPECClearJoystick();

	for(f = 0; map[f].key != SDLK_UNKNOWN; f++)
	{
	    for(int n = 0; keymap[n].key != SDLK_UNKNOWN; n++)
	    {
		if (keymap[n].key == map[f].key && keymap[n].display)
		{
		    joystick[map[f].button].active = TRUE;
		    joystick[map[f].button].row = keymap[n].m1;
		    joystick[map[f].button].bit = keymap[n].b1;
		}
	    }
	}
    }
}


void SPECClearJoystick(void)
{
    int f;

    for(int f = 0; f < JOY_NumButtons; f++)
    {
    	joystick[f].active = FALSE;
    }
}


void SPECSaveJoystick(void)
{
    int active = FALSE;

    for(int f = 0; f < JOY_NumButtons; f++)
    {
    	active |= joystick[f].active;
    }

    if (!active)
    {
	GUIMessage(eMessageBox, "ERROR", "No joystick mappings active");
    	return;
    }

    if (GUIFileSelect("JOYSTICK FILE TO SAVE", FALSE,
		      joykey_file[0] ? Dirname(joykey_file) :
					 SConfig(CONF_TAPEDIR),
		      joykey_file, joyfile_ext))
    {
	SaveJoystick(joykey_file);
    }
}


void SPECLoadJoystick(const char *path)
{
    if (path)
    {
	const char *joyfile;

	joyfile = ReplaceExtension(path, joyfile_ext);

	if (FileExists(joyfile))
	{
	    LoadJoystick(joyfile);
	}
    }
    else
    {
	if (GUIFileSelect("JOYSTICK FILE TO LOAD", TRUE,
			  joykey_file[0] ? Dirname(joykey_file) :
					     SConfig(CONF_TAPEDIR),
			  joykey_file, joyfile_ext))
	{
	    LoadJoystick(joykey_file);
	}
    }
}


void SPECDisplayJoytick(void)
{
    char msg[1024] = {0};
    JoystickButton button;

    button = JOY_FIRST_BUTTON;

    while (button <= JOY_LAST_BUTTON)
    {
    	char s[80];

	snprintf(s, sizeof s, "%-15s: %-15s", JOYButtonName(button),
					      JoystickMapping(button));

	strcat(msg, s);

	if (++button != JOY_NumButtons)
	{
	    strcat(msg, "\n");
	}
    }

    GUIMessage(eMessageBox, "JOYSTICK MAPPINGS", "%s", msg);
}


void SPECDisplayPrinterOutput(void)
{
    GUIMonoBitmap(PRINTER_WIDTH, printer.y,
    		  GFXRGB(255, 255, 255), GFXRGB(0, 0, 0),
		  printer.bitmap);
}
