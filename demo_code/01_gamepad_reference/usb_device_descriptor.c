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
 * WHAT: Every byte of static data that tells a host PC what this USB
 * device is: its vendor/product IDs, its configuration (endpoints,
 * interfaces), its HID report format (the gamepad's actual axis/button
 * layout), and the human-readable strings a host displays for it.
 *
 * HOW: USB descriptors are plain, fixed-format byte arrays defined by the
 * USB specification itself; this file builds each one as a uint8_t array
 * with every byte's meaning documented inline, then exposes a handful of
 * "get descriptor" functions the device stack calls whenever the host asks
 * for one during enumeration. The device and configuration descriptors are
 * almost entirely unmodified from NXP's mouse example; the report
 * descriptor (g_UsbDeviceHidGamepadReportDescriptor, further down) is the
 * one designed entirely from scratch for this project.
 *
 * WHY: This file is where "is this device a gamepad, and what does its
 * data mean" is actually defined, everything gamepad.c does at runtime
 * (reading sensors, sending reports) only makes sense in terms of the
 * exact byte layout promised here. Getting any length or field wrong in
 * this file is a classic, hard-to-debug way for USB enumeration to fail or
 * for a host to misinterpret perfectly good sensor data.
 */
#include "usb_device_config.h"
#include "usb.h"
#include "usb_device.h"

#include "usb_device_class.h"
#include "usb_device_hid.h"

#include "usb_device_descriptor.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/

/*******************************************************************************
 * Prototypes
 ******************************************************************************/

/*******************************************************************************
 * Variables
 ******************************************************************************/

/* hid gamepad endpoint information */
/*
 * WHAT: Describes the one USB endpoint this device uses: an interrupt IN
 * endpoint (device-to-host only) that carries gamepad reports.
 * WHY: HID devices conventionally use an interrupt endpoint (rather than
 * bulk or isochronous) for their reports: it guarantees the host polls it
 * at a bounded interval (FS_HID_GAMEPAD_INTERRUPT_IN_INTERVAL, 10ms), which
 * is exactly the low-latency, small-and-regular data pattern a game
 * controller's input needs.
 */
usb_device_endpoint_struct_t g_UsbDeviceHidGamepadEndpoints[USB_HID_GAMEPAD_ENDPOINT_COUNT] = {
    /* HID gamepad interrupt IN pipe */
    {
        USB_HID_GAMEPAD_ENDPOINT_IN | (USB_IN << USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_SHIFT), USB_ENDPOINT_INTERRUPT,
        FS_HID_GAMEPAD_INTERRUPT_IN_PACKET_SIZE,
    },
};

/* HID gamepad interface information */
usb_device_interface_struct_t g_UsbDeviceHidGamepadInterface[] = {{
    0U, /* The alternate setting of the interface */
    {
        USB_HID_GAMEPAD_ENDPOINT_COUNT, /* Endpoint count */
        g_UsbDeviceHidGamepadEndpoints, /* Endpoints handle */
    },
    NULL,
}};

usb_device_interfaces_struct_t g_UsbDeviceHidGamepadInterfaces[USB_HID_GAMEPAD_INTERFACE_COUNT] = {
    {
        USB_HID_GAMEPAD_CLASS,           /* HID gamepad class code */
        USB_HID_GAMEPAD_SUBCLASS,        /* HID gamepad subclass code */
        USB_HID_GAMEPAD_PROTOCOL,        /* HID gamepad protocol code */
        USB_HID_GAMEPAD_INTERFACE_INDEX, /* The interface number of the HID gamepad */
        g_UsbDeviceHidGamepadInterface,  /* Interfaces handle */
        sizeof(g_UsbDeviceHidGamepadInterface) / sizeof(usb_device_interfaces_struct_t),
    },
};

usb_device_interface_list_t g_UsbDeviceHidGamepadInterfaceList[USB_DEVICE_CONFIGURATION_COUNT] = {
    {
        USB_HID_GAMEPAD_INTERFACE_COUNT, /* The interface count of the HID gamepad */
        g_UsbDeviceHidGamepadInterfaces, /* The interfaces handle */
    },
};

