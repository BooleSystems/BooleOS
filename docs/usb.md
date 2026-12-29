# USB: xHCI host controller and HID boot devices

Phase 26 adds USB keyboards and mice. The host controller driver is
`kernel/drivers/xhci.c`; `kernel/drivers/usb_hid.c` turns the reports of a HID
boot keyboard or mouse into events on the kernel input queue
([input.md](input.md)). QEMU's `qemu-xhci` with `usb-kbd` and `usb-mouse` is
what the test case `usb_hid` runs on.

## Boot order

`kmain` calls `xhci_init()` after the PCI scan and the network card. The
controller's registers are mapped uncached into the kernel's device window with
`vmm_map_mmio()` (docs/memory.md, "Address space"); the driver reads them
through that virtual address and keeps the physical one only for its log line.
The scratchpad buffers come from `pmm_alloc_page_low()`, below 8 MB, so their
physical address is also the one the kernel writes through.
`xhci_init()` never fails the boot. With no controller the serial log says
`[USB] no xHCI controller`. When a controller's bring-up fails, the console
(screen and serial port) says which controller and why, for example
`[USB] xHCI 00:0D.0: controller does not halt`: a real machine has no serial
port, so the reason has to be on the screen to be photographed. When none
comes up the console adds `[USB] no xHCI controller came up, continuing with
PS/2 input only`, and the PS/2 keyboard keeps working.

### More than one controller (0.35)

A laptop with Thunderbolt has two xHCI controllers: one next to the
Thunderbolt controller (Intel's TCSS xHCI, usually `00:0D.0`, first in bus
order) and the chipset's (`00:14.0`), where the USB-A ports usually are.
0.34.0 took only the first one found, so on such a laptop a mouse on a USB-A
port was never seen. Now every controller of class `0C/03/30` is tried in bus
order, and the first that ends up with a keyboard or mouse in use is kept.
One that comes up with no keyboard or mouse is reported
(`[USB] xHCI 00:0D.0: no keyboard or mouse, trying the next controller`),
stopped, reset and released (its scratchpad pages go back to the PMM) when
there is another one to try; the last one is kept even with nothing on it, so
`lsusb` still has a controller to list. Only one controller runs at a time:
devices on two controllers at once are not supported yet. Test case
`usb_two_xhci`.

Before a controller is touched it is put in power state D0 through its PCI
power management capability (`pci_power_on()`), since firmware can leave a
controller it did not use in D3hot, where its registers read as all ones;
the kernel then waits 10 ms. After `HCRST` it waits 1 ms before reading any
register, as Linux does on every Intel host.

Safe Mode does not start USB: its menu runs before the PCI scan, with PS/2
input only. A machine with only a USB keyboard therefore cannot drive Safe
Mode yet. Most firmware emulates PS/2 for a USB keyboard until the OS takes
the controller over, which covers the GRUB menu and Safe Mode on real
hardware.

## Controller bring-up (26-A)

1. Find the controller by PCI class `0C/03/30` (each in turn, see above), put
   it in D0, take BAR0 (a memory BAR, above
   4 GB too; at most 1 MB of it is mapped), turn on memory decode and bus
   mastering.
2. If the extended capabilities list has a USB Legacy Support entry, set the
   OS-owned semaphore and wait up to 1 s for the BIOS to clear its own, then
   turn the legacy SMIs off.
3. Stop the controller, reset it (`HCRST`) and wait for `CNR` to clear.
4. `CONFIG.MaxSlotsEn` is set to the controller's slot count, at most 16.
5. The device context base address array (static, page aligned), with the
   scratchpad buffer array in entry 0 when the controller asks for
   scratchpad pages (taken from the PMM, below 8 MB).
6. A 64-TRB command ring and a 256-TRB event ring with a one-entry segment
   table on interrupter 0, interrupts off.
7. `USBCMD.RS` on, and wait for `HCHalted` to clear.

Every wait is bounded (100 ms to 1 s) and counts timer ticks, so it relies on
interrupts being on, which they are at that point of the boot.

All memory the controller reads or writes is static, in the kernel image,
below 8 MB, where the physical and virtual addresses are the same. The driver
uses 32-bit addresses only (the high halves are written as 0).

## Ports (26-B)

For each root hub port with a device connected (`CCS`): a USB 2 port is reset
(`PR`), and the driver waits up to 500 ms for `PRC`; a USB 3 port is already
enabled by link training. The change bits are cleared, the port must be
enabled (`PED`), and the speed comes from `PORTSC` bits 13:10. Writes to
`PORTSC` keep `PED` and the write-1-to-clear change bits at 0, so a write
never disables the port or clears a change by accident. After a reset the
driver waits 50 ms before the first request to the device.

