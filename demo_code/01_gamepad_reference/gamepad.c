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

/* ==========================================================================
 *  P4B: A USB GAMEPAD, A STEP-BY-STEP LADDER
 * ==========================================================================
 *
 *  Goal: make the board show up on your computer as a real USB game
 *  controller with 2 axes and 2 buttons. Tilt the board and the axes move.
 *  Press the buttons and the buttons light up. No driver to install.
 *
 *  THIS FILE IS DIFFERENT FROM THE OTHERS, in two ways:
 *
 *  1. THE USB PART IS ALREADY ON, AND YOU DO NOT TOUCH IT. USB is complex.
 *     Everything from the line "USB HID class stack plumbing" further down
 *     is NXP's own tested code, from their usb_device_hid_mouse example,
 *     with only the word "mouse" changed to "gamepad". It handles the
 *     enumeration conversation with the computer. You are not expected to
 *     write it. Leave it alone.
 *
 *  2. THE BOARD ALREADY WORKS AS A GAMEPAD BEFORE YOU DO ANYTHING. With
 *     every step switched off, the board enumerates as a gamepad and
 *     sends a report where everything is zero: the sticks are centered and
 *     no button is pressed. Your job is to bring the sensors in, one at a
 *     time, so that the numbers in the report start to move.
 *
 *  BEFORE YOU START: SET UP YOUR PROJECT
 *
 *    USB needs NXP's whole USB software stack wired together correctly, and
 *    the plain SDK wizard does not set that up. So this project does NOT
 *    start from the wizard. Instead:
 *
 *    1. Import NXP's example: in MCUXpresso's Quickstart Panel choose
 *       "Import SDK example(s)...", and pick  usb_device_hid_mouse  (the
 *       "bm", bare-metal variant). It is a working mouse. You will turn
 *       it into a gamepad.
 *    2. In the imported project's source folder, delete mouse.c and
 *       mouse.h. Then bring in gamepad.c and gamepad.h from this
 *       demo_code folder.
 *    3. Replace these three imported files with the ones from this
 *       demo_code folder: usb_device_descriptor.c, usb_device_descriptor.h
 *       and pin_mux.c.
 *    4. Leave everything else the example came with alone.
 *
 *    The manual (P4B_3, Section 6) explains the "why". Ask a project leader
 *    if the import step is unfamiliar.
 *
 *    Only STEPS 3 and 4 below need extra driver files (I2C and touch). The
 *    imported mouse example does not include them. Those two steps say
 *    exactly what to add. Everything before them works with no extra files.
 *
 *  HOW TO USE THIS FILE
 *
 *    1. Read the STEP box. It explains the idea in plain words.
 *    2. Select ALL the grey "//" code lines under it (the whole block).
 *    3. Press  Cmd + /  (Mac)  or  Ctrl + /  (Windows)  to turn them ON.
 *    4. Build, flash, and test in your web browser (see below).
 *    5. Do the "TRY IT" exercise, then move on to the next STEP.
 *
 *  Do the steps IN ORDER. Each step is one self-contained block, so after
 *  you turn on a step the program always builds with no errors. Each box
 *  has a "NEEDS" line telling you which earlier steps must be on.
 *
 *  THE ONE RULE
 *
 *    Text inside  / * ... * /  boxes is explanation. Leave it alone.
 *    Lines starting with  //  are code that is switched off. Those are the
 *    only lines you ever turn on.
 *
 *  HOW TO SEE WHAT THE BOARD IS DOING
 *
 *    Plug the board into your computer using the SECOND USB connector (the
 *    one that is NOT the programming/SDA port). Then open a web browser
 *    and go to a gamepad tester page (for example gamepad-tester.com). The
 *    browser shows the board as a gamepad, with live bars for each axis and
 *    lights for each button. NOTE: browsers often only show a gamepad after
 *    you press a button on it once, so press SW1 or wiggle the tilt if
 *    nothing shows up.
 *
 *  HOW THIS FILE IS LAID OUT
 *
 *    PART A (STEPS 1 to 4): helper functions, one per input. Nothing
 *    changes on the board in this part. Each step just has to build.
 *
 *    PART B (STEPS 5 to 7): wires those helpers into the report that is
 *    sent to the computer, and you watch the gamepad come alive.
 *
 *  THE REPORT. Every ~10 ms the board sends the computer 3 bytes:
 *
 *      byte 0   X axis, -127 to 127
 *      byte 1   Y axis, -127 to 127
 *      byte 2   bit 0 = button 1, bit 1 = button 2, other bits unused
 *
 *    How the computer knows that those 3 bytes mean "an X axis, a Y axis
 *    and two buttons" is written in the "report descriptor" in
 *    usb_device_descriptor.c. That descriptor is the real heart of this
 *    project. The manual's Section 8 explains it byte by byte.
 * ========================================================================== */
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
#include "fsl_gpio.h"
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
 * The USB-visible report buffer and this device's overall state struct.
 * USB_DATA_ALIGNMENT and USB_GLOBAL are SDK macros ensuring this buffer
 * sits in memory this chip's USB hardware can actually DMA to/from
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

