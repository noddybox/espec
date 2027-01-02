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
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "exit.h"
#include "config.h"
#include "util.h"

/* ---------------------------------------- CONFIG
*/
static char		config_path[MAX_PATH_BUFF];

static char		rompath[MAX_PATH_BUFF] = "./spec48.rom";
static char		tapedir[MAX_PATH_BUFF] = ".";
static char		snapdir[MAX_PATH_BUFF] = ".";
static char		tracefile[MAX_PATH_BUFF] = "./trace";
static int		fullscreen = FALSE;
static int		frames = 50;
static int		scale = 1;
static int		volume = 0;
static int		kempston_joystick = 1;
static int		fuller_joystick = 1;
static int		kempston_mouse = 0;
static int		zx_printer = 0;
static ModelEnum	model = e48;

typedef enum
{
    Int,
    String,
    Enum
} ConfigType;

typedef struct
{
    const char	*str;
    int		value;
} EnumLookup;

static EnumLookup model_lookup[] =
{
    "48",	e48,
    "+3",	ePlus3,
    NULL,	0
};

static const struct
{
    const char	*name;
    void	*var;
    ConfigType	type;
    EnumLookup	*lookup;
} config[]=
{
    {"rompath",			rompath,		String,	NULL},
    {"tapedir",			tapedir,		String,	NULL},
    {"snapdir",			snapdir,		String,	NULL},
    {"trace_file",		tracefile,		String,	NULL},
    {"fullscreen",		&fullscreen,		Int,	NULL},
    {"frames",			&frames,		Int,	NULL},
    {"scale",			&scale,			Int,	NULL},
    {"volume",			&volume,		Int,	NULL},
    {"kempston_joystick",	&kempston_joystick,	Int,	NULL},
    {"fuller_joystick",		&fuller_joystick,	Int,	NULL},
    {"kempston_mouse",		&kempston_mouse,	Int,	NULL},
    {"zx_printer",		&zx_printer,		Int,	NULL},
    {"model",			&model,			Enum,	model_lookup},
    {NULL,			NULL,			String,	NULL}
};

static struct
{
    int		*ptr;
    int		min;
    int		max;
} iconfig[CONF_NUM_INT];

static char *sconfig[CONF_NUM_STRING];

static struct
{
    int		*ptr;
    int		min;
    int		max;
} econfig[CONF_NUM_ENUM];

static const struct
{
    IConfigVar	var;
    int		*ptr;
    int		min;
    int		max;
} iconfig_setup[] =
{
    {CONF_FULLSCREEN,		&fullscreen,		0,	1},
    {CONF_FRAMES_PER_SEC,	&frames,		1,	100},
    {CONF_SCALE,		&scale,			1,	10},
    {CONF_VOLUME,		&volume,		0,	63},
    {CONF_KEMPSTON_JOYSTICK,	&kempston_joystick,	0,	1},
    {CONF_FULLER_JOYSTICK,	&fuller_joystick,	0,	1},
    {CONF_KEMPSTON_MOUSE,	&kempston_mouse,	0,	1},
    {CONF_ZX_PRINTER,		&zx_printer,		0,	1},
    {0,				NULL,			0,	0}
};

static const struct
{
    SConfigVar	var;
    char	*ptr;
} sconfig_setup[] =
{
    {CONF_ROMFILE,	rompath},
    {CONF_TAPEDIR,	tapedir},
    {CONF_SNAPDIR,	snapdir},
    {CONF_TRACEFILE,	tracefile},
    {0,			NULL}
};

static const struct
{
    IConfigVar	var;
    void	*ptr;
    int		min;
    int		max;
} econfig_setup[] =
{
    {CONF_MODEL,		&model,			e48,	ePlus3},
    {0,				NULL,			0,	0}
};

static const struct
{
    IConfigVar	var;
    const char	*description;
} iconfig_description [] =
{
    {CONF_FULLSCREEN,		"Full screen"},
    {CONF_FRAMES_PER_SEC,	"Frames per second"},
    {CONF_SCALE,		"Display scale"},
    {CONF_VOLUME,		"Sound Volume"},
    {CONF_KEMPSTON_JOYSTICK,	"Kempston Joystick"},
    {CONF_FULLER_JOYSTICK,	"Fuller Joystick"},
    {CONF_KEMPSTON_MOUSE,	"Kempston Mouse"},
    {CONF_ZX_PRINTER,		"ZX Printer"},
    {0,				NULL}
};

static const struct
{
    SConfigVar	var;
    const char	*description;
} sconfig_description [] =
{
    {CONF_ROMFILE,		"Path to ROM image"},
    {CONF_TAPEDIR,		"Initial tape directory"},
    {CONF_SNAPDIR,		"Initial snapshot (Z80/DSK) directory"},
    {0,				NULL}
};

static const struct
{
    SConfigVar	var;
    const char	*description;
} econfig_description [] =
{
    {CONF_MODEL,		"Spectrum model"},
    {0,				NULL}
};