/*
 * WHAT: The top-level struct the SDK's USB class layer uses to find
 * everything about this HID device (its interfaces, its class type).
 * WHY: kUSB_DeviceClassTypeHid is what tells the generic USB device stack
 * to treat this device using the HID class driver specifically, which is
 * what makes descriptor requests like "get HID report descriptor" (further
 * down) get routed correctly.
 */
usb_device_class_struct_t g_UsbDeviceHidGamepadConfig = {
    g_UsbDeviceHidGamepadInterfaceList, /* The interface list of the HID gamepad */
    kUSB_DeviceClassTypeHid,          /* The HID class type */
    USB_DEVICE_CONFIGURATION_COUNT,   /* The configuration count */
};

/*
 * WHAT: The USB Device Descriptor: the very first thing a host reads when
 * this device is plugged in, identifying its vendor, product, and USB
 * class at the top level.
 * WHY: SubClass/Protocol are both 0x00 here (USB_DEVICE_CLASS etc.), not
 * the HID class code itself: the device-level class is left generic
 * (0x00, "defined at interface level") because the actual HID class is
 * declared later, per-interface, in the configuration descriptor below;
 * this two-level class declaration is a standard USB pattern that lets one
 * device expose multiple interfaces of different classes if needed.
 */
uint8_t g_UsbDeviceDescriptor[USB_DESCRIPTOR_LENGTH_DEVICE] = {
    USB_DESCRIPTOR_LENGTH_DEVICE, /* Size of this descriptor in bytes */
    USB_DESCRIPTOR_TYPE_DEVICE,   /* DEVICE Descriptor Type */
    USB_SHORT_GET_LOW(USB_DEVICE_SPECIFIC_BCD_VERSION),
    USB_SHORT_GET_HIGH(USB_DEVICE_SPECIFIC_BCD_VERSION), /* USB Specification Release Number in
                                                            Binary-Coded Decimal (i.e., 2.10 is 210H). */
    USB_DEVICE_CLASS,                                    /* Class code (assigned by the USB-IF). */
    USB_DEVICE_SUBCLASS,                                 /* Subclass code (assigned by the USB-IF). */
    USB_DEVICE_PROTOCOL,                                 /* Protocol code (assigned by the USB-IF). */
    USB_CONTROL_MAX_PACKET_SIZE,                         /* Maximum packet size for endpoint zero
                                                            (only 8, 16, 32, or 64 are valid) */
    0xC9U, 0x1FU, /* Vendor ID: 0x1FC9, NXP's real, USB-IF-assigned VID, reused from NXP's own SDK
                      examples (same VID the mouse example above uses). This is standard,
                      low-risk practice for a non-commercial, educational USB device; a real
                      shipped product would need its own purchased VID. */
    0x92U, 0x00U, /* Product ID: 0x0092, one more than the stock mouse demo's 0x0091, an
                      arbitrary but distinct value so this doesn't collide with that example
                      if both are ever plugged in at once. */
    USB_SHORT_GET_LOW(USB_DEVICE_DEMO_BCD_VERSION),
    USB_SHORT_GET_HIGH(USB_DEVICE_DEMO_BCD_VERSION), /* Device release number in binary-coded decimal */
    0x01U,                                           /* Index of string descriptor describing manufacturer */
    0x02U,                                           /* Index of string descriptor describing product */
    0x00U,                                           /* Index of string descriptor describing the
                                                        device's serial number */
    USB_DEVICE_CONFIGURATION_COUNT,                  /* Number of possible configurations */
};

/*
 * WHAT: The Configuration Descriptor: one combined block describing this
 * device's single configuration, its one interface, its HID sub-descriptor,
 * and its one endpoint, all concatenated together as the USB spec requires.
 * HOW: Four descriptor "chunks" appear back to back in this one array:
 * Configuration header, Interface descriptor, HID descriptor, Endpoint
 * descriptor; USB_DESCRIPTOR_LENGTH_CONFIGURATION_ALL (34) is the sum of
 * all four chunks' lengths, which is why that constant has to be kept in
 * sync if any chunk's size ever changes.
 * WHY: The USB spec requires exactly this nesting (a config descriptor's
 * "get" request returns itself PLUS every descriptor logically underneath
 * it in one response) so a host can learn a device's entire configuration
 * in a single control transfer instead of many round trips.
 */