## Enumeration (26-C)

Per connected port, with every step checked:

1. Enable Slot.
2. Address Device with an input context for the slot and endpoint 0; the
   initial max packet size is 8 for low and full speed, 64 for high speed,
   512 for super speed. The device then gets 10 ms before the next step. If
   Address Device or the first 8 bytes of the descriptor fail, the slot is
   given back (Disable Slot), the port is reset again and steps 1 to 3 are
   tried up to three times in all.
3. GET_DESCRIPTOR(device, 8 bytes); if `bMaxPacketSize0` differs, Evaluate
   Context; then the full 18 bytes (vendor and product id).
4. GET_DESCRIPTOR(configuration, 9 bytes), then the whole configuration (up
   to 256 bytes): the first interface with class 3 (HID), subclass 1 (boot)
   and protocol 1 (keyboard) or 2 (mouse), and its interrupt IN endpoint.
5. SET_CONFIGURATION, SET_PROTOCOL(boot) and SET_IDLE(0) (a device that
   stalls SET_IDLE still works).
6. Configure Endpoint for the interrupt endpoint. The xHCI interval is
   `log2(bInterval * 8)` clamped to 3..10 for low and full speed and
   `bInterval - 1` for high and super speed.

Up to 16 devices are kept (`XHCI_MAX_DEVICES`, the number of slots enabled). A device that is not a HID
boot keyboard or mouse is still addressed, configured and listed by `lsusb`
as "(no driver)". Control transfers are a Setup, an optional Data and a Status
TRB, queued so that a transfer never straddles the ring's Link TRB.

## Runtime (26-D, 26-E)

After the boot enumeration, one Normal TRB is queued per HID endpoint and
`xhci_poll()` starts running from the timer interrupt (100 Hz). It drains the
event ring, hands each report to `usb_hid_report()` and queues the next
transfer. A key therefore reaches the input queue within one tick, also
while a process keeps the CPU busy. A transfer that ends with an error marks
that device inactive (logged on serial) and leaves the others running.

`usb_hid.c`:

- **Keyboard:** the boot report is the full state (modifier byte, six usage
  codes), so it is compared with the previous report: modifiers that changed
  and keys that appeared or disappeared become key down and key up events.
  ErrorRollOver reports (too many keys) are ignored. Usage codes map to
  BooleOS key codes (`kernel/input_event.h`).
- **Repeat:** the device only reports changes (SET_IDLE(0)), so repeat is done
  by the host: the newest held key sends another key down after 500 ms and
  then every 40 ms, like the PS/2 keyboard's own typematic repeat.
- **Mouse:** buttons 0-2 become button events (left, right, middle), the
  signed 8-bit dx and dy become a move event.

A transfer error (an unplugged device, a stalled endpoint) stops the device:
`usb_hid_detach()` releases the keys and buttons it held, so none keeps
repeating.

A USB device's id in the input queue is 16 plus its slot id. The PS/2 keyboard
is 1.

## Not supported yet

- Hotplug: devices are enumerated once, at boot. Port status change events
  after that are drained and ignored.
- Hubs: only devices on the root hub ports are seen.
- Interrupts and MSI: the event ring is polled from the timer interrupt.
- Report protocol, so no scroll wheel and no extra mouse buttons.
- Mass storage and every other class.

## Userland

- `SYS_USB_LIST` (38), `nos_usb_list()`, shell `lsusb`: one line per device
  (`slot 1 port 5 high id 0x06270001 keyboard`); returns the count, or -1
  with no running controller.
- `SYS_INPUT_EVENT` (39), `nos_input_event()`, program `inputmon`: see
  [input.md](input.md).

## Tests

`make test CASE=usb_hid` boots with `qemu-xhci`, `usb-kbd` and `usb-mouse`.
The USB keyboard is bound to the VGA console (`display=vga0`), so QMP
`input-send-event` to that console reaches only it while `send-key` still
types on the PS/2 keyboard; `Vm(usb=True)` and `press(..., device=USB)` in
`tools/test/qemu_driver.py` do this. The case checks the enumeration lines,
`lsusb`, a shell command typed on the USB keyboard (Shift included), the
device ids in `inputmon`, host-side repeat, mouse movement and a click, and
that keys read by `inputmon` do not reach the shell afterwards.

## Relevant files

```
kernel/drivers/xhci.c/h      controller, ports, enumeration, event ring
kernel/drivers/usb_hid.c/h   boot keyboard and mouse reports to input events
kernel/input.c/h             the input queue (docs/input.md)
tools/test/cases/usb_hid.py  the test case
```