/* ==========================================================================
 *  PART A, STEP 1: BUTTON 1 (THE SW1 PUSH BUTTON)
 *
 *  CONCEPT
 *    Two small helper functions for the simplest input.
 *
 *    InitButton1  sets the SW1 pin as an INPUT (it reads a voltage, it does
 *                 not drive one). Same as P1 Demo 1.
 *    ReadButton1  returns true while the button is held down. SW1 is wired
 *                 so that pressed reads as LOW (0 volts), so we test for
 *                 "equals 0". A button that reads 0 when pressed is called
 *                 ACTIVE LOW.
 *
 *  NEEDS: nothing. Safe to flash right away. Defined, not yet used.
 *
 *  TRY IT
 *    Turn the block on and build.
 *
 *  NEXT: go to STEP 2.
 * ========================================================================== */

//void InitButton1(void)
//{
//    gpio_pin_config_t swConfig;
//
//    swConfig.pinDirection = kGPIO_DigitalInput;
//    swConfig.outputLogic = 0U;
//
//    GPIO_PinInit(BOARD_SW1_GPIO, BOARD_SW1_GPIO_PIN, &swConfig);
//}
//
//bool ReadButton1(void)
//{
//    return (0U == GPIO_ReadPinInput(BOARD_SW1_GPIO, BOARD_SW1_GPIO_PIN));
//}





/* ==========================================================================
 *  PART A, STEP 2: TURNING A TILT INTO A JOYSTICK POSITION
 *
 *  CONCEPT
 *    The accelerometer reports tilt in milli-g (thousandths of Earth's
 *    gravity): flat is about 0, tilted on its side is about +/-1000, and a
 *    hard shake can read several thousand. But the report's axis byte only
 *    holds -127 to +127. ScaleMgToAxis converts one into the other:
 *
 *      1. multiply by 127 and divide by 1000, so +/-1000 mg (roughly a 45
 *         degree tilt) becomes full deflection, +/-127
 *      2. CLAMP: anything beyond +/-127 is cut back to exactly +/-127
 *
 *    The clamp is the important line. Without it, a hard tilt would give a
 *    number outside the byte's range, and the cast to a byte would silently
 *    WRAP it around into a nonsense value, maybe even the opposite sign.
 *    The joystick would suddenly jump to the other side just when you
 *    pushed it hardest. Clamping guarantees "tilted hard" always means
 *    "pushed all the way to that side".
 *
 *    No hardware needed for this step: it is plain maths.
 *
 *  NEEDS: nothing. Safe to flash right away. Defined, not yet used.
 *
 *  TRY IT
 *    Turn the block on and build. Work these out on paper: what does
 *    ScaleMgToAxis give for 500? For 1000? For 3000? For -3000?
 *    (Answers: 63, 127, 127, -127.)
 *
 *  NEXT: go to STEP 3.
 * ========================================================================== */