uint8_t g_UsbDeviceConfigurationDescriptor[USB_DESCRIPTOR_LENGTH_CONFIGURATION_ALL] = {
    USB_DESCRIPTOR_LENGTH_CONFIGURE, /* Size of this descriptor in bytes */
    USB_DESCRIPTOR_TYPE_CONFIGURE,   /* CONFIGURATION Descriptor Type */
    USB_SHORT_GET_LOW(USB_DESCRIPTOR_LENGTH_CONFIGURATION_ALL),
    USB_SHORT_GET_HIGH(
        USB_DESCRIPTOR_LENGTH_CONFIGURATION_ALL), /* Total length of data returned for this configuration. */
    USB_HID_GAMEPAD_INTERFACE_COUNT,                /* Number of interfaces supported by this configuration */
    USB_HID_GAMEPAD_CONFIGURE_INDEX,                /* Value to use as an argument to the
                                                       SetConfiguration() request to select this configuration */
    0x00U,                                        /* Index of string descriptor describing this configuration */
    (USB_DESCRIPTOR_CONFIGURE_ATTRIBUTE_D7_MASK) |
        (USB_DEVICE_CONFIG_SELF_POWER << USB_DESCRIPTOR_CONFIGURE_ATTRIBUTE_SELF_POWERED_SHIFT) |
        (USB_DEVICE_CONFIG_REMOTE_WAKEUP << USB_DESCRIPTOR_CONFIGURE_ATTRIBUTE_REMOTE_WAKEUP_SHIFT),
    /* Configuration characteristics
         D7: Reserved (set to one)
         D6: Self-powered
         D5: Remote Wakeup
         D4...0: Reserved (reset to zero)
    */
    USB_DEVICE_MAX_POWER,            /* Maximum power consumption of the USB
                                      * device from the bus in this specific
                                      * configuration when the device is fully
                                      * operational. Expressed in 2 mA units
                                      *  (i.e., 50 = 100 mA).
                                      */
    USB_DESCRIPTOR_LENGTH_INTERFACE, /* Size of this descriptor in bytes */
    USB_DESCRIPTOR_TYPE_INTERFACE,   /* INTERFACE Descriptor Type */
    USB_HID_GAMEPAD_INTERFACE_INDEX,   /* Number of this interface. */
    0x00U,                           /* Value used to select this alternate setting
                                        for the interface identified in the prior field */
    USB_HID_GAMEPAD_ENDPOINT_COUNT,    /* Number of endpoints used by this
                                          interface (excluding endpoint zero). */
    USB_HID_GAMEPAD_CLASS,             /* Class code (assigned by the USB-IF). */
    USB_HID_GAMEPAD_SUBCLASS,          /* Subclass code (assigned by the USB-IF). */
    USB_HID_GAMEPAD_PROTOCOL,          /* Protocol code (assigned by the USB). */
    0x00U,                           /* Index of string descriptor describing this interface */

    USB_DESCRIPTOR_LENGTH_HID,      /* Numeric expression that is the total size of the
                                       HID descriptor. */
    USB_DESCRIPTOR_TYPE_HID,        /* Constant name specifying type of HID
                                       descriptor. */
    0x00U, 0x01U,                   /* Numeric expression identifying the HID Class
                                       Specification release. */
    0x00U,                          /* Numeric expression identifying country code of
                                       the localized hardware */
    0x01U,                          /* Numeric expression specifying the number of
                                       class descriptors(at least one report descriptor) */
    USB_DESCRIPTOR_TYPE_HID_REPORT, /* Constant name identifying type of class descriptor. */
    USB_SHORT_GET_LOW(USB_DESCRIPTOR_LENGTH_HID_GAMEPAD_REPORT),
    USB_SHORT_GET_HIGH(USB_DESCRIPTOR_LENGTH_HID_GAMEPAD_REPORT),
    /* Numeric expression that is the total size of the
       Report descriptor. */
    USB_DESCRIPTOR_LENGTH_ENDPOINT, /* Size of this descriptor in bytes */
    USB_DESCRIPTOR_TYPE_ENDPOINT,   /* ENDPOINT Descriptor Type */
    USB_HID_GAMEPAD_ENDPOINT_IN | (USB_IN << USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_SHIFT),
    /* The address of the endpoint on the USB device
       described by this descriptor. */
    USB_ENDPOINT_INTERRUPT, /* This field describes the endpoint's attributes */
    USB_SHORT_GET_LOW(FS_HID_GAMEPAD_INTERRUPT_IN_PACKET_SIZE), USB_SHORT_GET_HIGH(FS_HID_GAMEPAD_INTERRUPT_IN_PACKET_SIZE),
    /* Maximum packet size this endpoint is capable of
       sending or receiving when this configuration is
       selected. */
    FS_HID_GAMEPAD_INTERRUPT_IN_INTERVAL, /* Interval for polling endpoint for data transfers. */
};

