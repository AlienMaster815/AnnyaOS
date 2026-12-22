#include "UsbCore.h"

DRIVER_EXPORT
LOUSTATUS UsbCoreGetDeviceConfigurationDescriptor(
    PUSB_DEVICE_OBJECT  UsbDevice, 
    PVOID*              DataOut, 
    SIZE*               SizeOut,
    SIZE                ConfigurationID
){
    if((!UsbDevice) || (!DataOut)){
        return STATUS_INVALID_PARAMETER;
    }
    UINT64 Length; 
    LOUSTATUS Status = UsbCoreDeviceRequestGetDescriptor(
        UsbDevice,
        0x02,
        ConfigurationID,
        0,
        8,
        &Length
    );
    Length = (Length >> 16) & UINT16_MAX;
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreGetDeviceConfigurationDescriptor():Unable To Get Length\n");
        return Status;
    }
    if(!Length){
        LouPrint("UsbCoreGetDeviceConfigurationDescriptor():Length Is Null\n");
        return STATUS_IO_DEVICE_ERROR;
    }
    PVOID Data = LouKeMalloc(Length, KERNEL_GENERIC_MEMORY);
    if(!Data){
        LouPrint("UsbCoreGetDeviceConfigurationDescriptor():Could Not Allocate Data\n");
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    Status = UsbCoreDeviceRequestGetDescriptor(
        UsbDevice,
        0x02,
        ConfigurationID,
        0,
        Length,
        Data
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreGetDeviceConfigurationDescriptor():Could Not Read Full Descriptor\n");
        LouKeFree(Data);
        return Status;
    }
    if(SizeOut){
        *SizeOut = Length;
    }
    *DataOut = Data;
    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS UsbCorePutDeviceConfigurationDescriptor(
    PVOID               Data
){
    if(!Data){
        return STATUS_INVALID_PARAMETER;
    }
    LouKeFree(Data);
    return STATUS_SUCCESS;
}