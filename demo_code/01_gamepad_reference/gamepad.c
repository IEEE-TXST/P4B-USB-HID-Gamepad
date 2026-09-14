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
 * WHAT: Turns this board into a real USB HID gamepad: a host PC sees it as
 * a standard 2-axis, 2-button game controller, with axis values driven by
 * the onboard accelerometer's tilt and buttons driven by SW1 and the touch
 * slider.
 *
 * HOW: This file has two very different kinds of code in it, worth telling
 * apart while reading: (1) a block of gamepad-specific sensor-reading and
 * report-building functions (InitGamepadSensors through
 * USB_DeviceHidGamepadAction), written for this project, and (2) the
 * surrounding USB device stack plumbing (the class/device callbacks, ISR
 * handlers, USB_DeviceApplicationInit, main), which is almost entirely
 * unmodified boilerplate adapted from NXP's own shipped
 * usb_device_hid_mouse SDK example, with only names changed from
 * "mouse" to "gamepad". That second part implements the USB HID class
 * specification itself (enumeration, descriptor requests, endpoint
 * management) and is the same for essentially any HID device; it isn't
 * gamepad-specific and isn't walked through line by line below for that
 * reason, the manual's Section 7-8 cover it at the level that matters for
 * this project (why a mouse example was the right starting point, what
 * had to change and why).
 *
 * WHY: Starting from NXP's own verified, already-enumerating mouse example
 * rather than writing a USB device from scratch is a deliberate, sound
 * engineering choice: the USB HID class stack is complex and easy to get
 * subtly wrong, but changing only what's functionally different about a
 * gamepad (the report descriptor, endpoint reads replaced by sensor reads,
 * a few identifying strings) keeps the already-correct 95% of the code
 * completely untouched.
 */
#include "usb_device_config.h"
#include "usb.h"
#include "usb_device.h"

#include "usb_device_class.h"
#include "usb_device_hid.h"
#include "usb_device_ch9.h"
#include "usb_device_descriptor.h"
#include "gamepad.h"

#include "fsl_device_registers.h"
#include "clock_config.h"
#include "board.h"
#include "fsl_debug_console.h"

#include <stdio.h>
#include <stdlib.h>
#if (defined(FSL_FEATURE_SOC_SYSMPU_COUNT) && (FSL_FEATURE_SOC_SYSMPU_COUNT > 0U))
#include "fsl_sysmpu.h"
#endif /* FSL_FEATURE_SOC_SYSMPU_COUNT */
#if defined(USB_DEVICE_CONFIG_EHCI) && (USB_DEVICE_CONFIG_EHCI > 0U)
#include "usb_phy.h"
#endif

#include "pin_mux.h"
#include "fsl_i2c.h"
#include "fsl_gpio.h"
#include "fsl_tsi_v4.h"
/*******************************************************************************
 * Definitions
 ******************************************************************************/
/* USB clock source and frequency*/
#define USB_FS_CLK_SRC kCLOCK_UsbSrcPll0
#define USB_FS_CLK_FREQ CLOCK_GetFreq(kCLOCK_PllFllSelClk)

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
void BOARD_InitHardware(void);
#if (defined(USB_DEVICE_CONFIG_LPCIP3511HS) && (USB_DEVICE_CONFIG_LPCIP3511HS > 0U))
void USB_DeviceHsPhyChirpIssueWorkaround(void);
void USB_DeviceDisconnected(void);
#endif

static usb_status_t USB_DeviceHidGamepadAction(void);
static usb_status_t USB_DeviceHidGamepadCallback(class_handle_t handle, uint32_t event, void *param);
static usb_status_t USB_DeviceCallback(usb_device_handle handle, uint32_t event, void *param);
static void USB_DeviceApplicationInit(void);

/*******************************************************************************
 * Variables
 ******************************************************************************/

/*
 * WHAT: The USB-visible report buffer and this device's overall state
 * struct.
 * WHY: USB_DATA_ALIGNMENT and USB_GLOBAL are SDK macros ensuring this
 * buffer sits in memory this chip's USB hardware can actually DMA to/from
 * directly; g_UsbDeviceHidGamepad.buffer (set in
 * USB_DeviceApplicationInit) points at this same array, so
 * USB_DeviceHidGamepadAction writes reports straight into USB-ready
 * memory.
 */
USB_GLOBAL USB_DATA_ALIGNMENT static uint8_t s_GamepadBuffer[USB_HID_GAMEPAD_REPORT_LENGTH];
usb_hid_gamepad_struct_t g_UsbDeviceHidGamepad;

extern usb_device_class_struct_t g_UsbDeviceHidGamepadConfig;

#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    ((defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U)) ||        \
     (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U)))
usb_device_dcd_charging_time_t g_UsbDeviceDcdTimingConfig;
#endif

/* Set class configurations */
usb_device_class_config_struct_t g_UsbDeviceHidConfig[1] = {{
    USB_DeviceHidGamepadCallback, /* HID gamepad class callback pointer */
    (class_handle_t)NULL,       /* The HID class handle, This field is set by USB_DeviceClassInit */
    &g_UsbDeviceHidGamepadConfig, /* The HID gamepad configuration, including class code, subcode, and protocol, class type,
                           transfer type, endpoint address, max packet size, etc.*/
}};

/* Set class configuration list */
usb_device_class_config_list_struct_t g_UsbDeviceHidConfigList = {
    g_UsbDeviceHidConfig, /* Class configurations */
    USB_DeviceCallback,   /* Device callback pointer */
    1U,                   /* Class count */
};

/*******************************************************************************
 * Code
 ******************************************************************************/

/*
 * ---------------- Sensors: accelerometer (I2C0), SW1 button (GPIO), and
 * the touch slider (TSI0), all reused verbatim from P1. See the manual,
 * Section 9, for the mg-to-axis scaling this function performs. ----------------
 */
