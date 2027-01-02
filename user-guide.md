# Naga68k user guide

Naga68k is a 24-bit Macintosh II emulator for Linux: a 68020 with FPU, up to
8MB of RAM and 256 colours.

## What you need

- A Macintosh II ROM file, named `MacII.ROM` or chosen on the **System** tab.
- A Mac startup disk image. System 4.3, 5.1, 6.0.8 and 7.5.3 have been tested.
  System 2.1 and 3.3 do not start on a Mac II. System 4.1 has given trouble;
  use 4.3 or later.

No ROMs or Apple software are included.

## Building

You need a 64-bit Intel or AMD PC, CMake, a C and C++ compiler and SDL3.

    ./build_release

The program is then `build/release/naga68k`. Keep `gamecontrollerdb.txt` beside
it so that gamepads are recognised.

## Quick start

1. Run `naga68k`. The settings window opens.
2. On the **System** tab, choose your ROM file.
3. On the **Volumes** tab, click **Add...**, choose your startup disk and tick
   **Boot**.
4. Click **Start**. Your settings are saved.
5. Click in the Mac window to capture the mouse. Middle-click releases it.
6. To finish, choose **Shut Down** from the Mac's **Special** menu.

**Always shut down from inside the Mac.** Closing the window while disks are in
can damage them. Naga68k warns you first; choose **Keep running**.

## Settings window

The **File** menu has Start, Save Settings, Clear PRAM and Quit. **Help** has
the keyboard shortcuts and the About box. PRAM is the Mac's memory of its own
settings; clear it if the Mac behaves oddly.

### Volumes

| Control | What it does |
|---|---|
| **Add...** | Adds an existing disk image. You can also drop a file on the window. |
| **Create...** | Makes a blank image, 1 to 2047MB. The Mac must initialise it before use. |
| **Remove** | Takes the selected disk off the list. The file is not deleted. |
| **Add Folder...** | Shares a Linux folder with the Mac (see below). |
| **On** | Whether the disk is used. |
| **Boot** | This disk goes in first, so the Mac starts from it. |
| **Floppy** | The Mac may eject it. Without this it behaves as a hard disk. |
| **Locked** | Floppies only: the Mac cannot write to it. |

Drag rows to change their order. The Mac has six drives; only the first six
disks that are on are used.

### Audio/Video

| Setting | What it does |
|---|---|
| **Start as** | Window or full screen. |
| **Resolution** | The Mac's screen size, from 512 x 342 to 1280 x 720. |
| **Scale factor** | Enlarges the window, 1 to 4. |
| **Integer Scaling** | Scales by whole numbers only, for even pixels. |
| **Nearest** | Sharp pixels instead of smoothed ones. |
| **Renderer** | OpenGL, Software or Vulkan. |
| **VSync** | Matches drawing to your monitor, to avoid tearing. |
| **Enable sound output** | Turns sound on or off. |

Choose the number of colours inside the Mac, in the **Monitors** control panel.
Some old programs need black and white (2 colours).

### Input

**Keyboard**

- **Use keycode file** sets your own key layout. Each line is
  `<SDL scancode> <Mac keycode>`.
- **Swap Mac OS modifier keys** exchanges Option and Command.

**Mouse**

- **Never grab the mouse** lets the pointer move freely in and out of the window.
- **Mouse wheel** either sends Page Up and Page Down (**Scrolls page**) or
  presses the up and down arrows (**Moves cursor**, 3 lines by default). A
  negative number reverses the wheel. Sideways scrolling presses the left and
  right arrows.

**Gamepad** is described below.

### Ports

Set the **Modem port** and **Printer port** to None, FileWriter or Print to
CUPS. See Printing.

### System

| Setting | What it does |
|---|---|
| **RAM size** | 1MB, 4MB or 8MB (default). |
| **Speed limit** | See below. |
| **Slow down while the Mac is idle** | Saves host CPU time. |
| **ROM file** | The Mac II ROM. |
| **Show settings window on startup** | If off, use `--gui` to get it back. |

## Keyboard and mouse