/* ---------------------------------------- PRIVATE FUNCTIONS
*/
static void SetupLookupTables(void)
{
    int f;

    for(f = 0; iconfig_setup[f].ptr; f++)
    {
    	iconfig[iconfig_setup[f].var].ptr = iconfig_setup[f].ptr;
    	iconfig[iconfig_setup[f].var].min = iconfig_setup[f].min;
    	iconfig[iconfig_setup[f].var].max = iconfig_setup[f].max;
    }

    for(f = 0; sconfig_setup[f].ptr; f++)
    {
    	sconfig[sconfig_setup[f].var] = sconfig_setup[f].ptr;
    }

    for(f = 0; econfig_setup[f].ptr; f++)
    {
    	econfig[econfig_setup[f].var].ptr = econfig_setup[f].ptr;
    	econfig[econfig_setup[f].var].min = econfig_setup[f].min;
    	econfig[econfig_setup[f].var].max = econfig_setup[f].max;
    }

    for(f = 0; f < CONF_NUM_INT; f++)
    {
    	if (!iconfig[f].ptr)
	{
	    Exit("Error in config int setup tables\n");
	}
    }

    for(f = 0; f < CONF_NUM_STRING; f++)
    {
    	if (!sconfig[f])
	{
	    Exit("Error in config string setup tables\n");
	}
    }

    for(f = 0; f < CONF_NUM_ENUM; f++)
    {
    	if (!econfig[f].ptr)
	{
	    Exit("Error in config enum setup tables\n");
	}
    }
}


static int LookupEnum(const EnumLookup *lookup, const char *s, int *value)
{
    for(int f = 0; lookup[f].str; f++)
    {
    	if (strcmp(lookup[f].str, s) == 0)
	{
	    *value = lookup[f].value;
	    return TRUE;
	}
    }

    return FALSE;
}


static const char *ReverseEnumLookup(const EnumLookup *lookup, int value)
{
    for(int f = 0; lookup[f].str; f++)
    {
	if (lookup[f].value == value)
	{
	    return lookup[f].str;
	}
    }

    return "Invalid";
}


static void Parse(FILE *fp)
{
    char buff[1024];

    while(fgets(buff,sizeof buff,fp))
    {
    	size_t l;

	l=strlen(buff);

	if (buff[l-1]=='\n')
	    buff[--l]=0;

	if (l>0 && buff[0]!='#')
	{
	    char *save;
	    char *t1=NULL;
	    char *t2=NULL;

	    t1=strtok_r(buff,"\t ",&save);
	    t2=strtok_r(NULL,"\t ",&save);

	    if (t2)
	    {
	    	int f;

		for(f=0;config[f].name;f++)
		{
		    if (strcmp(config[f].name,t1)==0)
		    {
			switch(config[f].type)
			{
			    case Int:
			    {
				int *i;

				i=config[f].var;
				*i=atoi(t2);

				break;
			    }

			    case String:
			    {
				char *p;

				p=config[f].var;
				strcpy(p,t2);

				break;
			    }

			    case Enum:
			    {
				int *i;

				i=config[f].var;

				if (!LookupEnum(config[f].lookup, t2, i))
				{
				    fprintf(stderr, "Ignored invalid setting "
						    "'%s' for %s\n", t2, t1);
				}

				break;
			    }
			}
		    }
		}
	    }
	    else
	    {
	    	fprintf(stderr,"Ignored bad config: %s %s\n",t1,t2 ? t2:"");
	    }
	}
    }
}


/* ---------------------------------------- EXPORTED INTERFACES
*/
void ConfigRead(void)
{
    FILE *fp;
    const char *home = getenv("HOME");

    strcpy(config_path, home ? home : ".");
    strcat(config_path, "/.espec");

    if ((fp = fopen(config_path,"r")))
    {
    	Parse(fp);
	fclose(fp);
    }

    SetupLookupTables();
}


int IConfig(IConfigVar v)
{
    return Clamp(*iconfig[v].ptr, iconfig[v].min, iconfig[v].max);
}


const char *SConfig(SConfigVar v)
{
    return sconfig[v];
}


int EConfig(EConfigVar v)
{
    return *econfig[v].ptr;
}


void IConfigSet(IConfigVar v, int value)
{
    *iconfig[v].ptr = value;
}


void SConfigSet(SConfigVar v, const char *value)
{
    SafeStrCopy(sconfig[v], value, MAX_PATH_BUFF);
}


void EConfigSet(EConfigVar v, int value)
{
    *econfig[v].ptr = value;
}


const char *IConfigDescription(IConfigVar var)
{
    for(int f = 0; iconfig_description[f].description; f++)
    {
    	if (iconfig_description[f].var == var)
	{
	    return iconfig_description[f].description;
	}
    }

    return "Unknown";
}


const char *SConfigDescription(SConfigVar var)
{
    for(int f = 0; sconfig_description[f].description; f++)
    {
    	if (sconfig_description[f].var == var)
	{
	    return sconfig_description[f].description;
	}
    }

    return "Unknown";
}


const char *EConfigDescription(EConfigVar var)
{
    for(int f = 0; econfig_description[f].description; f++)
    {
    	if (econfig_description[f].var == var)
	{
	    return econfig_description[f].description;
	}
    }

    return "Unknown";
}



void ConfigSave(void)
{
    FILE *fp;

    if ((fp = fopen(config_path, "w")))
    {
	for(int f = 0; config[f].name; f++)
	{
	    fprintf(fp, "%-20s", config[f].name);

	    if (config[f].type == Int)
	    {
	    	int *p = config[f].var;

		fprintf(fp, "%d\n", *p);
	    }
	    else if (config[f].type == String)
	    {
	    	char *p = config[f].var;

		fprintf(fp, "%s\n", p);
	    }
	    else if (config[f].type == Enum)
	    {
	    	int *p = config[f].var;

	    	fprintf(fp, "%s\n", ReverseEnumLookup(config[f].lookup, *p));
	    }
	}

	fclose(fp);
    }
}