static uint8_t g_accelAddr = 0U;
static i2c_master_transfer_t g_accelXfer;
static tsi_calibration_data_t g_tsiBaseline;

/* Same I2C register read/write shape as P1's accelerometer demo and
   P4-A's command handlers; see those files for the full explanation. */
static bool AccelReadRegs(uint8_t reg, uint8_t *dst, uint32_t count)
{
    g_accelXfer.slaveAddress = g_accelAddr;
    g_accelXfer.direction = kI2C_Read;
    g_accelXfer.subaddress = reg;
    g_accelXfer.subaddressSize = 1U;
    g_accelXfer.data = dst;
    g_accelXfer.dataSize = count;
    g_accelXfer.flags = kI2C_TransferDefaultFlag;
    return I2C_MasterTransferBlocking(I2C0, &g_accelXfer) == kStatus_Success;
}

static bool AccelWriteReg(uint8_t reg, uint8_t value)
{
    uint8_t buf[1];
    buf[0] = value;
    g_accelXfer.slaveAddress = g_accelAddr;
    g_accelXfer.direction = kI2C_Write;
    g_accelXfer.subaddress = reg;
    g_accelXfer.subaddressSize = 1U;
    g_accelXfer.data = buf;
    g_accelXfer.dataSize = 1U;
    g_accelXfer.flags = kI2C_TransferDefaultFlag;
    return I2C_MasterTransferBlocking(I2C0, &g_accelXfer) == kStatus_Success;
}

/*
 * WHAT: One-time setup for all three input sources this gamepad reads:
 * the accelerometer (both axes), SW1 (button 1), and the touch slider
 * (button 2).
 * HOW: Accelerometer probing/configuration is the same probe-then-
 * standby-range-active sequence as P1/P4-A; SW1 is configured as a plain
 * digital input; the touch slider is initialized and calibrated exactly
 * as in P1's touch demo, but only used as a simple threshold button here
 * (button 2), not a continuous slider position.
 * WHY: Reusing three already-verified P1 peripheral setups, rather than
 * writing new ones, is deliberate: this project's actual new work is
 * turning those readings into a valid USB HID report, not re-solving I2C
 * or TSI configuration a third time.
 */
static void InitGamepadSensors(void)
{
    static const uint8_t kAccelAddresses[] = {0x1CU, 0x1DU, 0x1EU, 0x1FU};
    i2c_master_config_t masterConfig;
    gpio_pin_config_t swConfig;
    tsi_config_t tsiConfig;
    uint32_t i;

    /* Accelerometer, I2C0. */
    I2C_MasterGetDefaultConfig(&masterConfig);
    masterConfig.baudRate_Bps = 100000U;
    I2C_MasterInit(I2C0, &masterConfig, CLOCK_GetFreq(I2C0_CLK_SRC));
    for (i = 0U; i < sizeof(kAccelAddresses); i++)
    {
        uint8_t whoAmI = 0U;
        g_accelAddr = kAccelAddresses[i];
        if (AccelReadRegs(0x0DU, &whoAmI, 1U) && (whoAmI == 0xC7U))
        {
            break;
        }
        g_accelAddr = 0U;
    }
    if (g_accelAddr != 0U)
    {
        AccelWriteReg(0x2AU, 0x00U);
        AccelWriteReg(0x0EU, 0x01U); /* +/-4g, 0.488 mg/LSB */
        AccelWriteReg(0x2AU, 0x0DU);
    }

    /* SW1 push button = button 1. */
    swConfig.pinDirection = kGPIO_DigitalInput;
    swConfig.outputLogic = 0U;
    GPIO_PinInit(BOARD_SW1_GPIO, BOARD_SW1_GPIO_PIN, &swConfig);

    /* Touch slider (one electrode is enough for a simple threshold button) = button 2. */
    TSI_GetNormalModeDefaultConfig(&tsiConfig);
    TSI_Init(TSI0, &tsiConfig);
    TSI_EnableModule(TSI0, true);
    TSI_Calibrate(TSI0, &g_tsiBaseline);
}

/*
 * WHAT: Reads one accelerometer axis (X or Y, selected by which MSB
 * register is passed in) and converts it to milli-g.
 * HOW: Reads 2 bytes starting at msbReg, unpacks the 14-bit-in-16-bit value
 * (same shift-by-2 unpacking as P1), then scales by 488/1000 for this
 * chip's 0.488 mg/count sensitivity at +/-4g range.
 * WHY: Factored out as its own function (rather than inlined twice) since
 * USB_DeviceHidGamepadAction below needs the identical conversion for both
 * X and Y, just starting at a different register.
 */
static int16_t ReadAccelAxisMg(uint8_t msbReg)
{
    uint8_t raw[2];
    int16_t rawCounts;
    if ((g_accelAddr == 0U) || !AccelReadRegs(msbReg, raw, 2U))
    {
        return 0;
    }
    rawCounts = (int16_t)((uint16_t)(raw[0] << 8) | raw[1]) / 4; /* 14-bit left-justified, see P1 Section 12 */
    return (int16_t)((int32_t)rawCounts * 488 / 1000);
}

/* Scales a milli-g reading to the report's -127..127 axis range. +/-1000 mg
   (roughly a 45-degree tilt) maps to full deflection; anything beyond that
   clamps rather than wrapping, so a hard tilt reads as "fully pushed," not
   as a nonsense value. */
/*
 * WHAT: Converts a milli-g tilt reading into the signed byte range
 * (-127..127) a USB HID joystick axis report expects.
 * HOW: Scales mg linearly by 127/1000, then clamps the result to the
 * -127..127 range instead of letting it overflow or wrap.
 * WHY: The clamp is the important line here, not the scaling: without it,
 * a hard tilt beyond +/-1000 mg would produce a scaled value outside the
 * int8_t range, and the cast to (int8_t) in
 * USB_DeviceHidGamepadAction below would silently wrap it into a
 * nonsensical, possibly opposite-signed value. Clamping first guarantees
 * "tilted hard" always reads as "fully pushed to one side," the behavior a
 * host game or application actually expects from a joystick axis.
 */
