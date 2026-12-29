# Input: the Deflection queue

Since Phase 26 every input device feeds one kernel queue, called Deflection
(`kernel/input.c`). Drivers push events; everything that reads input reads
from it. Before that, the PS/2 driver kept its own character buffer.

## Producers

Drivers call, from interrupt context:

```c
void input_key(uint32_t device_id, uint16_t code, int down);
void input_move(uint32_t device_id, int dx, int dy);
void input_button(uint32_t device_id, uint16_t button, int down);
```

`code` is a BooleOS key code (`kernel/input_event.h`: `KEY_A` = 1 ... `KEY_Z`,
`KEY_0` ... `KEY_9`, `KEY_ENTER`, `KEY_ESC`, the F keys, arrows, modifiers),
the same for every keyboard. `device_id` is 1 for the PS/2 keyboard, 2 for
the PS/2 mouse (0.31) and 16 plus the xHCI slot id for a USB device.

### PS/2 keyboard setup

`keyboard_init()` does not rely on the firmware: with the keyboard port
disabled and the buffer drained, it sets the IRQ 1 and translation (set 1)
bits of the controller's config byte and clears the clock-off bit, enables the
port and tells the keyboard to scan (0xF4). Every wait is bounded, and a
machine with no controller (status port 0xFF) is left alone.

### PS/2 mouse (0.31)

`kernel/drivers/ps2_mouse.c` drives the mouse on the i8042's second
(auxiliary) port, the same controller as the PS/2 keyboard. At boot, with
interrupts still off and the keyboard port disabled (0xAD, so a key press is
not read as the config byte), it enables the port (0xA8), sends the mouse Set
Defaults (0xF6) and Enable (0xF4) and waits for each ACK by polling, then
sets the aux IRQ bit in the controller's config byte and installs IRQ 12.
No answer means no mouse: the mouse port is switched off again (0xF5, 0xA7),
the keyboard port re-enabled and the boot line says `none`. It uses the standard 3-byte packet only (no wheel). Bytes are
collected per packet; a first byte without bit 3 set is dropped to get back
in step; a packet with an overflow bit set gives its buttons but no move.
PS/2 counts Y up, so the driver flips it: Deflection's dy is positive
downwards, as for USB. Buttons are `BTN_LEFT`, `BTN_RIGHT` and `BTN_MIDDLE`
from bits 0, 1 and 2. The keyboard's IRQ 1 handler leaves any byte whose
status has the aux bit (0x20) to IRQ 12. This is the mouse v86 gives the
site's Try It, which has no USB.

- `kernel/keyboard.c` (IRQ1) translates PS/2 scan code set 1, with the `E0`
  prefixed keys, to key codes. The fake shifts some keyboards send around the
  extended keys are dropped.
  At init (0.30) it reads and drops the bytes already waiting in the PS/2
  controller, at most 64, and the boot screen says how many on a `[KB]`
  line. A key pressed or released before the kernel reset the PIC (Enter to
  leave GRUB, released during the boot) leaves its byte there, and the PIC
  reset loses the IRQ1 edge for it; the controller raises IRQ1 again only
  once the byte is read, so on v86 and real PCs the keyboard stayed silent
  until a reboot. The IRQ1 handler returns without reading when the status
  port (0x64) says the buffer is empty: port 0x60 then still holds the last
  byte, and reading it would repeat that key.
- `kernel/drivers/usb_hid.c` (timer interrupt) translates HID usage codes
  ([usb.md](usb.md)).

The producers never run at the same time (interrupt gates keep interrupts off
inside a handler), so each queue has one writer, and one reader.

## Queues

Three rings of 256 entries, filled from the same key events:

| queue | entries | read by |
|-------|---------|---------|
| events | `input_event_t` (type, code, dx, dy, device id, modifiers) | `SYS_INPUT_EVENT` |
| characters | ASCII after Shift and Caps Lock; Ctrl+C is `0x03` | `SYS_READ` on fd 0, through `input_poll_key()` |
| legacy raw | PS/2 set 1 make code, bit 8 Ctrl held, bit 9 Shift held | `SYS_READ_RAW`, through `input_poll_raw()` (the editor) |

A key press with no character (an arrow, F1) goes only to the events and raw
queues. Shift and Ctrl presses are not queued as characters or raw codes; they
set the modifier state. The modifier state is shared by all keyboards: Shift
held on one keyboard and a letter on another gives the capital letter. A full
text queue drops the new entry, never an old one. The event queue keeps its last
32 places for releases: a press or a motion is dropped before they are used (a
motion is added to the motion at the end of the queue instead), and a release
that finds the queue completely full takes the place of the oldest event.