//int8_t ScaleMgToAxis(int16_t mg)
//{
//    int32_t scaled = ((int32_t)mg * 127) / 1000;
//
//    if (scaled > 127)
//    {
//        scaled = 127;
//    }
//
//    if (scaled < -127)
//    {
//        scaled = -127;
//    }
//
//    return (int8_t)scaled;
//}





/* ==========================================================================
 *  PART A, STEP 3: THE ACCELEROMETER (REUSED FROM P1 DEMO 4)
 *
 *  CONCEPT
 *    Nothing new. This is the same accelerometer code as P1 Demo 4. Read
 *    that demo's boxes if any of it is unfamiliar. In short:
 *
 *      AccelReadRegs / AccelWriteReg   talk to the chip's numbered
 *                                      "mailboxes" over I2C
 *      InitAccelerometer               find the chip on one of four
 *                                      addresses, put it in standby, set
 *                                      +/- 4 g, switch it on
 *      ReadAccelAxisMg                 read ONE axis (X or Y, chosen by
 *                                      which register you pass in) and
 *                                      convert to milli-g
 *
 *    ReadAccelAxisMg is its own function because the report needs the same
 *    conversion for both X and Y, just starting at a different register.
 *
 *  !! BEFORE YOU TURN THIS ON: ADD THE I2C DRIVER TO YOUR PROJECT.
 *  !! The mouse example you imported never uses I2C, so it did not include
 *  !! the I2C driver files. Without them the build fails with errors about
 *  !! I2C_MasterInit and similar names "undefined". To add them, copy these
 *  !! two files from the SDK folder
 *  !!      SDK_2_2_0_FRDM-KL26Z/devices/MKL26Z4/drivers/
 *  !! into your project's  drivers  folder:
 *  !!      fsl_i2c.c      fsl_i2c.h
 *  !! If it still does not build, ask a project leader.
 *
 *  NEEDS: STEPS 1 and 2 already on, and the two driver files added.
 *
 *  TRY IT
 *    Turn the block on and build. If it builds, the I2C driver is in.
 *
 *  NEXT: go to STEP 4.
 * ========================================================================== */

//#include "fsl_i2c.h"
//
//uint8_t g_accelAddr = 0U;
//i2c_master_transfer_t g_accelXfer;
//
//bool AccelReadRegs(uint8_t reg, uint8_t *dst, uint32_t count)
//{
//    g_accelXfer.slaveAddress = g_accelAddr;
//    g_accelXfer.direction = kI2C_Read;
//    g_accelXfer.subaddress = reg;
//    g_accelXfer.subaddressSize = 1U;
//    g_accelXfer.data = dst;
//    g_accelXfer.dataSize = count;
//    g_accelXfer.flags = kI2C_TransferDefaultFlag;
//
//    return I2C_MasterTransferBlocking(I2C0, &g_accelXfer) == kStatus_Success;
//}
//
//bool AccelWriteReg(uint8_t reg, uint8_t value)
//{
//    uint8_t buf[1];
//
//    buf[0] = value;
//
//    g_accelXfer.slaveAddress = g_accelAddr;
//    g_accelXfer.direction = kI2C_Write;
//    g_accelXfer.subaddress = reg;
//    g_accelXfer.subaddressSize = 1U;
//    g_accelXfer.data = buf;
//    g_accelXfer.dataSize = 1U;
//    g_accelXfer.flags = kI2C_TransferDefaultFlag;
//
//    return I2C_MasterTransferBlocking(I2C0, &g_accelXfer) == kStatus_Success;
//}
//
//void InitAccelerometer(void)
//{
//    static const uint8_t kAccelAddresses[] = {0x1CU, 0x1DU, 0x1EU, 0x1FU};
//    i2c_master_config_t masterConfig;
//    uint32_t i;
//
//    I2C_MasterGetDefaultConfig(&masterConfig);
//    masterConfig.baudRate_Bps = 100000U;
//    I2C_MasterInit(I2C0, &masterConfig, CLOCK_GetFreq(I2C0_CLK_SRC));
//
//    for (i = 0U; i < sizeof(kAccelAddresses); i++)
//    {
//        uint8_t whoAmI = 0U;
//
//        g_accelAddr = kAccelAddresses[i];
//
//        if (AccelReadRegs(0x0DU, &whoAmI, 1U) && (whoAmI == 0xC7U))
//        {
//            break;
//        }
//
//        g_accelAddr = 0U;
//    }
//
//    if (g_accelAddr != 0U)
//    {
//        AccelWriteReg(0x2AU, 0x00U);
//        AccelWriteReg(0x0EU, 0x01U);
//        AccelWriteReg(0x2AU, 0x0DU);
//    }
//}
//
//int16_t ReadAccelAxisMg(uint8_t msbReg)
//{
//    uint8_t raw[2];
//    int16_t rawCounts;
//
//    if ((g_accelAddr == 0U) || !AccelReadRegs(msbReg, raw, 2U))
//    {
//        return 0;
//    }
//
//    rawCounts = (int16_t)((uint16_t)(raw[0] << 8) | raw[1]) / 4;
//
//    return (int16_t)((int32_t)rawCounts * 488 / 1000);
//}