static int8_t ScaleMgToAxis(int16_t mg)
{
    int32_t scaled = ((int32_t)mg * 127) / 1000;
    if (scaled > 127)
    {
        scaled = 127;
    }
    if (scaled < -127)
    {
        scaled = -127;
    }
    return (int8_t)scaled;
}

/*
 * WHAT: Reads the touch slider's electrode 1 and reports whether it's
 * currently being touched.
 * HOW: Same software-triggered polling TSI read as P1's demo, then
 * compares the live counter against the calibrated baseline plus a fixed
 * threshold.
 * WHY: Reused as a simple boolean button here, not the continuous 0-100
 * slider position P1's dashboard computed: a gamepad button only needs a
 * yes/no touch decision, so the extra math P1 does to combine two
 * electrodes into a position isn't needed for this use.
 */
static bool ReadTouchButton(void)
{
    uint16_t counter;
    int32_t delta;

    TSI_SetMeasuredChannelNumber(TSI0, BOARD_TSI_ELECTRODE_1);
    TSI_StartSoftwareTrigger(TSI0);
    while (0U == (TSI_GetStatusFlags(TSI0) & kTSI_EndOfScanFlag))
    {
    }
    counter = TSI_GetCounter(TSI0);
    TSI_ClearStatusFlags(TSI0, kTSI_EndOfScanFlag);

    delta = (int32_t)counter - (int32_t)g_tsiBaseline.calibratedData[BOARD_TSI_ELECTRODE_1];
    return delta > 100; /* same kind of noise-floor threshold P1's touch slider work used */
}

/* Builds one gamepad report from live sensor readings and sends it. Called
   once to kick off the first report, and then again every time the
   previous one finishes sending (Section 10 of the manual explains why
   that pattern needs no timer of its own). */
/*
 * WHAT: The core of this whole project: reads every sensor once, packs the
 * result into the 3-byte HID report format, and hands it to the USB stack
 * to transmit.
 * HOW: Reads both accelerometer axes and both buttons, scales the axes via
 * ScaleMgToAxis, packs the two button booleans into individual bits of
 * buffer[2] (bit 0 = SW1, bit 1 = touch), then calls USB_DeviceHidSend to
 * queue the report on the IN endpoint.
 * WHY: This function is called from USB_DeviceHidGamepadCallback's
 * kUSB_DeviceHidEventSendResponse case (further down), i.e. every time the
 * PREVIOUS report finishes transmitting, this immediately builds and sends
 * the next one. That self-sustaining chain (send triggers a callback,
 * which triggers the next send) is what gives the host a continuous stream
 * of fresh sensor data with no polling timer of its own needed on the
 * firmware side; see the manual, Section 10, for the full reasoning.
 */
static usb_status_t USB_DeviceHidGamepadAction(void)
{
    int16_t xMg = ReadAccelAxisMg(0x01U); /* OUT_X_MSB */
    int16_t yMg = ReadAccelAxisMg(0x03U); /* OUT_Y_MSB */
    bool button1 = (0U == GPIO_ReadPinInput(BOARD_SW1_GPIO, BOARD_SW1_GPIO_PIN)); /* active-low */
    bool button2 = ReadTouchButton();

    g_UsbDeviceHidGamepad.buffer[0] = (uint8_t)ScaleMgToAxis(xMg);
    g_UsbDeviceHidGamepad.buffer[1] = (uint8_t)ScaleMgToAxis(yMg);
    g_UsbDeviceHidGamepad.buffer[2] = (uint8_t)((button1 ? 0x01U : 0U) | (button2 ? 0x02U : 0U));

    return USB_DeviceHidSend(g_UsbDeviceHidGamepad.hidHandle, USB_HID_GAMEPAD_ENDPOINT_IN, g_UsbDeviceHidGamepad.buffer,
                             USB_HID_GAMEPAD_REPORT_LENGTH);
}

/*
 * ==================== USB HID class stack plumbing below ====================
 * Everything from here to end of file is standard USB HID device-class
 * machinery: handling the class-level and device-level events the USB
 * stack raises during enumeration and operation (bus reset, get/set
 * configuration, descriptor requests, attach/detach), plus the ISR
 * wiring and application entry point every USB device on this SDK needs.
 * This is adapted essentially unchanged from NXP's own usb_device_hid_mouse
 * example (only "mouse" renamed to "gamepad" throughout), since none of it
 * is specific to being a gamepad rather than a mouse or any other simple
 * HID device; it implements the USB HID class specification itself. The
 * one place gamepad-specific behavior plugs back in is the
 * kUSB_DeviceHidEventSendResponse case below, which is what calls
 * USB_DeviceHidGamepadAction (above) to keep the report stream flowing.
 */

/* The hid class callback */
static usb_status_t USB_DeviceHidGamepadCallback(class_handle_t handle, uint32_t event, void *param)
{
    usb_status_t error = kStatus_USB_Error;
    usb_device_endpoint_callback_message_struct_t *message = (usb_device_endpoint_callback_message_struct_t *)param;

    switch (event)
    {
        case kUSB_DeviceHidEventSendResponse:
            /* Resport sent */
            if (g_UsbDeviceHidGamepad.attach)
            {
                if ((NULL != message) && (message->length == USB_UNINITIALIZED_VAL_32))
                {
                    return error;
                }
                error = USB_DeviceHidGamepadAction();
            }
            break;
        case kUSB_DeviceHidEventGetReport:
        case kUSB_DeviceHidEventSetReport:
        case kUSB_DeviceHidEventRequestReportBuffer:
            error = kStatus_USB_InvalidRequest;
            break;
        case kUSB_DeviceHidEventGetIdle:
        case kUSB_DeviceHidEventGetProtocol:
        case kUSB_DeviceHidEventSetIdle:
        case kUSB_DeviceHidEventSetProtocol:
            break;
        default:
            break;
    }

    return error;
}

