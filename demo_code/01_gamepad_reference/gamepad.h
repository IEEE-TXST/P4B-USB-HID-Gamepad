/*
 * Copyright (c) 2015, Freescale Semiconductor, Inc.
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
 * WHAT: Declares the gamepad application's state struct and a few
 * gamepad-specific constants; adapted from NXP's usb_device_hid_mouse
 * example's equivalent header, with mouse-specific names replaced by
 * gamepad ones.
 * WHY: This struct and the CONTROLLER_ID selection are boilerplate every
 * USB device class in the SDK needs (tracking attach state, the active
 * configuration, the device handle); the one line that's genuinely
 * gamepad-specific is USB_HID_GAMEPAD_REPORT_LENGTH below, which must match
 * the report descriptor's actual byte layout exactly, or USB
 * enumeration/reporting breaks.
 */

#ifndef __USB_HID_GAMEPAD_H__
#define __USB_HID_GAMEPAD_H__

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*
 * WHAT: Selects which of this SDK's several possible USB hardware
 * controllers (EHCI, KHCI, LPCIP3511 variants) is actually present, based
 * on which USB_DEVICE_CONFIG_* macro the board's SDK config enabled.
 * WHY: The FRDM-KL26Z's chip has a KHCI (Full-Speed Kinetis Host/Device
 * Controller Interface) controller, so only that branch actually compiles
 * in for this board; the other branches exist so this same header can be
 * reused unmodified on other Kinetis/LPC parts with different USB
 * hardware.
 */
#if defined(USB_DEVICE_CONFIG_EHCI) && (USB_DEVICE_CONFIG_EHCI > 0U)
#define CONTROLLER_ID kUSB_ControllerEhci0
#endif
#if defined(USB_DEVICE_CONFIG_KHCI) && (USB_DEVICE_CONFIG_KHCI > 0U)
#define CONTROLLER_ID kUSB_ControllerKhci0
#endif
#if defined(USB_DEVICE_CONFIG_LPCIP3511FS) && (USB_DEVICE_CONFIG_LPCIP3511FS > 0U)
#define CONTROLLER_ID kUSB_ControllerLpcIp3511Fs0
#endif
#if defined(USB_DEVICE_CONFIG_LPCIP3511HS) && (USB_DEVICE_CONFIG_LPCIP3511HS > 0U)
#define CONTROLLER_ID kUSB_ControllerLpcIp3511Hs0
#endif

#define USB_DEVICE_INTERRUPT_PRIORITY (3U)

/*
 * WHAT: How many bytes one gamepad HID report contains: 1 byte X axis, 1
 * byte Y axis, 1 byte buttons.
 * WHY: This number must exactly match the report descriptor defined in
 * usb_device_descriptor.c; the report descriptor is what tells the host OS
 * how to interpret each byte, and gamepad.c's USB_DeviceHidGamepadAction
 * (which fills buffer[0..2]) must agree with both, or the host will
 * misread the gamepad's input.
 */
#define USB_HID_GAMEPAD_REPORT_LENGTH (0x03U) /* X, Y, buttons: matches the report descriptor in usb_device_descriptor.c */
typedef struct _usb_hid_gamepad_struct
{
    usb_device_handle deviceHandle;
    class_handle_t hidHandle;
    uint8_t *buffer;
    uint8_t currentConfiguration;
    uint8_t currentInterfaceAlternateSetting[USB_HID_GAMEPAD_INTERFACE_COUNT];
    uint8_t speed;
    uint8_t attach;
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U))
    volatile uint8_t vReginInterruptDetected;
    volatile uint8_t vbusValid;
    volatile usb_device_dcd_port_type_t dcdPortType;
    volatile usb_device_dcd_dev_status_t dcdDevStatus;
#endif
} usb_hid_gamepad_struct_t;

/*******************************************************************************
 * API
 ******************************************************************************/

#endif /* __USB_HID_GAMEPAD_H__ */