/* ==========================================================================
 *  PART A, STEP 4: THE TOUCH PAD AS A BUTTON (REUSED FROM P1 DEMO 5)
 *
 *  CONCEPT
 *    The same touch sensing as P1 Demo 5, but simpler: we only need a
 *    yes/no answer ("is a finger on pad E1?"), not a position.
 *
 *      InitTouch         start the touch hardware, then measure the "no
 *                        touch" baseline. So do not touch the pad when the
 *                        board starts.
 *      ReadTouchButton   scan pad E1 once, wait for it, and return true if
 *                        the reading is more than 100 above the baseline.
 *
 *    The threshold of 100 is the same kind of noise margin as P1: an
 *    untouched pad never reads exactly the same twice.
 *
 *  !! BEFORE YOU TURN THIS ON: ADD THE TOUCH DRIVER TO YOUR PROJECT, the
 *  !! same way as STEP 3. Copy these two files from
 *  !!      SDK_2_2_0_FRDM-KL26Z/devices/MKL26Z4/drivers/
 *  !! into your project's  drivers  folder:
 *  !!      fsl_tsi_v4.c      fsl_tsi_v4.h
 *
 *  NEEDS: STEPS 1 to 3 already on, and the two driver files added.
 *
 *  TRY IT
 *    Turn the block on and build. That finishes Part A: all four helpers
 *    exist. Part B puts them to work.
 *
 *  NEXT: go to STEP 5.
 * ========================================================================== */

//#include "fsl_tsi_v4.h"
//
//tsi_calibration_data_t g_tsiBaseline;
//
//void InitTouch(void)
//{
//    tsi_config_t tsiConfig;
//
//    TSI_GetNormalModeDefaultConfig(&tsiConfig);
//    TSI_Init(TSI0, &tsiConfig);
//    TSI_EnableModule(TSI0, true);
//    TSI_Calibrate(TSI0, &g_tsiBaseline);
//}
//
//bool ReadTouchButton(void)
//{
//    uint16_t counter;
//    int32_t delta;
//
//    TSI_SetMeasuredChannelNumber(TSI0, BOARD_TSI_ELECTRODE_1);
//    TSI_StartSoftwareTrigger(TSI0);
//
//    while (0U == (TSI_GetStatusFlags(TSI0) & kTSI_EndOfScanFlag))
//    {
//    }
//
//    counter = TSI_GetCounter(TSI0);
//    TSI_ClearStatusFlags(TSI0, kTSI_EndOfScanFlag);
//
//    delta = (int32_t)counter - (int32_t)g_tsiBaseline.calibratedData[BOARD_TSI_ELECTRODE_1];
//
//    return delta > 100;
//}