/* The device callback */
static usb_status_t USB_DeviceCallback(usb_device_handle handle, uint32_t event, void *param)
{
    usb_status_t error = kStatus_USB_Error;
    uint16_t *temp16 = (uint16_t *)param;
    uint8_t *temp8 = (uint8_t *)param;

    switch (event)
    {
        case kUSB_DeviceEventBusReset:
        {
            /* USB bus reset signal detected */
            g_UsbDeviceHidGamepad.attach = 0U;
            error = kStatus_USB_Success;
#if (defined(USB_DEVICE_CONFIG_LPCIP3511HS) && (USB_DEVICE_CONFIG_LPCIP3511HS > 0U))
            /* The work-around is used to fix the HS device Chirping issue.
             * Please refer to the implementation for the detail information.
             */
            USB_DeviceHsPhyChirpIssueWorkaround();
#endif

#if (defined(USB_DEVICE_CONFIG_EHCI) && (USB_DEVICE_CONFIG_EHCI > 0U)) || \
    (defined(USB_DEVICE_CONFIG_LPCIP3511HS) && (USB_DEVICE_CONFIG_LPCIP3511HS > 0U))
            /* Get USB speed to configure the device, including max packet size and interval of the endpoints. */
            if (kStatus_USB_Success == USB_DeviceClassGetSpeed(CONTROLLER_ID, &g_UsbDeviceHidGamepad.speed))
            {
                USB_DeviceSetSpeed(handle, g_UsbDeviceHidGamepad.speed);
            }
#endif
        }
        break;
#if (defined(USB_DEVICE_CONFIG_DETACH_ENABLE) && (USB_DEVICE_CONFIG_DETACH_ENABLE > 0U))
        case kUSB_DeviceEventAttach:
        {
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    ((defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U)) ||        \
     (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U)))
            g_UsbDeviceHidGamepad.vReginInterruptDetected = 1;
            g_UsbDeviceHidGamepad.vbusValid = 1;
#else
            usb_echo("USB device attached.\r\n");

#if (defined(USB_DEVICE_CONFIG_LPCIP3511HS) && (USB_DEVICE_CONFIG_LPCIP3511HS > 0U)) || \
    (defined(USB_DEVICE_CONFIG_LPCIP3511FS) && (USB_DEVICE_CONFIG_LPCIP3511FS > 0U))
#else
            USB_DeviceRun(g_UsbDeviceHidGamepad.deviceHandle);
#endif

#endif
        }
        break;
        case kUSB_DeviceEventDetach:
        {
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    ((defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U)) ||        \
     (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U)))
            g_UsbDeviceHidGamepad.vReginInterruptDetected = 1;
            g_UsbDeviceHidGamepad.vbusValid = 0;
            g_UsbDeviceHidGamepad.attach = 0;
#else
            usb_echo("USB device detached.\r\n");
            g_UsbDeviceHidGamepad.attach = 0;

#if (defined(USB_DEVICE_CONFIG_LPCIP3511HS) && (USB_DEVICE_CONFIG_LPCIP3511HS > 0U)) || \
    (defined(USB_DEVICE_CONFIG_LPCIP3511FS) && (USB_DEVICE_CONFIG_LPCIP3511FS > 0U))

#if (defined(USB_DEVICE_CONFIG_LPCIP3511HS) && (USB_DEVICE_CONFIG_LPCIP3511HS > 0U))
            USB_DeviceDisconnected();
#endif

#else
            USB_DeviceStop(g_UsbDeviceHidGamepad.deviceHandle);
#endif

#endif
        }
        break;
#endif
        case kUSB_DeviceEventSetConfiguration:
            if (param)
            {
                /* Set device configuration request */
                g_UsbDeviceHidGamepad.attach = 1U;
                g_UsbDeviceHidGamepad.currentConfiguration = *temp8;
                if (USB_HID_GAMEPAD_CONFIGURE_INDEX == (*temp8))
                {
                    error = USB_DeviceHidGamepadAction();
                }
            }
            break;
        case kUSB_DeviceEventSetInterface:
            if (g_UsbDeviceHidGamepad.attach)
            {
                /* Set device interface request */
                uint8_t interface = (uint8_t)((*temp16 & 0xFF00U) >> 0x08U);
                uint8_t alternateSetting = (uint8_t)(*temp16 & 0x00FFU);
                if (interface < USB_HID_GAMEPAD_INTERFACE_COUNT)
                {
                    g_UsbDeviceHidGamepad.currentInterfaceAlternateSetting[interface] = alternateSetting;
                    if (alternateSetting == 0U)
                    {
                        error = USB_DeviceHidGamepadAction();
                    }
                }
            }
            break;
        case kUSB_DeviceEventGetConfiguration:
            if (param)
            {
                /* Get current configuration request */
                *temp8 = g_UsbDeviceHidGamepad.currentConfiguration;
                error = kStatus_USB_Success;
            }
            break;
        case kUSB_DeviceEventGetInterface:
            if (param)
            {
                /* Get current alternate setting of the interface request */
                uint8_t interface = (uint8_t)((*temp16 & 0xFF00U) >> 0x08U);
                if (interface < USB_HID_GAMEPAD_INTERFACE_COUNT)
                {
                    *temp16 = (*temp16 & 0xFF00U) | g_UsbDeviceHidGamepad.currentInterfaceAlternateSetting[interface];
                    error = kStatus_USB_Success;
                }
                else
                {
                    error = kStatus_USB_InvalidRequest;
                }
            }
            break;
        case kUSB_DeviceEventGetDeviceDescriptor:
            if (param)
            {
                /* Get device descriptor request */
                error = USB_DeviceGetDeviceDescriptor(handle, (usb_device_get_device_descriptor_struct_t *)param);
            }
            break;
        case kUSB_DeviceEventGetConfigurationDescriptor:
            if (param)
            {
                /* Get device configuration descriptor request */
                error = USB_DeviceGetConfigurationDescriptor(handle,
                                                             (usb_device_get_configuration_descriptor_struct_t *)param);
            }
            break;
        case kUSB_DeviceEventGetStringDescriptor:
            if (param)
            {
                /* Get device string descriptor request */
                error = USB_DeviceGetStringDescriptor(handle, (usb_device_get_string_descriptor_struct_t *)param);
            }
            break;
        case kUSB_DeviceEventGetHidDescriptor:
            if (param)
            {
                /* Get hid descriptor request */
                error = USB_DeviceGetHidDescriptor(handle, (usb_device_get_hid_descriptor_struct_t *)param);
            }
            break;
        case kUSB_DeviceEventGetHidReportDescriptor:
            if (param)
            {
                /* Get hid report descriptor request */
                error =
                    USB_DeviceGetHidReportDescriptor(handle, (usb_device_get_hid_report_descriptor_struct_t *)param);
            }
            break;
        case kUSB_DeviceEventGetHidPhysicalDescriptor:
            if (param)
            {
                /* Get hid physical descriptor request */
                error = USB_DeviceGetHidPhysicalDescriptor(handle,
                                                           (usb_device_get_hid_physical_descriptor_struct_t *)param);
            }
            break;