#if (defined(USB_DEVICE_CONFIG_USB20_TEST_MODE) && (USB_DEVICE_CONFIG_USB20_TEST_MODE > 0U))
uint8_t g_UsbDeviceQualifierDescriptor[USB_DESCRIPTOR_LENGTH_DEVICE_QUALITIER] = {
    USB_DESCRIPTOR_LENGTH_DEVICE_QUALITIER, /* Size of this descriptor in bytes */
    USB_DESCRIPTOR_TYPE_DEVICE_QUALITIER,   /* DEVICE Descriptor Type */
    USB_SHORT_GET_LOW(USB_DEVICE_SPECIFIC_BCD_VERSION),
    USB_SHORT_GET_HIGH(USB_DEVICE_SPECIFIC_BCD_VERSION), /* USB Specification Release Number in
                                                            Binary-Coded Decimal (i.e., 2.10 is 210H). */
    USB_DEVICE_CLASS,                                    /* Class code (assigned by the USB-IF). */
    USB_DEVICE_SUBCLASS,                                 /* Subclass code (assigned by the USB-IF). */
    USB_DEVICE_PROTOCOL,                                 /* Protocol code (assigned by the USB-IF). */
    USB_CONTROL_MAX_PACKET_SIZE,                         /* Maximum packet size for endpoint zero
                                                            (only 8, 16, 32, or 64 are valid) */
    0x00U,                                               /* Number of Other-speed Configurations */
    0x00U,                                               /* Reserved for future use, must be zero */
};
#endif

/*
 * Designed from scratch for this project (not copied from the mouse
 * example above, which used a Mouse usage and relative-motion axes; a
 * gamepad needs a Gamepad usage and absolute-position axes). Verified
 * byte-for-byte with a small Python script that counts each item's
 * length; see the manual, Section 8, for that script and a field-by-field
 * walkthrough of every line below.
 *
 * Report layout (3 bytes, no report ID):
 *   byte 0: X axis, signed 8-bit, -127 to 127
 *   byte 1: Y axis, signed 8-bit, -127 to 127
 *   byte 2: bit 0 = button 1, bit 1 = button 2, bits 2-7 = padding (always 0)
 */
/*
 * WHAT: The HID Report Descriptor: a small program, in HID's own bytecode
 * format, that tells the host OS exactly how to interpret each byte of
 * every report this device sends (which byte is which axis, its numeric
 * range, which bits are buttons).
 * HOW: Read top to bottom as a sequence of HID "items" (each a 1-byte tag
 * plus 0-2 data bytes): declares a Gamepad usage under a Physical
 * collection with an X/Y pointer (two 8-bit signed axes, -127 to 127,
 * absolute not relative), then under a separate collection, two 1-bit
 * buttons, then 6 bits of constant padding so the buttons byte comes out
 * to a whole 8 bits.
 * WHY: This is the one file in the whole project where "byte 0 is X,
 * byte 2 bit 0 is button 1" becomes a contract the host OS actually
 * enforces; gamepad.c's USB_DeviceHidGamepadAction packs buffer[0..2] to
 * EXACTLY match this layout, and any mismatch between the two (an extra
 * byte here, a bit in the wrong place there) would make the host
 * misinterpret otherwise-correct sensor data, not fail loudly. Padding
 * bits (Input Constant) matter for the same reason struct padding matters
 * in C: bytes 2's 6 unused bits still have to be declared as SOMETHING, or
 * the report's total bit count wouldn't add up to a whole number of bytes.
 */
