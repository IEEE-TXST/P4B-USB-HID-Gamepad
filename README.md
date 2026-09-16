# P4-B: USB HID Gamepad

*USB enumeration, HID report descriptor, driver-free PC peripheral.*

IEEE TXST Student Branch, Fall 2026 FRDM-KL26Z project series. Capstone option, 2 independent groups.

**Platform:** NXP FRDM-KL26Z (ARM Cortex-M0+, 48 MHz, 128 KB Flash), full-speed USB controller on-board. Prerequisite: P1 (I2C accelerometer, touch slider, interrupts), P2, P3 complete.

## What this project is

Members configure the KL26Z as a USB HID device that enumerates on any PC as a gamepad, no driver installation required. The HID report descriptor defines two axes (mapped from accelerometer X and Y tilt) and two buttons (mapped from the push button and a touch-slider threshold). A browser-based gamepad tester shows the axes and buttons responding in real time. Built by starting from NXP's own shipped, verified `usb_device_hid_mouse` SDK example and changing only what a gamepad needs to differ from a mouse: a new HID report descriptor, corrected SubClass/Protocol fields, and a distinct product ID.

## Exit criteria

Board plugs into a PC USB port and enumerates as a HID gamepad with no driver installation. Browser gamepad tester shows X/Y axes responding to board tilt and buttons responding to the push button and touch threshold.

## Repo layout

- `P4B_1_Start_Here.md` through `P4B_4_Reference.md`: the Project Manual, split into four files.
- `demo_code/01_gamepad_reference/`:
  - `gamepad.c` / `gamepad.h`: sensor reading, report building, and the USB HID class/device event plumbing (adapted from NXP's mouse example).
  - `usb_device_descriptor.c` / `.h`: every USB descriptor, including the HID report descriptor designed from scratch for this project.

Unlike every other project in this series, this demo folder is imported via MCUXpresso's Quickstart Panel ("Import SDK example(s)...", the `usb_device_hid_mouse` `bm` variant) rather than started from a blank wizard project, since USB needs NXP's full device stack already wired together.

## Getting started

Read `P4B_1_Start_Here.md` first, then `P4B_3_Setup_and_Walkthrough.md` for the import steps. The HID report descriptor (Section 8 of the manual) is the hard part; work through it carefully before assuming an enumeration failure is something else.

## Resume line

> Implemented USB HID device class with custom report descriptor on ARM Cortex-M0+; board enumerates as a driver-free gamepad peripheral on Windows, macOS, and Linux.