#if (defined(USB_DEVICE_CONFIG_USB20_TEST_MODE) && (USB_DEVICE_CONFIG_USB20_TEST_MODE > 0U))
        case kUSB_DeviceEventGetDeviceQualifierDescriptor:
            if (param)
            {
                /* Get device descriptor request */
                error = USB_DeviceGetDeviceQualifierDescriptor(
                    handle, (usb_device_get_device_qualifier_descriptor_struct_t *)param);
            }
            break;
#endif
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    ((defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U)) ||        \
     (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U)))
        case kUSB_DeviceEventDcdTimeOut:
            if (g_UsbDeviceHidGamepad.dcdDevStatus == kUSB_DeviceDCDDevStatusVBUSDetect)
            {
                g_UsbDeviceHidGamepad.dcdDevStatus = kUSB_DeviceDCDDevStatusTimeOut;
            }
            break;
        case kUSB_DeviceEventDcdUnknownType:
            if (g_UsbDeviceHidGamepad.dcdDevStatus == kUSB_DeviceDCDDevStatusVBUSDetect)
            {
                g_UsbDeviceHidGamepad.dcdDevStatus = kUSB_DeviceDCDDevStatusUnknownType;
            }
            break;
        case kUSB_DeviceEventSDPDetected:
            if (g_UsbDeviceHidGamepad.dcdDevStatus == kUSB_DeviceDCDDevStatusVBUSDetect)
            {
                g_UsbDeviceHidGamepad.dcdPortType = kUSB_DeviceDCDPortTypeSDP;
                g_UsbDeviceHidGamepad.dcdDevStatus = kUSB_DeviceDCDDevStatusDetectFinish;
            }
            break;
        case kUSB_DeviceEventChargingPortDetected:
            if (g_UsbDeviceHidGamepad.dcdDevStatus == kUSB_DeviceDCDDevStatusVBUSDetect)
            {
                g_UsbDeviceHidGamepad.dcdDevStatus = kUSB_DeviceDCDDevStatusChargingPortDetect;
            }
            break;
        case kUSB_DeviceEventChargingHostDetected:
            if (g_UsbDeviceHidGamepad.dcdDevStatus == kUSB_DeviceDCDDevStatusVBUSDetect)
            {
                g_UsbDeviceHidGamepad.dcdDevStatus = kUSB_DeviceDCDDevStatusDetectFinish;
                g_UsbDeviceHidGamepad.dcdPortType = kUSB_DeviceDCDPortTypeCDP;
            }
            break;
        case kUSB_DeviceEventDedicatedChargerDetected:
            if (g_UsbDeviceHidGamepad.dcdDevStatus == kUSB_DeviceDCDDevStatusVBUSDetect)
            {
                g_UsbDeviceHidGamepad.dcdDevStatus = kUSB_DeviceDCDDevStatusDetectFinish;
                g_UsbDeviceHidGamepad.dcdPortType = kUSB_DeviceDCDPortTypeDCP;
            }
            break;
#endif
        default:
            break;
    }

    return error;
}

/* ---- ISR wiring: the SDK compiles in only the branch matching this
   board's actual USB controller (KHCI for the KL26Z); each handler just
   forwards the interrupt into the USB stack's own ISR function. ---- */
#if defined(USB_DEVICE_CONFIG_EHCI) && (USB_DEVICE_CONFIG_EHCI > 0U)
void USBHS_IRQHandler(void)
{
    USB_DeviceEhciIsrFunction(g_UsbDeviceHidGamepad.deviceHandle);
}
#if defined(USB_DEVICE_CONFIG_EHCI) && (USB_DEVICE_CONFIG_EHCI > 1U)
#if defined(FSL_FEATURE_SOC_USBNC_COUNT) && (FSL_FEATURE_SOC_USBNC_COUNT > 1U)
void USB1_IRQHandler(void)
{
    USB_DeviceEhciIsrFunction(g_UsbDeviceHidGamepad.deviceHandle);
}
#endif
#endif
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U))
void USBHSDCD_IRQHandler(void)
{
    USB_DeviceDcdHSIsrFunction(g_UsbDeviceHidGamepad.deviceHandle);
}
#endif
#endif
#if defined(USB_DEVICE_CONFIG_KHCI) && (USB_DEVICE_CONFIG_KHCI > 0U)
void USB0_IRQHandler(void)
{
    USB_DeviceKhciIsrFunction(g_UsbDeviceHidGamepad.deviceHandle);
}
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    (defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U))
void USBDCD_IRQHandler(void)
{
    USB_DeviceDcdIsrFunction(g_UsbDeviceHidGamepad.deviceHandle);
}
#endif
#endif
#if defined(USB_DEVICE_CONFIG_LPCIP3511FS) && (USB_DEVICE_CONFIG_LPCIP3511FS > 0U)
void USB0_IRQHandler(void)
{
    USB_DeviceLpcIp3511IsrFunction(g_UsbDeviceHidGamepad.deviceHandle);
}
#endif
#if defined(USB_DEVICE_CONFIG_LPCIP3511HS) && (USB_DEVICE_CONFIG_LPCIP3511HS > 0U)
void USB1_IRQHandler(void)
{
    USB_DeviceLpcIp3511IsrFunction(g_UsbDeviceHidGamepad.deviceHandle);
}
#endif

