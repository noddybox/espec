# espec

espec is a basic emulation of the 48K Spectrum.  It was mainly done as a test
bed for my Z80 emulation.

## Building

This should compile fine on any POSIX system with SDL version 2 available.

There are dependencies on two of my tools for the build:

- https://github.com/noddybox/cfile8
- https://github.com/noddybox/png2gfx

You will only need these if you touch the image files under the `gfx` directory.

## Usage

To run it simply run the generated `espec` executable.  It reads configuration
from `$HOME/.espec`, an example of which can be found in `example_config`.

Optionally the following switches can be given.

|**Switch**|**Description**|
|-|-|
|`-i file`|Open file as an input tape file.|
|`-o file`|Open file as an output tape file.|
|`-m`|Open the memory menu.|

In use the keyboard is as the Spectrum, with the left hand side shift, control
and alt keys acting as Caps Shift, and the right hand shift, control and alt
keys acting as Symbol Shift.  The backspace and delete key is mapped to the
Spectrum delete and the cursor keys are mapped to the appropriate shifted
number keys.

To quit the emulator press the ESCAPE key.

To get a quick help press F1.

As described in the help, the function keys do the following:

F1 - Display the help message

F2 - Display a message about the emulator.

F3 - Display the Spectrum keyboard for reference.

F4 - Eject the selected TAP file for loading.

F5 - Reset the Spectrum.

F6 - Joystick menu

F7 - Tape file menu

F8 - Select devices

F9 - View ZX Printer output

F10 - Set volume

F11 - Display the Memory Menu.

F12 - Display an overlay of the current state of the Z80 CPU while the system
is running.

## Tape Menu

The emulator only supports the use of TAP files, which are simple binary
representation of the contents of a tape.  If a TAP file isn't mounted and
you load or save then a file selector is displayed to select the tape.

### View mounted tapes

View the currently open TAP files.

### List files in input tape file

Lists the files in an TAP file open for loading.

### Select tape file for loading

Select the TAP file to use for loading.  If one isn't defined when a LOAD is
attempted a file selector will be displayed to pick the TAP file.

### Select tape file for saving

Select the TAP file to use for saving.  If one isn't defined when a SAVE is
attempted a file selector will be displayed to pick the TAP file.

### Close all open tape files

Close both the load and save TAP files.

### Close Menu

Close the menu.

## Joystick Menu

A Kempston joystick is automatically emulated if a joystick is availale.
In addition the joystick can be mapped to keys on the Spectrum keyboard.

When a TAP file is opened for loading the emulator will look for the same name
ending with a joy48 extension (containing joystick mappings) and if the file
is present it will automatically be loaded and applied.

### Select Joytick,

Select the joystick to use from the connected joysticks.

### Map Keys to Joytick

Allows you to map joystick directions and buttons to keys on the Spectrum
keyboard.  Follow the on-screen prompts.

### Save Joystick Mappings

Save the current joystick to keyboard mappings.

### Load Joystick Mappings

Load the joystick to keyboard mappings from a saved file.

### Clear Joystick Key Mappings

Clear the joystick to key mappings.

### Display Joystick Mappings

Display the current joystick to key mappings.

Clear the joystick to key mappings.

### Close Menu

Close the menu.

## Memory Menu

The memory menu allows you to inspect the state of the running system, mainly
for debugging purposes.  At all points indicated you can press F1 to get an
overview of the available keys.

As a general note, when an address is prompted for you can enter expressions,
register names and can use different bases.  For instance `pc` will enter the
address as the current contents of the Program Counter.  By default numbers
are decimal.  To use hex number prefix the value with `0x`.

If the value is prefixed with `#` then the byte at the specified address is
read and used.  If the value is prefixed with `@` then the word at the
specified address is read and used.

### Main Menu

The main memory menu offers these options:

#### 1 - Disassemble/Hex dump

Displays a disassembly or hex dump of memory, press F1 to get an overview of
the keys.

#### 2 - Disassemble to file

Saves a disassembly to a file.  It will prompt for a start address, and number
of bytes to disassemble and the name of an output file.  If no path is
specified the file will be output to the current directory.

#### 3 - Start/Stop trace log

This option will start and stop the tracing of CPU state to a trace file,
called `trace` which it will output to the current directory.

#### 4 - Playback trace log

This will allow you to play through the contents of a saved `trace` file.
Press F1 for details of the available key commands.  Note that the disassembly
will be memory as it is NOW rather than at the time of the trace.

#### 5 - Add a new breakpoint

Allows you to enter an expression which will cause a breakpoint to be trigger.
There are two modes.

If the expression has an == check in it then the breakpoint
will be triggered if the expression evaluates true, e.g. `hl==0x1234` will stop
if the HL register pair holds the value 0x1234.

If there is no equality check then the value is taken as a value to stop at
when the Program Counter equals that value.

Note that the `#` and `@` can be used for breakpoints, so `#0x1234==1` would
work.

#### 6 - Set active breakpoints

Allows you to set which breakpoints are active.  Follow the on-screen prompts.

#### 7 - Remove a breakpoint

Allows you to remove a selected breakpoint.  Follow the on-screen prompts.

#### 8 - Clear all breakpoints

Prompts as to whether to clear all breakpoints.

#### 9 - Monitor

Allows you to monitor the running system, single stepping, running (and
optionally watching) the system, and doing so till a breakpoint is hit.  Press
F1 for details of the available key commands.

#### L - Display defined labels

Show the labels, and values for them, the disassembler and the breakpoint
expression parser understands.

#### B - Save breakpoints

Save the current breakpoints and their active status to a file.

#### O - Load breakpoints

Load the current breakpoints and their active status from a file.  You are
given the option to add the breakpoints to the current ones, or replace them.

#### R - Reset

Reset the running system.

#### X - Exit (without confirm)

Exits the emulator without prompting you first.

#### ESCAPE - Return

Return to the running system.

## ROM

The original ZX Spectrum ROM can be found in the ROM directory.  Amstrad have
kindly given their permission for the redistribution of their copyrighted
material but retain that copyright.
