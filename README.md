# P4-B: USB HID Gamepad

*USB enumeration, HID report descriptor, driver-free PC peripheral.*

IEEE TXST Student Branch, Fall 2026 FRDM-KL26Z project series. Capstone option, 2 independent groups.

**Platform:** NXP FRDM-KL26Z (ARM Cortex-M0+, 48 MHz, 128 KB Flash), full-speed USB controller on-board. Prerequisite: P1 (I2C accelerometer, touch slider, interrupts), P2, P3 complete.

## Watch and build

Watch in order. See [the walkthrough notes](walkthroughs/README.md) before you start.

| Order | Video | Length | Code used |
| ---: | --- | ---: | --- |
| 1 | [Ideas: how a gamepad introduces itself](walkthroughs/P4B-01_USB_Gamepad_Concepts.mp4) | 1:44 |  |
| 2 | [Demo: your gamepad](walkthroughs/P4B-D1_Gamepad_Line_by_Line.mp4) | 4:09 | [01_gamepad_reference](demo_code/01_gamepad_reference) |

## What this project is

Members configure the KL26Z as a USB HID device that enumerates on any PC as a gamepad, no driver installation required. The HID report descriptor defines two axes (mapped from accelerometer X and Y tilt) and two buttons (mapped from the push button and a touch-slider threshold). A browser-based gamepad tester shows the axes and buttons responding in real time. Built by starting from NXP's own shipped, verified `usb_device_hid_mouse` SDK example and changing only what a gamepad needs to differ from a mouse: a new HID report descriptor, corrected SubClass/Protocol fields, and a distinct product ID.

## Exit criteria

Board plugs into a PC USB port and enumerates as a HID gamepad with no driver installation. Browser gamepad tester shows X/Y axes responding to board tilt and buttons responding to the push button and touch threshold.

## Repo layout

- [`P4B_Project_Manual.pdf`](P4B_Project_Manual.pdf): the whole Project Manual in one file, for reading or printing.
- [`docs/`](docs/): the same manual as four Markdown files, `P4B_1_Start_Here.md` through `P4B_4_Reference.md`.
- `demo_code/01_gamepad_reference/`:
  - `gamepad.c` / `gamepad.h`: the step-by-step file. It already enumerates as a gamepad with an all-zero report; you bring the button, the tilt axes and the touch pad in one step at a time. Also holds the USB HID class/device event plumbing (adapted from NXP's mouse example, not to be edited).
  - `README.md`: how to set up the import and the step-by-step file.
  - `usb_device_descriptor.c` / `.h`: every USB descriptor, including the HID report descriptor designed from scratch for this project.

Unlike every other project in this series, this demo folder is imported via MCUXpresso's Quickstart Panel ("Import SDK example(s)...", the `usb_device_hid_mouse` `bm` variant) rather than started from a blank wizard project, since USB needs NXP's full device stack already wired together.

## Getting started

**Manual:** [open the PDF](P4B_Project_Manual.pdf), or [read it here on GitHub](docs/P4B_1_Start_Here.md).

Read [`P4B_1_Start_Here.md`](docs/P4B_1_Start_Here.md) first, then [`P4B_3_Setup_and_Walkthrough.md`](docs/P4B_3_Setup_and_Walkthrough.md) for the import steps. Then work through `gamepad.c` step by step (see `demo_code/README.md`). The HID report descriptor (Section 8 of the manual) is the hard part; work through it carefully before assuming an enumeration failure is something else.

## Resume line

> Implemented USB HID device class with custom report descriptor on ARM Cortex-M0+; board enumerates as a driver-free gamepad peripheral on Windows, macOS, and Linux.