/*
 * WHAT: One-time bring-up of the USB hardware/clocks/stack, this board's
 * sensors, and the HID class driver, ending with the device actually
 * starting to advertise itself on the bus.
 * WHY: This is standard USB_DeviceClassInit/USB_DeviceRun boilerplate the
 * SDK requires for any HID device; the one project-specific line is the
 * InitGamepadSensors() call inserted into the middle of it, right where
 * NXP's original mouse example would have initialized its own input
 * source.
 */
static void USB_DeviceApplicationInit(void)
{
    uint8_t irqNumber;
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    ((defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U)) ||        \
     (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U)))
    uint8_t dcdIrqNumber;
#endif
#if defined(USB_DEVICE_CONFIG_EHCI) && (USB_DEVICE_CONFIG_EHCI > 0U)
    uint8_t usbDeviceEhciIrq[] = USBHS_IRQS;
    irqNumber = usbDeviceEhciIrq[CONTROLLER_ID - kUSB_ControllerEhci0];

#if defined(USB_DEVICE_CONFIG_EHCI) && (USB_DEVICE_CONFIG_EHCI > 1U)
    if (CONTROLLER_ID == kUSB_ControllerEhci0)
    {
        CLOCK_EnableUsbhs0PhyPllClock(USB_HS_PHY_CLK_SRC, USB_HS_PHY_CLK_FREQ);
        CLOCK_EnableUsbhs0Clock(USB_HS_CLK_SRC, USB_HS_CLK_FREQ);
    }
    else
    {
        CLOCK_EnableUsbhs1PhyPllClock(USB_HS_PHY_CLK_SRC, USB_HS_PHY_CLK_FREQ);
        CLOCK_EnableUsbhs1Clock(USB_HS_CLK_SRC, USB_HS_CLK_FREQ);
    }
#else
    CLOCK_EnableUsbhs0PhyPllClock(USB_HS_PHY_CLK_SRC, USB_HS_PHY_CLK_FREQ);
    CLOCK_EnableUsbhs0Clock(USB_HS_CLK_SRC, USB_HS_CLK_FREQ);
#endif

    USB_EhciPhyInit(CONTROLLER_ID, BOARD_XTAL0_CLK_HZ);
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U))
    uint8_t usbDeviceDcdIrq[] = USBHSDCD_IRQS;
    dcdIrqNumber = usbDeviceDcdIrq[CONTROLLER_ID - kUSB_ControllerEhci0];
#endif
#endif
#if defined(USB_DEVICE_CONFIG_KHCI) && (USB_DEVICE_CONFIG_KHCI > 0U)
    uint8_t usbDeviceKhciIrq[] = USB_IRQS;
    irqNumber = usbDeviceKhciIrq[CONTROLLER_ID - kUSB_ControllerKhci0];
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    (defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U))
    uint8_t usbDeviceDcdIrq[] = USBDCD_IRQS;
    dcdIrqNumber = usbDeviceDcdIrq[CONTROLLER_ID - kUSB_ControllerKhci0];
#endif

    SystemCoreClockUpdate();

    CLOCK_EnableUsbfs0Clock(USB_FS_CLK_SRC, USB_FS_CLK_FREQ);
#endif

#if defined(USB_DEVICE_CONFIG_LPCIP3511FS) && (USB_DEVICE_CONFIG_LPCIP3511FS > 0U)
    uint8_t usbDeviceIP3511Irq[] = USB_IRQS;
    irqNumber = usbDeviceIP3511Irq[CONTROLLER_ID - kUSB_ControllerLpcIp3511Fs0];
    /* enable USB IP clock */
    CLOCK_EnableUsbfs0DeviceClock(USB_FS_CLK_SRC, USB_FS_CLK_FREQ);
#endif

#if defined(USB_DEVICE_CONFIG_LPCIP3511HS) && (USB_DEVICE_CONFIG_LPCIP3511HS > 0U)
    uint8_t usbDeviceIP3511Irq[] = USBHSD_IRQS;
    irqNumber = usbDeviceIP3511Irq[CONTROLLER_ID - kUSB_ControllerLpcIp3511Hs0];
    /* enable USB IP clock */
    CLOCK_EnableUsbhs0DeviceClock(USB_HS_CLK_SRC, USB_HS_CLK_FREQ);
#endif

#if (((defined(USB_DEVICE_CONFIG_LPCIP3511FS)) && (USB_DEVICE_CONFIG_LPCIP3511FS > 0U)) || \
     ((defined(USB_DEVICE_CONFIG_LPCIP3511HS)) && (USB_DEVICE_CONFIG_LPCIP3511HS > 0U)))
#if defined(FSL_FEATURE_USBHSD_USB_RAM) && (FSL_FEATURE_USBHSD_USB_RAM)
    for (int i = 0; i < FSL_FEATURE_USBHSD_USB_RAM; i++)
    {
        ((uint8_t *)FSL_FEATURE_USBHSD_USB_RAM_BASE_ADDRESS)[i] = 0x00U;
    }