/* ==========================================================================
 *  THE REPORT BUILDER (PART B: STEPS 5 TO 7 ARE INSIDE THIS FUNCTION)
 *
 *  USB_DeviceHidGamepadAction is called whenever the board needs to send the
 *  next 3-byte report. It builds the report and hands it to the USB stack.
 *  It is called once to start things off, and then again every time the
 *  PREVIOUS report finishes sending. That chain (a send finishing triggers
 *  the next send) needs no timer of its own. The pace comes from the
 *  computer asking for data roughly every 10 ms.
 *
 *  THE STARTING POINT, ALREADY ON: the function begins by setting all 3
 *  bytes to ZERO, then sends them. That alone is a working gamepad with
 *  centered sticks and no buttons pressed. Each step below ADDS something
 *  to those bytes. Because they only add, the steps never fight each other.
 *
 *  WHY EACH STEP SETS UP ITS SENSOR "THE FIRST TIME THROUGH": every step
 *  below begins with a small  static bool ...Ready  check. It runs the
 *  sensor's Init function exactly once, the first time this function is
 *  called, and then never again. This keeps each step a single
 *  self-contained block. (The sensor setup is quick, and this function was
 *  already reading sensors here.)
 * ========================================================================== */

static usb_status_t USB_DeviceHidGamepadAction(void)
{
    g_UsbDeviceHidGamepad.buffer[0] = 0U;
    g_UsbDeviceHidGamepad.buffer[1] = 0U;
    g_UsbDeviceHidGamepad.buffer[2] = 0U;



    /* ======================================================================
     *  PART B, STEP 5: BUTTON 1 COMES ALIVE
     *
     *  CONCEPT
     *    First time through, set the button pin up. Every time through, if
     *    the button is down, set BIT 0 of byte 2. The "|=" means "OR this
     *    bit in": it turns that one bit on and leaves the others alone.
     *
     *  NEEDS: STEP 1 already on. Safe to flash right away.
     *
     *  TRY IT
     *    Turn this on, build and flash. Plug the board into the SECOND USB
     *    connector and open a gamepad tester page in your browser. Press
     *    SW1 and watch "button 1" light up. Release and it goes dark. You
     *    just made a USB device. Nothing else on it moves yet.
     *
     *  NEXT: go to STEP 6.
     * ==================================================================== */

    //static bool button1Ready = false;
    //
    //if (!button1Ready)
    //{
    //    InitButton1();
    //    button1Ready = true;
    //}
    //
    //if (ReadButton1())
    //{
    //    g_UsbDeviceHidGamepad.buffer[2] |= 0x01U;
    //}



    /* ======================================================================
     *  PART B, STEP 6: THE TWO AXES (TILT)
     *
     *  CONCEPT
     *    Read the accelerometer's X tilt (register 0x01) and Y tilt
     *    (register 0x03), convert each to milli-g, scale each to the
     *    -127..127 range, and store them in bytes 0 and 1.
     *
     *    The cast  (uint8_t)  puts a signed number (-127 to 127) into an
     *    unsigned byte. That is intended: the descriptor tells the computer
     *    to read those bytes back as SIGNED numbers, so -1 travels as 0xFF
     *    and is read back as -1.
     *
     *  NEEDS: STEPS 1 to 3 and STEP 5 already on.
     *
     *  TRY IT
     *    Turn this on, build and flash. In the browser, tilt the board left
     *    and right, then forward and back. The X and Y bars should move
     *    smoothly. Lay it flat and they should sit near the middle. Tilt
     *    it hard past 45 degrees and the bar should pin at the end and STAY
     *    there. That is the clamp from STEP 2 working.
     *
     *  NEXT: go to STEP 7.
     * ==================================================================== */

    //static bool accelReady = false;
    //
    //if (!accelReady)
    //{
    //    InitAccelerometer();
    //    accelReady = true;
    //}
    //
    //g_UsbDeviceHidGamepad.buffer[0] = (uint8_t)ScaleMgToAxis(ReadAccelAxisMg(0x01U));
    //g_UsbDeviceHidGamepad.buffer[1] = (uint8_t)ScaleMgToAxis(ReadAccelAxisMg(0x03U));



    /* ======================================================================
     *  PART B, STEP 7: BUTTON 2 (TOUCH)
     *
     *  CONCEPT
     *    Same idea as button 1, but with the touch pad, and BIT 1 of byte
     *    2 (0x02) instead of bit 0.
     *
     *  NEEDS: STEPS 1 to 4 and STEPS 5 and 6 already on.
     *
     *  TRY IT
     *    Turn this on, build and flash. Do not touch the pad as the board
     *    starts. In the browser, touch pad E1 and watch "button 2" light
     *    up. You now have a complete 2 axis, 2 button gamepad.
     *
     *  NEXT: go to the exercises just below.
     * ==================================================================== */

    //static bool touchReady = false;
    //
    //if (!touchReady)
    //{
    //    InitTouch();
    //    touchReady = true;
    //}
    //
    //if (ReadTouchButton())
    //{
    //    g_UsbDeviceHidGamepad.buffer[2] |= 0x02U;
    //}



    return USB_DeviceHidSend(g_UsbDeviceHidGamepad.hidHandle, USB_HID_GAMEPAD_ENDPOINT_IN, g_UsbDeviceHidGamepad.buffer,
                             USB_HID_GAMEPAD_REPORT_LENGTH);
}