uint8_t g_UsbDeviceHidGamepadReportDescriptor[USB_DESCRIPTOR_LENGTH_HID_GAMEPAD_REPORT] = {
    0x05U, 0x01U, /* Usage Page (Generic Desktop) */
    0x09U, 0x05U, /* Usage (Gamepad) */
    0xA1U, 0x01U, /* Collection (Application) */

    0x09U, 0x01U, /*   Usage (Pointer) */
    0xA1U, 0x00U, /*   Collection (Physical) */
    0x05U, 0x01U, /*     Usage Page (Generic Desktop) */
    0x09U, 0x30U, /*     Usage (X) */
    0x09U, 0x31U, /*     Usage (Y) */
    0x15U, 0x81U, /*     Logical Minimum (-127) */
    0x25U, 0x7FU, /*     Logical Maximum (127) */
    0x75U, 0x08U, /*     Report Size (8) */
    0x95U, 0x02U, /*     Report Count (2): X, then Y */
    0x81U, 0x02U, /*     Input (Data, Variable, Absolute): both axes are a real position, not a delta */
    0xC0U,        /*   End Collection (Physical) */

    0x05U, 0x09U, /*   Usage Page (Button) */
    0x19U, 0x01U, /*   Usage Minimum (Button 1) */
    0x29U, 0x02U, /*   Usage Maximum (Button 2) */
    0x15U, 0x00U, /*   Logical Minimum (0) */
    0x25U, 0x01U, /*   Logical Maximum (1) */
    0x95U, 0x02U, /*   Report Count (2): button 1, button 2 */
    0x75U, 0x01U, /*   Report Size (1): one bit each */
    0x81U, 0x02U, /*   Input (Data, Variable, Absolute) */
    0x95U, 0x01U, /*   Report Count (1) */
    0x75U, 0x06U, /*   Report Size (6): pad the remaining 6 bits so byte 2 is a whole byte */
    0x81U, 0x01U, /*   Input (Constant): the padding itself carries no data */

    0xC0U /* End Collection (Application) */
};

/* Standard header identifying this string table's language (0x0409 = US
   English), required by USB before any real string can be requested. */
uint8_t g_UsbDeviceString0[USB_DESCRIPTOR_LENGTH_STRING0] = {
    sizeof(g_UsbDeviceString0), USB_DESCRIPTOR_TYPE_STRING, 0x09U, 0x04U,
};

/* Manufacturer string, "NXP SEMICONDUCTORS", inherited unchanged from the
   mouse example; each character is followed by a 0x00 byte because USB
   string descriptors are UTF-16LE, not plain ASCII. */
uint8_t g_UsbDeviceString1[USB_DESCRIPTOR_LENGTH_STRING1] = {
    sizeof(g_UsbDeviceString1),
    USB_DESCRIPTOR_TYPE_STRING,
    'N',
    0x00U,
    'X',
    0x00U,
    'P',
    0x00U,
    ' ',
    0x00U,
    'S',
    0x00U,
    'E',
    0x00U,
    'M',
    0x00U,
    'I',
    0x00U,
    'C',
    0x00U,
    'O',
    0x00U,
    'N',
    0x00U,
    'D',
    0x00U,
    'U',
    0x00U,
    'C',
    0x00U,
    'T',
    0x00U,
    'O',
    0x00U,
    'R',
    0x00U,
    'S',
    0x00U,
};

