#include "UsbCore.h"


PUSB_DEVICE_OBJECT UsbCoreGetDeviceFromEndpoint(PUSB_ENDPOINT_OBJECT EndpointObject){
    return EndpointObject->PipeObject->UsbDevice;
}

LOUSTATUS 
UsbCoreCreateDefaultUsbDeviceObject(
    PUSB_HCD_OBJECT HostObject
){
    HostObject->DefaultDevice.Hcd = HostObject;
    HostObject->DefaultDevice.DeviceAddress = 0;
    return UsbCoreCreateDefaultControlPipe(&HostObject->DefaultDevice);
}



LOUSTATUS
UsbCoreInitializeBootUsbDevice(
    PUSB_DEVICE_OBJECT DeviceObject
){
    LouPrint("UsbCoreInitializeBootUsbDevice()\n");
    LOUSTATUS Status;
    PUSB_DEVICE_UCD_PRIVATE_DATA NewPrivateData = LouKeMallocType(USB_DEVICE_UCD_PRIVATE_DATA, KERNEL_GENERIC_MEMORY);
    if(!NewPrivateData){
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    PUSB_DEVICE_DESCRIPTOR_CACHE_OBJECT DeviceDescriptor = LouKeMallocType(USB_DEVICE_DESCRIPTOR_CACHE_OBJECT, KERNEL_GENERIC_MEMORY);
    if(!DeviceDescriptor){
        Status = STATUS_INSUFFICIENT_RESOURCES;
        goto _NDD_ERROR_OUT;
    }

    UINT8 DevDescLength;
    Status = UsbCoreDeviceRequestGetDescriptor(
        DeviceObject,
        0x01,
        0,
        0,
        1,
        &DevDescLength
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreInitializeBootUsbDevice():Unable To Read Device Descriptor\n");
        return Status;
    }

    DeviceDescriptor->DataSize = DevDescLength;
    DeviceDescriptor->Data = (UINT8*)LouKeMallocEx(DevDescLength, 8, KERNEL_GENERIC_MEMORY);
    Status = UsbCoreDeviceRequestGetDescriptor(
        DeviceObject,
        0x01,
        0,
        0,
        DevDescLength,
        DeviceDescriptor->Data
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreInitializeBootUsbDevice():Unable To Read Full Device Descriptor\n");
        return Status;
    }

    LouPrint("DeviceDescriptor->Data:");
    for(SIZE i = 0 ; i < DevDescLength; i++){
        LouPrint("%h ", DeviceDescriptor->Data[i]);
    }
    LouPrint("\n");


    LouPrint("UsbCoreInitializeBootUsbDevice():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;

_NDD_ERROR_OUT:
    LouKeFree(NewPrivateData);
    return Status;    
}