The legacy raw queue keeps the editor's 0.25 interface working unchanged with
a USB keyboard: a USB arrow key arrives as the PS/2 make code of that arrow.

## Reading events from userland

```c
int nos_input_event(input_event_t *ev, unsigned flags);
```

`SYS_INPUT_EVENT` (39). Flags: `INPUT_EV_BLOCK` waits (sleeping a tick at a
time) until an event arrives; `INPUT_EV_FLUSH` first drops the events queued
before the call, so a program does not start with keys pressed earlier.
Returns 1 with `*ev` filled, 0 when there is no event and the call does not
block, `-EFAULT` when `ev` is not a valid user pointer and `-EINVAL` for a
flag bit it does not know.

**What a program must expect (frozen at 1.0).** `input_event_t` stays 16
bytes. New event types and new key codes can be added in a compatible
release (a scroll wheel or an absolute pointer, for example), so a program
ignores an event whose `type` it does not know, and a key code it does not
know. An event carries no time: a program that needs one reads
`nos_clock(NOS_CLOCK_MONOTONIC, ...)` when it reads the event.

The character queues and the event queue fill from the same keys. A program
that reads events owns the keyboard while it runs, so each successful
`SYS_INPUT_EVENT` also empties the character and raw queues; otherwise every
key it read would reach the shell after it exits. A program that reads
characters (the shell) leaves the event queue to fill up and drop new
entries, which is why a program that starts reading events should pass
`INPUT_EV_FLUSH` on its first call.

`inputmon` (shell command, foreground) prints one line per event until Esc:

```
ev key_down code=1 dev=17 mods=0
ev move dx=10 dy=5 dev=18 mods=0
```

## Kernel consumers

- `hal.c`: `input_poll_key()`, `input_poll_raw()`, `input_flush()` read the
  character and raw queues, so `SYS_READ`, `SYS_READ_RAW`, the crash screen
  and the Safe Mode shell work with any keyboard Deflection has.
- Safe Mode runs before USB is up, so in practice it reads the PS/2 keyboard.

## Super key

The Super (Windows) key pressed and released alone, with no other key down
in between, is a tap (Phase 28). `input_key()` spots it and calls the hook
`kernel/launcher.c` sets; the key events go to the queues as always.

- When no program owns the framebuffer, the tap opens Raster on top of
  whatever runs: the shell at its prompt, a program started from the shell,
  or a program started from Raster. It is started from the kernel's idle
  loop, and serial gets `launcher: Super key opened raster, pid N`. In text
  mode there is no framebuffer and the tap does nothing.
- That Raster and the programs started from it are a focus group: while it
  is open, only they get keys and mouse events (`SYS_READ` on the keyboard,
  `SYS_READ_RAW`, `SYS_INPUT_EVENT`). Every other program waits inside its
  read without losing its place, so the shell keeps a half typed line.
  When that Raster ends, the queues are emptied, so nothing typed into it
  reaches the program underneath, and serial gets `launcher: raster closed,
  input back to the program underneath`.
- When a program owns the framebuffer, the tap is that program's: Raster
  closes itself on it (`raster: closed with the Super key`). So the key
  opens Raster and closes it again from anywhere.
- At most 4 Rasters are open on top of each other; a tap past that prints a
  line on serial and opens nothing.

There are no windows: Raster covers the whole screen, the program
underneath keeps running but does not draw on the screen until Raster
closes. Alt+Tab between programs needs windows (ROADMAP, "After 1.0:
windows").

## Relevant files

```
kernel/input_event.h   input_event_t, key codes, event types, flags (shared with userland)
kernel/input.c/h       the queues and their producers and consumers
kernel/keyboard.c/h    PS/2 scan codes to key codes
kernel/launcher.c/h    the Super key: opens Raster, the focus group
user/inputmon.c        prints events
```

## Tests

The `input_queue` test case builds this file on the host with
`tools/test_input_queue.c` and checks event order, device ids, modifiers, the
text a key gives, a full queue and wrap-around (`make test-input`, no QEMU).
Nothing in user space can push an event, so the selftest cannot cover it.
The `super_key` case covers the Super key in QEMU, and `kbd_early` the bytes
left in the controller at boot (docs/testing.md).