uint8_t g_UsbDeviceString2[USB_DESCRIPTOR_LENGTH_STRING2] = {
    sizeof(g_UsbDeviceString2),
    USB_DESCRIPTOR_TYPE_STRING,
    /* "TXST IEEE GAMEPAD", UTF-16LE (every character followed by a 0x00 high byte
       since these are all plain ASCII); this is the product name a browser's
       Gamepad API or an OS's device manager will display. */
    'T', 0x00U,
    'X', 0x00U,
    'S', 0x00U,
    'T', 0x00U,
    ' ', 0x00U,
    'I', 0x00U,
    'E', 0x00U,
    'E', 0x00U,
    'E', 0x00U,
    ' ', 0x00U,
    'G', 0x00U,
    'A', 0x00U,
    'M', 0x00U,
    'E', 0x00U,
    'P', 0x00U,
    'A', 0x00U,
    'D', 0x00U,
};

/*
 * WHAT: Bookkeeping arrays tying the three string descriptors above into
 * one lookup table the get-string-descriptor code below can index into.
 * WHY: USB string requests come in as a plain index number (0, 1, or 2);
 * these arrays are what let the get-descriptor function translate "give me
 * string index 2" into "return g_UsbDeviceString2, this many bytes" via a
 * simple array lookup rather than a chain of if/else.
 */
uint32_t g_UsbDeviceStringDescriptorLength[USB_DEVICE_STRING_COUNT] = {
    sizeof(g_UsbDeviceString0), sizeof(g_UsbDeviceString1), sizeof(g_UsbDeviceString2),
};

uint8_t *g_UsbDeviceStringDescriptorArray[USB_DEVICE_STRING_COUNT] = {
    g_UsbDeviceString0, g_UsbDeviceString1, g_UsbDeviceString2,
};

usb_language_t g_UsbDeviceLanguage[USB_DEVICE_LANGUAGE_COUNT] = {{
    g_UsbDeviceStringDescriptorArray, g_UsbDeviceStringDescriptorLength, (uint16_t)0x0409U,
}};

usb_language_list_t g_UsbDeviceLanguageList = {
    g_UsbDeviceString0, sizeof(g_UsbDeviceString0), g_UsbDeviceLanguage, USB_DEVICE_LANGUAGE_COUNT,
};

/*******************************************************************************
 * Code
 ******************************************************************************/

/*
 * WHAT: A family of small "get descriptor" functions the USB device stack
 * calls whenever the host requests each specific descriptor type during
 * enumeration or later operation.
 * HOW: Each one just points the caller's buffer/length fields at the
 * already-built static array above and returns success (or
 * kStatus_USB_InvalidRequest for an out-of-range index); none of them
 * build anything at request time, all the real work happened once, above,
 * when the arrays were declared.
 * WHY: This indirection (asking a function for a descriptor, rather than
 * the stack reading the arrays directly) is what the SDK's device-class
 * abstraction requires, so the same generic stack code works across many
 * different device types, each supplying its own version of these
 * functions.
 */
/* Get device descriptor request */
usb_status_t USB_DeviceGetDeviceDescriptor(usb_device_handle handle,
                                           usb_device_get_device_descriptor_struct_t *deviceDescriptor)
{
    deviceDescriptor->buffer = g_UsbDeviceDescriptor;
    deviceDescriptor->length = USB_DESCRIPTOR_LENGTH_DEVICE;
    return kStatus_USB_Success;
}

#if (defined(USB_DEVICE_CONFIG_USB20_TEST_MODE) && (USB_DEVICE_CONFIG_USB20_TEST_MODE > 0U))
/* Get device qualifier descriptor request */
usb_status_t USB_DeviceGetDeviceQualifierDescriptor(
    usb_device_handle handle, usb_device_get_device_qualifier_descriptor_struct_t *deviceQualifierDescriptor)
{
    deviceQualifierDescriptor->buffer = g_UsbDeviceQualifierDescriptor;
    deviceQualifierDescriptor->length = USB_DESCRIPTOR_LENGTH_DEVICE_QUALITIER;
    return kStatus_USB_Success;
}

#endif

/* Get device configuration descriptor request */
usb_status_t USB_DeviceGetConfigurationDescriptor(
    usb_device_handle handle, usb_device_get_configuration_descriptor_struct_t *configurationDescriptor)
{
    if (USB_HID_GAMEPAD_CONFIGURE_INDEX > configurationDescriptor->configuration)
    {
        configurationDescriptor->buffer = g_UsbDeviceConfigurationDescriptor;
        configurationDescriptor->length = USB_DESCRIPTOR_LENGTH_CONFIGURATION_ALL;
        return kStatus_USB_Success;
    }
    return kStatus_USB_InvalidRequest;
}