/* ==========================================================================
 *  EXERCISES
 *
 *  1. Swap the axes. In STEP 6, swap the two register numbers (0x01U and
 *     0x03U). Which way does the cursor-like movement go now?
 *
 *  2. Invert an axis. Put a minus sign in front of the Y value in STEP 6, so
 *     tilting forward moves it the other way. Games often want this.
 *
 *  3. Change the sensitivity. In STEP 2, change 1000 to 500. The stick now
 *     reaches full deflection at half the tilt. Try 2000. Which feels
 *     better for a game?
 *
 *  4. Add a dead zone. A real stick rests at exactly zero, but the board
 *     is never perfectly still. In STEP 2, make ScaleMgToAxis return 0 for
 *     any tilt smaller than, say, 50 mg. The bars stop twitching when flat.
 *
 *  5. Make it respond faster. In usb_device_descriptor.h, find
 *     FS_HID_GAMEPAD_INTERRUPT_IN_INTERVAL (10 milliseconds) and try 1.
 *     Does it feel smoother in the browser? Why does a smaller number mean
 *     more USB traffic?
 *
 *  6. A THIRD BUTTON, by changing the descriptor. This is the real USB
 *     design exercise, and it is safe because the descriptor's total
 *     length does not change. In usb_device_descriptor.c, find the button
 *     block of the report descriptor. Make exactly THREE byte changes:
 *
 *         Usage Maximum (Button 2)   0x29U, 0x02U  becomes  0x29U, 0x03U
 *         Report Count (2)           0x95U, 0x02U  becomes  0x95U, 0x03U
 *         Padding Report Size (6)    0x75U, 0x06U  becomes  0x75U, 0x05U
 *
 *     Three buttons use 3 bits, and the padding must shrink from 6 bits to 5
 *     so the byte still adds up to 8. Then in the report builder, set bit
 *     2 (0x04U) of byte 2 from something, like a second touch pad. In the
 *     browser, a third button should appear. If the computer rejects the
 *     device, one of your numbers is wrong. Compare bit counts: 3 + 5 = 8.
 *
 *  WHERE TO GO NEXT
 *    P4B is the end of the USB work. You started from a working example,
 *    changed only what a gamepad needs, and understood the part that
 *    matters most: the report descriptor.
 * ========================================================================== */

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
 * One-time bring-up of the USB hardware/clocks/stack, this board's
 * sensors, and the HID class driver, ending with the device actually
 * starting to advertise itself on the bus. Standard
 * USB_DeviceClassInit/USB_DeviceRun boilerplate the SDK requires for any
 * HID device. Nothing in this function is gamepad-specific. (The sensors
 * are set up by the report builder, the first time it runs.)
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
 * Program entry point: brings up the board, starts the USB gamepad, then
 * services whichever USB task functions this SDK build needs. There's
 * no application logic of its own in this loop: once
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
