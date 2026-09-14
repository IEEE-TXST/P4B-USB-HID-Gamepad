/*
 * Copyright (c) 2015 - 2016, Freescale Semiconductor, Inc.
 * Copyright 2016 NXP
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * o Redistributions of source code must retain the above copyright notice, this list
 *   of conditions and the following disclaimer.
 *
 * o Redistributions in binary form must reproduce the above copyright notice, this
 *   list of conditions and the following disclaimer in the documentation and/or
 *   other materials provided with the distribution.
 *
 * o Neither the name of the copyright holder nor the names of its
 *   contributors may be used to endorse or promote products derived from this
 *   software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * WHAT: Declares every size/count constant the gamepad's USB descriptors
 * (in usb_device_descriptor.c) need, plus the function prototypes that
 * hand those descriptors to the USB stack on request.
 * WHY: USB descriptors are fixed-size byte arrays whose exact lengths must
 * be known at compile time in several places at once (the array
 * declaration itself, and the "total length" field inside the
 * configuration descriptor that describes itself); centralizing every
 * length as a named constant here is what keeps those multiple references
 * from drifting out of sync with each other.
 */

#ifndef __USB_DEVICE_DESCRIPTOR_H__
#define __USB_DEVICE_DESCRIPTOR_H__

/*******************************************************************************
 * Definitions
 ******************************************************************************/

#define USB_DEVICE_SPECIFIC_BCD_VERSION (0x0200U)
#define USB_DEVICE_DEMO_BCD_VERSION (0x0101U)

#define USB_DEVICE_CLASS (0x00U)
#define USB_DEVICE_SUBCLASS (0x00U)
#define USB_DEVICE_PROTOCOL (0x00U)

#define USB_DEVICE_MAX_POWER (0x32U)

/*
 * WHAT: The exact byte length of each descriptor array below.
 * WHY: USB_DESCRIPTOR_LENGTH_HID_GAMEPAD_REPORT (50) is the one
 * gamepad-specific value here: it's the exact byte count of
 * g_UsbDeviceHidGamepadReportDescriptor in the .c file, verified with a
 * small Python script that counts the report descriptor's bytes (manual,
 * Section 8) rather than hand-counted and potentially wrong; getting this
 * number wrong would make the host read past or short of the real
 * descriptor when it asks for it.
 */
#define USB_DESCRIPTOR_LENGTH_CONFIGURATION_ALL (34U)
#define USB_DESCRIPTOR_LENGTH_HID_GAMEPAD_REPORT (50U)
#define USB_DESCRIPTOR_LENGTH_HID (9U)
#define USB_DESCRIPTOR_LENGTH_STRING0 (4U)
#define USB_DESCRIPTOR_LENGTH_STRING1 (38U)
#define USB_DESCRIPTOR_LENGTH_STRING2 (36U) /* 2-byte header + 17 UTF-16LE characters, "TXST IEEE GAMEPAD" */

#define USB_DEVICE_CONFIGURATION_COUNT (1U)
#define USB_DEVICE_STRING_COUNT (3U)
#define USB_DEVICE_LANGUAGE_COUNT (1U)

#define USB_HID_GAMEPAD_CONFIGURE_INDEX (1U)
#define USB_HID_GAMEPAD_INTERFACE_COUNT (1U)

#define USB_HID_GAMEPAD_IN_BUFFER_LENGTH (8U)
#define USB_HID_GAMEPAD_ENDPOINT_COUNT (1U)
#define USB_HID_GAMEPAD_INTERFACE_INDEX (0U)
#define USB_HID_GAMEPAD_ENDPOINT_IN (1U)

#define USB_HID_GAMEPAD_CLASS (0x03U)
/* SubClass 0x00 = No Subclass, Protocol 0x00 = None. A mouse or keyboard
   uses SubClass 0x01 (Boot Interface) with Protocol 0x02/0x01, because the
   USB HID spec defines a fixed "boot protocol" report layout for exactly
   those two device types (so a PC's BIOS can use them before a real OS
   driver loads). A gamepad has no such standardized boot layout, so both
   fields are 0x00: this is the correct, standard convention for any HID
   device that isn't a boot-protocol mouse or keyboard, not a simplification. */
#define USB_HID_GAMEPAD_SUBCLASS (0x00U)
#define USB_HID_GAMEPAD_PROTOCOL (0x00U)

#define HS_HID_GAMEPAD_INTERRUPT_IN_PACKET_SIZE (8U)
#define FS_HID_GAMEPAD_INTERRUPT_IN_PACKET_SIZE (8U)
#define HS_HID_GAMEPAD_INTERRUPT_IN_INTERVAL (0x0AU)
#define FS_HID_GAMEPAD_INTERRUPT_IN_INTERVAL (0x0AU) /* full-speed: bInterval is in ms directly, so 10 = 10 ms */

/*******************************************************************************
 * API
 ******************************************************************************/

/* Configure the device according to the USB speed. */
extern usb_status_t USB_DeviceSetSpeed(usb_device_handle handle, uint8_t speed);

/* Get device descriptor request */
usb_status_t USB_DeviceGetDeviceDescriptor(usb_device_handle handle,
                                           usb_device_get_device_descriptor_struct_t *deviceDescriptor);

#if (defined(USB_DEVICE_CONFIG_USB20_TEST_MODE) && (USB_DEVICE_CONFIG_USB20_TEST_MODE > 0U))
/* Get device qualifier descriptor request */
usb_status_t USB_DeviceGetDeviceQualifierDescriptor(
    usb_device_handle handle, usb_device_get_device_qualifier_descriptor_struct_t *deviceQualifierDescriptor);
#endif

/* Get device configuration descriptor request */
usb_status_t USB_DeviceGetConfigurationDescriptor(
    usb_device_handle handle, usb_device_get_configuration_descriptor_struct_t *configurationDescriptor);

/* Get device string descriptor request */
usb_status_t USB_DeviceGetStringDescriptor(usb_device_handle handle,
                                           usb_device_get_string_descriptor_struct_t *stringDescriptor);

/* Get hid descriptor request */
usb_status_t USB_DeviceGetHidDescriptor(usb_device_handle handle,
                                        usb_device_get_hid_descriptor_struct_t *hidDescriptor);

/* Get hid report descriptor request */
usb_status_t USB_DeviceGetHidReportDescriptor(usb_device_handle handle,
                                              usb_device_get_hid_report_descriptor_struct_t *hidReportDescriptor);

/* Get hid physical descriptor request */
usb_status_t USB_DeviceGetHidPhysicalDescriptor(usb_device_handle handle,
                                                usb_device_get_hid_physical_descriptor_struct_t *hidPhysicalDescriptor);

#endif /* __USB_DEVICE_DESCRIPTOR_H__ */