/*
 * WHAT: Resolves a requested string index/language ID to the matching
 * string descriptor.
 * HOW: Index 0 is special-cased (it's the language list itself, per USB
 * spec, not a real string); any other index is looked up in
 * g_UsbDeviceLanguageList after confirming the requested language ID
 * matches a supported one.
 */
/* Get device string descriptor request */
usb_status_t USB_DeviceGetStringDescriptor(usb_device_handle handle,
                                           usb_device_get_string_descriptor_struct_t *stringDescriptor)
{
    if (stringDescriptor->stringIndex == 0U)
    {
        stringDescriptor->buffer = (uint8_t *)g_UsbDeviceLanguageList.languageString;
        stringDescriptor->length = g_UsbDeviceLanguageList.stringLength;
    }
    else
    {
        uint8_t languageId = 0U;
        uint8_t languageIndex = USB_DEVICE_STRING_COUNT;

        for (; languageId < USB_DEVICE_LANGUAGE_COUNT; languageId++)
        {
            if (stringDescriptor->languageId == g_UsbDeviceLanguageList.languageList[languageId].languageId)
            {
                if (stringDescriptor->stringIndex < USB_DEVICE_STRING_COUNT)
                {
                    languageIndex = stringDescriptor->stringIndex;
                }
                break;
            }
        }

        if (USB_DEVICE_STRING_COUNT == languageIndex)
        {
            return kStatus_USB_InvalidRequest;
        }
        stringDescriptor->buffer = (uint8_t *)g_UsbDeviceLanguageList.languageList[languageId].string[languageIndex];
        stringDescriptor->length = g_UsbDeviceLanguageList.languageList[languageId].length[languageIndex];
    }
    return kStatus_USB_Success;
}

/*
 * WHAT: Returns just the 9-byte HID sub-descriptor, which is actually a
 * slice of the already-built configuration descriptor array, not a
 * separate array of its own.
 * WHY: Per USB HID spec, the HID descriptor lives embedded inside the
 * configuration descriptor (right after the interface descriptor); rather
 * than duplicating those same bytes in a second array, this function just
 * computes a pointer into the existing g_UsbDeviceConfigurationDescriptor
 * at the right offset, guaranteeing the two can never disagree with each
 * other.
 */
/* Get hid descriptor request */
usb_status_t USB_DeviceGetHidDescriptor(usb_device_handle handle, usb_device_get_hid_descriptor_struct_t *hidDescriptor)
{
    if (USB_HID_GAMEPAD_INTERFACE_INDEX == hidDescriptor->interfaceNumber)
    {
        hidDescriptor->buffer =
            &g_UsbDeviceConfigurationDescriptor[USB_DESCRIPTOR_LENGTH_CONFIGURE + USB_DESCRIPTOR_LENGTH_INTERFACE];
        hidDescriptor->length = USB_DESCRIPTOR_LENGTH_HID;
    }
    else
    {
        return kStatus_USB_InvalidRequest;
    }
    return kStatus_USB_Success;
}

/* Get hid report descriptor request */
usb_status_t USB_DeviceGetHidReportDescriptor(usb_device_handle handle,
                                              usb_device_get_hid_report_descriptor_struct_t *hidReportDescriptor)
{
    if (USB_HID_GAMEPAD_INTERFACE_INDEX == hidReportDescriptor->interfaceNumber)
    {
        hidReportDescriptor->buffer = g_UsbDeviceHidGamepadReportDescriptor;
        hidReportDescriptor->length = USB_DESCRIPTOR_LENGTH_HID_GAMEPAD_REPORT;
    }
    else
    {
        return kStatus_USB_InvalidRequest;
    }
    return kStatus_USB_Success;
}

/* Get hid physical descriptor request */
usb_status_t USB_DeviceGetHidPhysicalDescriptor(usb_device_handle handle,
                                                usb_device_get_hid_physical_descriptor_struct_t *hidPhysicalDescriptor)
{
    return kStatus_USB_InvalidRequest;
}

