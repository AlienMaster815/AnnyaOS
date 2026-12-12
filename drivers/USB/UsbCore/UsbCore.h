//Copyright GPL-2 Tyler Grenier (2025 - 2026)
#define _KERNEL_MODULE_
#ifndef _USB_CORE_INTERNALS_
#define _USB_CORE_INTERNALS_

//TODO: Check ACPI _PLD table for the port numbers for XHCI transfers

#include <LouDDK.h>
#include <usb.h>

typedef struct _USB_DEVICE_DESCRIPTOR_CACHE_OBJECT{
    SIZE    DataSize;
    UINT8*  Data;
}USB_DEVICE_DESCRIPTOR_CACHE_OBJECT, * PUSB_DEVICE_DESCRIPTOR_CACHE_OBJECT;

typedef struct _USB_DEVICE_UCD_PRIVATE_DATA{
    XARRAY  Descriptors;
}USB_DEVICE_UCD_PRIVATE_DATA, * PUSB_DEVICE_UCD_PRIVATE_DATA;

void UsbCoreCommitUsbTransferToCommandEngine(PUSB_TRANSFER_OBJECT TransferObject, int MsTimeout);
LOUSTATUS UsbCoreFenceTransferObject(PUSB_TRANSFER_OBJECT TransferObject);

LOUSTATUS UsbCoreAllocateUsbControlTransfer(PUSB_TRANSFER_OBJECT* OutTransfer, PUSB_DEVICE_OBJECT Device, PUSB_PIPE_OBJECT Pipe, ULONG TransferFlags, SIZE DataSize, SIZE DataAlignment);
LOUSTATUS UsbCoreFreeUsbControlTransfer(PUSB_TRANSFER_OBJECT Transfer);

LOUSTATUS _UsbCoreDeviceRequestSetAddressStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT8 Address);
LOUSTATUS _UsbCoreDeviceRequestSetAddressEnd(PUSB_TRANSFER_OBJECT TransferObject);

LOUSTATUS _UsbCoreDeviceRequestGetDescriptorStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT8 DescriptorType, UINT8 DescriptorIndex, UINT16 LanguageID, UINT16 DescriptorLength);
LOUSTATUS _UsbCoreDeviceRequestGetDescriptorEnd(PUSB_TRANSFER_OBJECT TransferObject, PVOID Data, SIZE DataLength);

LOUSTATUS _UsbCoreDeviceRequestSetDescriptorStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT8 DescriptorType, UINT8 DescriptorIndex, UINT16 LanguageID, UINT16 DescriptorLength, PVOID Data);
LOUSTATUS _UsbCoreDeviceRequestSetDescriptorEnd(PUSB_TRANSFER_OBJECT TransferObject);

LOUSTATUS _UsbCoreDeviceRequestGetConfigurationStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice);
LOUSTATUS _UsbCoreDeviceRequestGetConfigurationEnd(PUSB_TRANSFER_OBJECT TransferObject, UINT8* OutConfig);

LOUSTATUS _UsbCoreDeviceRequestSetConfigurationStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT8 OutConfig);
LOUSTATUS _UsbCoreDeviceRequestSetConfigurationEnd(PUSB_TRANSFER_OBJECT TransferObject);

LOUSTATUS _UsbCoreDeviceRequestGetInterfaceStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT16 Interface);
LOUSTATUS _UsbCoreDeviceRequestGetInterfaceEnd(PUSB_TRANSFER_OBJECT TransferObject, UINT8* OutSetting);

LOUSTATUS _UsbCoreDeviceRequestSetInterfaceStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT16 Interface, UINT16 AlternateSetting);
LOUSTATUS _UsbCoreDeviceRequestSetInterfaceEnd(PUSB_TRANSFER_OBJECT TransferObject);

LOUSTATUS _UsbCoreDeviceRequestClearFeatureStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT8 Recipient, UINT16 FeatureSelector, UINT16 Zie);
LOUSTATUS _UsbCoreDeviceRequestClearFeatureEnd(PUSB_TRANSFER_OBJECT TransferObject);

LOUSTATUS _UsbCoreDeviceRequestSetFeatureStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT8 Recipient, UINT16 FeatureSelector, UINT8 TestSelector, UINT16 Zie);
LOUSTATUS _UsbCoreDeviceRequestSetFeatureEnd(PUSB_TRANSFER_OBJECT TransferObject);

LOUSTATUS _UsbCoreDeviceRequestGetStatusStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT8 Recipient, UINT16 Zie);
LOUSTATUS _UsbCoreDeviceRequestGetStatusEnd(PUSB_TRANSFER_OBJECT TransferObject, UINT16* Out);

LOUSTATUS _UsbCoreDeviceRequestSyncFrameStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT16 Endpoint);
LOUSTATUS _UsbCoreDeviceRequestSyncFrameEnd(PUSB_TRANSFER_OBJECT TransferObject, UINT16* Out);

LOUSTATUS UsbCoreCreateDefaultControlPipe(PUSB_DEVICE_OBJECT UsbDevice);

LOUSTATUS UsbCoreInitializeBootUsbDevice(PUSB_DEVICE_OBJECT DeviceObject);

LOUSTATUS UsbCoreChangeEndpointPacketSize(PUSB_ENDPOINT_OBJECT Endpoint, SIZE PacketSize);

LOUSTATUS UsbCoreChangeDevicesControlEndpointPacketSize(PUSB_DEVICE_OBJECT UsbDevice, SIZE PacketSize);

#endif