#endif
#endif

#if (defined(FSL_FEATURE_SOC_SYSMPU_COUNT) && (FSL_FEATURE_SOC_SYSMPU_COUNT > 0U))
    SYSMPU_Enable(SYSMPU, 0);
#endif /* FSL_FEATURE_SOC_SYSMPU_COUNT */

/*
 * If the SOC has USB KHCI dedicated RAM, the RAM memory needs to be clear after
 * the KHCI clock is enabled. When the demo uses USB EHCI IP, the USB KHCI dedicated
 * RAM can not be used and the memory can't be accessed.
 */
#if (defined(FSL_FEATURE_USB_KHCI_USB_RAM) && (FSL_FEATURE_USB_KHCI_USB_RAM > 0U))
#if (defined(FSL_FEATURE_USB_KHCI_USB_RAM_BASE_ADDRESS) && (FSL_FEATURE_USB_KHCI_USB_RAM_BASE_ADDRESS > 0U))
    for (int i = 0; i < FSL_FEATURE_USB_KHCI_USB_RAM; i++)
    {
        ((uint8_t *)FSL_FEATURE_USB_KHCI_USB_RAM_BASE_ADDRESS)[i] = 0x00U;
    }
#endif /* FSL_FEATURE_USB_KHCI_USB_RAM_BASE_ADDRESS */
#endif /* FSL_FEATURE_USB_KHCI_USB_RAM */

    /* Set HID gamepad to default state */
    g_UsbDeviceHidGamepad.speed = USB_SPEED_FULL;
    g_UsbDeviceHidGamepad.attach = 0U;
    g_UsbDeviceHidGamepad.hidHandle = (class_handle_t)NULL;
    g_UsbDeviceHidGamepad.deviceHandle = NULL;
    g_UsbDeviceHidGamepad.buffer = s_GamepadBuffer;

    /* This is the one line in this whole function that's gamepad-specific:
       bring up the accelerometer, button, and touch slider before the USB
       stack can possibly ask for the first report. */
    InitGamepadSensors();

#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    ((defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U)) ||        \
     (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U)))
    g_UsbDeviceHidGamepad.dcdDevStatus = kUSB_DeviceDCDDevStatusDetached;

    g_UsbDeviceDcdTimingConfig.dcdSeqInitTime = USB_DEVICE_DCD_SEQ_INIT_TIME;
    g_UsbDeviceDcdTimingConfig.dcdDbncTime = USB_DEVICE_DCD_DBNC_MSEC;
    g_UsbDeviceDcdTimingConfig.dcdDpSrcOnTime = USB_DEVICE_DCD_VDPSRC_ON_MSEC;
    g_UsbDeviceDcdTimingConfig.dcdTimeWaitAfterPrD = USB_DEVICE_DCD_TIME_WAIT_AFTER_PRI_DETECTION;
    g_UsbDeviceDcdTimingConfig.dcdTimeDMSrcOn = USB_DEVICE_DCD_TIME_DM_SRC_ON;
#endif

    /* Initialize the usb stack and class drivers */
    if (kStatus_USB_Success !=
        USB_DeviceClassInit(CONTROLLER_ID, &g_UsbDeviceHidConfigList, &g_UsbDeviceHidGamepad.deviceHandle))
    {
        usb_echo("USB device gamepad failed\r\n");
        return;
    }
    else
    {
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    ((defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U)) ||        \
     (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U)))
        usb_echo("USB device DCD + HID gamepad demo\r\n");
#else
        usb_echo("USB device HID gamepad demo\r\n");
#endif
        /* Get the HID gamepad class handle */
        g_UsbDeviceHidGamepad.hidHandle = g_UsbDeviceHidConfigList.config->classHandle;
    }
#if (defined(USB_DEVICE_CONFIG_EHCI) && (USB_DEVICE_CONFIG_EHCI > 0U)) &&                     \
    (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U))
    volatile uint32_t i = 0;
    for (i = 0; i < 800000; ++i)
    {
        __asm("NOP"); /* delay */
    }
    if (USB_DeviceGetAttachStatus(g_UsbDeviceHidGamepad.deviceHandle) == kStatus_USB_EHCIAttached)
    {
        g_UsbDeviceHidGamepad.dcdDevStatus = kUSB_DeviceDCDDevStatusAttached;
    }
#endif

/* Install isr, set priority, and enable IRQ. */
#if defined(__GIC_PRIO_BITS)
    GIC_SetPriority((IRQn_Type)irqNumber, USB_DEVICE_INTERRUPT_PRIORITY);
#else
    NVIC_SetPriority((IRQn_Type)irqNumber, USB_DEVICE_INTERRUPT_PRIORITY);
#endif
    EnableIRQ((IRQn_Type)irqNumber);

#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    ((defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U)) ||        \
     (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U)))
    /* Install isr, set priority, and enable IRQ. */
    NVIC_SetPriority((IRQn_Type)dcdIrqNumber, USB_DEVICE_INTERRUPT_PRIORITY);
    EnableIRQ((IRQn_Type)dcdIrqNumber);
#else
    /* Start USB device HID gamepad */
    USB_DeviceRun(g_UsbDeviceHidGamepad.deviceHandle);
#endif
}

/*!
 * @brief Application task function.
 *
 * This function runs the task for application.
 *
 * @return None.
 */
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    ((defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U)) ||        \
     (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U)))
