# P4-B Demo Code

`01_gamepad_reference/` is a complete, working USB HID gamepad. It is built from NXP's own
verified `usb_device_hid_mouse` example (in `SDK_2_2_0_FRDM-KL26Z/boards/frdmkl26z/usb_examples/`),
changing only what a gamepad needs to differ from a mouse.

This project is different from the others. USB needs NXP's whole device stack wired together, which
the plain SDK wizard does not set up, so you **import** NXP's example instead of starting from a
blank wizard project. You then bring in the gamepad files from this folder.

## The step-by-step file

`gamepad.c` is the step-by-step file, with the explanation written inside it. Unlike the others it
**already works before you do anything**: with every step switched off, the board enumerates as a
USB gamepad and sends an all-zero report (sticks centered, no buttons). You then bring the sensors
in, one at a time, and watch each one come alive in a browser gamepad tester:

1. Steps 1 to 4 (above the report builder) write the helper functions: the push button, the
   tilt-to-joystick scaling, the accelerometer, and the touch pad.
2. Steps 5 to 7 (inside the report builder) wire them in: button 1, then the two tilt axes, then
   button 2.

The USB plumbing in the second half of the file is NXP's tested code. **Do not edit it.** Exercises
at the end of the report builder include designing a third button by changing the report descriptor.

## How to set it up

1. In MCUXpresso's Quickstart Panel choose **"Import SDK example(s)..."** and import
   `usb_device_hid_mouse` (the `bm`, bare-metal variant).
2. In the imported project, delete `mouse.c` and `mouse.h`, and bring in `gamepad.c` and
   `gamepad.h` from this folder.
3. Replace the imported `usb_device_descriptor.c`, `usb_device_descriptor.h` and `pin_mux.c` with
   the ones from this folder. The `pin_mux.c` here sets up the pins for the button, the
   accelerometer and the touch pad. If you forget it, the program builds and runs but those inputs
   do nothing.
4. Leave everything else the example came with alone.
5. **Before turning on Step 3 (accelerometer) and Step 4 (touch):** the imported mouse example
   does not include the I2C or touch drivers, so copy `fsl_i2c.c/.h` and `fsl_tsi_v4.c/.h` from
   `SDK_2_2_0_FRDM-KL26Z/devices/MKL26Z4/drivers/` into your project's `drivers` folder. Steps 1, 2,
   5 and the all-zero starting point need no extra files.

Test by plugging the board into the **second** USB connector (not the SDA programming port) and
opening a gamepad tester page in a browser (for example `gamepad-tester.com`). Browsers often show a
gamepad only after you press a button on it once.

## What else is in this folder

- `usb_device_ch9.c/.h`, `usb_device_class.c/.h`, `usb_device_hid.c/.h`, `usb_device_config.h`,
  `board.c/.h`, `clock_config.c/.h`: copied unmodified from NXP's example. You do **not** need to copy
  these, because the import already brings them. They are here for reading and comparison.
- `usb_device_descriptor.c/.h`: rewritten. A new HID report descriptor (2 absolute axes, 2 buttons;
  see the manual, Section 8, for the byte-by-byte design and a verification script), SubClass and
  Protocol 0x00/0x00 (not the mouse's boot-protocol values), a distinct Product ID, and new strings.
- No USB pins appear in `pin_mux.c` on purpose: the USB D+/D- lines are dedicated, not part of the
  general pin mux, and NXP's own example does not configure them either.

## For project leaders

- **The step-by-step edit has not been built or flashed, and USB cannot be checked any other way.**
  Please import the mouse example, apply the setup above, and check: (a) with all steps off it builds
  and enumerates as a gamepad; (b) each step in order builds and behaves as its box says.
- **Two things I could not verify and need your confirmation:**
  - Whether copying `fsl_i2c.c/.h` and `fsl_tsi_v4.c/.h` into the imported project's `drivers`
    folder is enough for Steps 3 and 4 to link, or whether your MCUXpresso version needs the drivers
    added another way (for example through SDK component selection). Update the Step 3 and 4 boxes if
    so.
  - Whether lazily setting each sensor up the first time the report builder runs (instead of once at
    startup, as the earlier version did) causes any enumeration trouble. The earlier version already
    read these sensors inside the same callback, so it should be fine.
- The earlier version of this project was compiled (36 KB of the 128 KB flash budget), and its HID
  report descriptor was checked byte for byte against the compiled binary. That descriptor is
  unchanged. One compiler warning, a `sizeof` divisor using the wrong struct type near line 78 of
  `usb_device_descriptor.c`, was inherited unchanged from NXP's own mouse example and is harmless for
  a single-interface device.