| PC | Mac |
|---|---|
| Super (Windows key) | Command |
| Alt | Option |
| Ctrl | Control |
| Backspace | Delete |
| Insert | Help |
| Delete | Forward Delete |
| Num Lock | Clear |
| `\` beside left Shift (UK/European keyboards) | `\` |
| Right click | Control-click |

If your desktop takes the Super key for itself, turn on **Swap Mac OS modifier keys** and use Alt as Command.

### Shortcuts

| Keys | Action |
|---|---|
| Ctrl+S | Start (settings window) |
| Ctrl+Q | Quit (settings window) |
| Ctrl+Return | Full screen on or off |
| Ctrl+F9 | Screenshot, saved in `~/naga68k-screenshots` |
| Ctrl+F10 | Next slower speed |
| Ctrl+F11 | Next faster speed |
| Ctrl+F12 | Speed limit off or on |

## Speed

| Number | Name |
|---|---|
| 1 | Macintosh 128K |
| 2 | Macintosh II (default) |
| 3 | Macintosh IIci |
| 4 | Macintosh Llama (4x) |
| 5 | Macintosh Cheetah (8x) |
| 6 | Macintosh Lightning (16x) |
| 7 | Unlimited |

Use a slow setting for old games that run too fast. Floating-point maths runs
about twice as fast as on a real Mac II or IIci.

## Disks while the Mac runs

- Drop a disk image on the Mac window to insert it as a floppy.
- Eject a floppy as usual, for example by dragging it to the Trash. A floppy
  from your list goes back in after five seconds.
- Disks stay in when the Mac restarts.

## Shared folder

**Add Folder...** shows a Linux folder to the Mac as a floppy disk with the
same name. It holds up to 6000 items and under 2GB, with 100MB spare.

**Changes reach Linux only when you eject the disk or Shut Down.**

- Files deleted on the Mac go to `.macos/trash/` in the folder.
- If a file changed on both sides, Linux keeps its own and the Mac's copy is
  saved as "name (from Mac)".
- If the disk was not ejected (window closed or Mac reset), nothing is deleted
  or renamed.
- Keep the hidden `.macos` folder: it holds Mac file types and resources.

## Printing

Naga68k behaves as an Apple ImageWriter II with a colour ribbon.

1. On the **Ports** tab, set a port to **FileWriter** or **Print to CUPS**.
2. In the Mac, the **ImageWriter** driver must be in the System Folder.
3. Open the **Chooser**, pick ImageWriter and the same port.
4. Print as usual.

**FileWriter** saves each page as a PNG file, by default in
`~/MacOS Printouts`.

**Print to CUPS** sends pages to a Linux printer: pick one under **CUPS
printer**, or use the default. Each page is sent as a separate job. A page that
cannot be sent stays in the FileWriter folder.

## Gamepad

A gamepad acts as the Mac's keyboard and mouse.

| Control | Default |
|---|---|
| D-pad | Arrow keys |
| A (bottom) | Space |
| B (right) | Return |
| X (left) | Z |
| Y (top) | X |

Other controls do nothing until you set them with **Remap Controller...**.
Bindings can be a Mac key, the mouse button or Control-click, and are saved for
each controller.

To move the pointer, set **Moves the pointer** to a stick or the D-pad:

- **Like a mouse:** moves while held, at the chosen speed.
- **Like a joystick:** the stick's position is a position on screen.

The **controller database** is normally found automatically.

## Command line

    naga68k [--gui | --no-gui] [--speed 1-7] [disk images...]

- `--gui` shows the settings window; `--no-gui` skips it.
- `--speed` overrides the saved speed.

With no disks chosen, Naga68k looks for `disk1.dsk` (and then `disk2.dsk` and so
on) in the folder you run it from. `MacII.ROM` is looked for there too.

## Where things are kept

| What | Where |
|---|---|
| Settings | `~/.config/naga68k/settings` |
| PRAM | `~/.config/naga68k/pram` |
| Screenshots | `~/naga68k-screenshots` |
| Printouts | `~/MacOS Printouts` |

## Not included

Networking, real serial ports and CD-ROM drives.