void USB_DeviceAppTask(void *parameter)
{
    usb_hid_gamepad_struct_t *usbDeviceHidDcd = (usb_hid_gamepad_struct_t *)parameter;

    if (usbDeviceHidDcd->vReginInterruptDetected)
    {
        usbDeviceHidDcd->vReginInterruptDetected = 0;
        if (usbDeviceHidDcd->vbusValid)
        {
            usb_echo("USB device attached.\r\n");
            USB_DeviceDcdInitModule(usbDeviceHidDcd->deviceHandle, &g_UsbDeviceDcdTimingConfig);
            usbDeviceHidDcd->dcdDevStatus = kUSB_DeviceDCDDevStatusVBUSDetect;
        }
        else
        {
            usb_echo("USB device detached.\r\n");
            USB_DeviceDcdDeinitModule(usbDeviceHidDcd->deviceHandle);
            USB_DeviceStop(usbDeviceHidDcd->deviceHandle);
            usbDeviceHidDcd->dcdPortType = kUSB_DeviceDCDPortTypeNoPort;
            usbDeviceHidDcd->dcdDevStatus = kUSB_DeviceDCDDevStatusDetached;
        }
    }
    if (usbDeviceHidDcd->dcdDevStatus == kUSB_DeviceDCDDevStatusAttached)
    {
        USB_DeviceDcdInitModule(usbDeviceHidDcd->deviceHandle, &g_UsbDeviceDcdTimingConfig);
        usbDeviceHidDcd->dcdDevStatus = kUSB_DeviceDCDDevStatusVBUSDetect;
    }
    if (usbDeviceHidDcd->dcdDevStatus == kUSB_DeviceDCDDevStatusChargingPortDetect) /* This is only for BC1.1 */
    {
        USB_DeviceRun(usbDeviceHidDcd->deviceHandle);
    }
    if (usbDeviceHidDcd->dcdDevStatus == kUSB_DeviceDCDDevStatusTimeOut)
    {
        usb_echo("Timeout error.\r\n");
        usbDeviceHidDcd->dcdDevStatus = kUSB_DeviceDCDDevStatusComplete;
    }
    if (usbDeviceHidDcd->dcdDevStatus == kUSB_DeviceDCDDevStatusUnknownType)
    {
        usb_echo("Unknown port type.\r\n");
        usbDeviceHidDcd->dcdDevStatus = kUSB_DeviceDCDDevStatusComplete;
    }
    if (usbDeviceHidDcd->dcdDevStatus == kUSB_DeviceDCDDevStatusDetectFinish)
    {
        if (usbDeviceHidDcd->dcdPortType == kUSB_DeviceDCDPortTypeSDP)
        {
            usb_echo("The device has been connected to a facility which is SDP(Standard Downstream Port).\r\n");
            USB_DeviceRun(usbDeviceHidDcd->deviceHandle); /* If the facility attached is SDP, start enumeration */
        }
        else if (usbDeviceHidDcd->dcdPortType == kUSB_DeviceDCDPortTypeCDP)
        {
            usb_echo("The device has been connected to a facility which is CDP(Charging Downstream Port).\r\n");
            USB_DeviceRun(usbDeviceHidDcd->deviceHandle); /* If the facility attached is CDP, start enumeration */
        }
        else if (usbDeviceHidDcd->dcdPortType == kUSB_DeviceDCDPortTypeDCP)
        {
            usb_echo("The device has been connected to a facility which is DCP(Dedicated Charging Port).\r\n");
        }
        usbDeviceHidDcd->dcdDevStatus = kUSB_DeviceDCDDevStatusComplete;
    }
}
#endif

/*
 * WHAT: Program entry point: bring up the board, start the USB gamepad,
 * then service whichever USB task functions this SDK build needs.
 * WHY: Note there's no application logic of its own in this loop: once
 * USB_DeviceApplicationInit() has started the device, everything that
 * matters (reading sensors, building reports, sending them) happens
 * inside the callback chain rooted at kUSB_DeviceHidEventSendResponse,
 * not here. This loop's only job is to keep calling the SDK's own
 * task-servicing functions, exactly as NXP's original mouse example did.
 */
#if defined(__CC_ARM) || defined(__GNUC__)
int main(void)
#else
void main(void)
#endif
{
    BOARD_InitPins();
    BOARD_BootClockRUN();
    BOARD_InitDebugConsole();

    USB_DeviceApplicationInit();

    while (1U)
    {
#if USB_DEVICE_CONFIG_USE_TASK
#if defined(USB_DEVICE_CONFIG_EHCI) && (USB_DEVICE_CONFIG_EHCI > 0U)
        USB_DeviceEhciTaskFunction(g_UsbDeviceHidGamepad.deviceHandle);
#endif
#if defined(USB_DEVICE_CONFIG_KHCI) && (USB_DEVICE_CONFIG_KHCI > 0U)
        USB_DeviceKhciTaskFunction(g_UsbDeviceHidGamepad.deviceHandle);
#endif
#if defined(USB_DEVICE_CONFIG_LPCIP3511FS) && (USB_DEVICE_CONFIG_LPCIP3511FS > 0U)
        USB_DeviceLpcIp3511TaskFunction(g_UsbDeviceHidGamepad.deviceHandle);
#endif
#if defined(USB_DEVICE_CONFIG_LPCIP3511HS) && (USB_DEVICE_CONFIG_LPCIP3511HS > 0U)
        USB_DeviceLpcIp3511TaskFunction(g_UsbDeviceHidGamepad.deviceHandle);
#endif
#endif
#if (defined(USB_DEVICE_CHARGER_DETECT_ENABLE) && (USB_DEVICE_CHARGER_DETECT_ENABLE > 0U)) && \
    ((defined(FSL_FEATURE_SOC_USBDCD_COUNT) && (FSL_FEATURE_SOC_USBDCD_COUNT > 0U)) ||        \
     (defined(FSL_FEATURE_SOC_USBHSDCD_COUNT) && (FSL_FEATURE_SOC_USBHSDCD_COUNT > 0U)))
        USB_DeviceAppTask(&g_UsbDeviceHidGamepad);
#endif
    }
}
