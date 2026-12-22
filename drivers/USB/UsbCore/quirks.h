/* SPDX-License-Identifier: GPL-2.0 */
/*
 * This file holds the definitions of quirks found in USB devices.
 * Only quirks that affect the whole device, not an interface,
 * belong here.
 */

//NOTICE: this is a derived file from the linux kernel (linux/include/usb/quirks.h)

#include "UsbCore.h"

#define USB_QUIRK_NO_STRING_FETCH_255           (1UL << 0)
#define USB_QUIRK_NO_RESET_RESUME               (1UL << 1)
#define USB_QUIRK_NO_SET_INTERFACE              (1UL << 2)
#define USB_QUIRK_NO_CONFIG_INTERFACE_STRING    (1UL << 3)
#define USB_QUIRK_NO_RESET                      (1UL << 4)
#define USB_QUIRK_HONOR_NUM_INTERFACES          (1UL << 5)
#define USB_QUIRK_DELAY_INIT                    (1UL << 6)
#define USB_QUIRK_LINEAR_UFRAME_INTR_INTERVAL   (1UL << 7)
#define USB_QUIRK_NO_DEVICE_QUALIFIER           (1UL << 8)
#define USB_QUIRK_IGNORE_REMOTE_WAKEUP          (1UL << 9)
#define USB_QUIRK_NO_LPM                        (1UL << 10)
#define USB_QUIRK_LINEAR_FRAME_INTR_INTERVAL    (1UL << 11)
#define USB_QUIRK_DISCONNECT_SUSPEND            (1UL << 12)
#define USB_QUIRK_DELAY_CONTORL_MESSAGE         (1UL << 13)
#define USB_QUIRK_HUB_SLOW_RESET                (1UL << 14)
#define USB_QUIRK_ENDPOINT_IGNORE               (1UL << 15)
#define USB_QUIRK_SHORT_SET_ADDRESS_REQ_TIMEOUT (1UL << 16)
#define USB_QUIRK_NO_BOS                        (1UL << 17)
#define USB_QUIRK_FORCE_ONE_CONFIG              (1UL << 18)
#define USB_QUIRK_WINDOWS_CONFIG_REQ_SIZE       (1UL << 19)