/* Due to the difference of HS and FS descriptors, the device descriptors and configurations need to be updated to match
 * current speed.
 * As the default, the device descriptors and configurations are configured by using FS parameters for both EHCI and
 * KHCI.
 * When the EHCI is enabled, the application needs to call this fucntion to update device by using current speed.
 * The updated information includes endpoint max packet size, endpoint interval, etc. */
/*
 * WHAT: Patches the endpoint's packet size/interval fields in-place if the
 * device negotiates USB High-Speed instead of Full-Speed.
 * WHY: Not exercised on this board: the KL26Z's USB hardware only supports
 * Full-Speed, so `speed` here is always USB_SPEED_FULL and this always
 * takes the FS_* branch; the HS branch exists only because this file is
 * adapted from an SDK example meant to also run on chips with High-Speed
 * USB hardware.
 */
usb_status_t USB_DeviceSetSpeed(usb_device_handle handle, uint8_t speed)
{
    usb_descriptor_union_t *descriptorHead;
    usb_descriptor_union_t *descriptorTail;

    descriptorHead = (usb_descriptor_union_t *)&g_UsbDeviceConfigurationDescriptor[0];
    descriptorTail =
        (usb_descriptor_union_t *)(&g_UsbDeviceConfigurationDescriptor[USB_DESCRIPTOR_LENGTH_CONFIGURATION_ALL - 1U]);

    while (descriptorHead < descriptorTail)
    {
        if (descriptorHead->common.bDescriptorType == USB_DESCRIPTOR_TYPE_ENDPOINT)
        {
            if (USB_SPEED_HIGH == speed)
            {
                if (((descriptorHead->endpoint.bEndpointAddress & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN) ==
                     USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN) &&
                    (USB_HID_GAMEPAD_ENDPOINT_IN ==
                     (descriptorHead->endpoint.bEndpointAddress & USB_ENDPOINT_NUMBER_MASK)))
                {
                    descriptorHead->endpoint.bInterval = HS_HID_GAMEPAD_INTERRUPT_IN_INTERVAL;
                    USB_SHORT_TO_LITTLE_ENDIAN_ADDRESS(HS_HID_GAMEPAD_INTERRUPT_IN_PACKET_SIZE,
                                                       descriptorHead->endpoint.wMaxPacketSize);
                }
            }
            else
            {
                if (((descriptorHead->endpoint.bEndpointAddress & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN) ==
                     USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN) &&
                    (USB_HID_GAMEPAD_ENDPOINT_IN ==
                     (descriptorHead->endpoint.bEndpointAddress & USB_ENDPOINT_NUMBER_MASK)))
                {
                    descriptorHead->endpoint.bInterval = FS_HID_GAMEPAD_INTERRUPT_IN_INTERVAL;
                    USB_SHORT_TO_LITTLE_ENDIAN_ADDRESS(FS_HID_GAMEPAD_INTERRUPT_IN_PACKET_SIZE,
                                                       descriptorHead->endpoint.wMaxPacketSize);
                }
            }
        }
        descriptorHead = (usb_descriptor_union_t *)((uint8_t *)descriptorHead + descriptorHead->common.bLength);
    }

    for (int i = 0U; i < USB_HID_GAMEPAD_ENDPOINT_COUNT; i++)
    {
        if (USB_SPEED_HIGH == speed)
        {
            if (g_UsbDeviceHidGamepadEndpoints[i].endpointAddress & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN)
            {
                g_UsbDeviceHidGamepadEndpoints[i].maxPacketSize = HS_HID_GAMEPAD_INTERRUPT_IN_PACKET_SIZE;
            }
        }
        else
        {
            if (g_UsbDeviceHidGamepadEndpoints[i].endpointAddress & USB_DESCRIPTOR_ENDPOINT_ADDRESS_DIRECTION_IN)
            {
                g_UsbDeviceHidGamepadEndpoints[i].maxPacketSize = FS_HID_GAMEPAD_INTERRUPT_IN_PACKET_SIZE;
            }
        }
    }

    return kStatus_USB_Success;
}
