#include "UsbCore.h"

PUSB_TRANSFER_OBJECT UsbCoreAllocateUsbTransferObject(){
    return (PUSB_TRANSFER_OBJECT)LouKeAllocateFastObject("USB_TRANSFER_OBJECT");
}

void UsbCoreFreeUsbTransferObject(PUSB_TRANSFER_OBJECT Transfer){
    LouKeFreeFastObject("USB_TRANSFER_OBJECT", Transfer);
}

PUSB_DEVICE_HOTPLUG_WORK UsbCoreAllocateDeviceHotplugWork(){
    return (PUSB_DEVICE_HOTPLUG_WORK)LouKeAllocateFastObject("USB_DEVICE_HOTPLUG_WORK");
}

void UsbCoreFreeDeviceHotplugWork(PUSB_DEVICE_HOTPLUG_WORK Work){
    LouKeFreeFastObject("USB_DEVICE_HOTPLUG_WORK", Work);
}

LOUSTATUS
UsbCoreAllocateUsbControlTransfer(
    PUSB_TRANSFER_OBJECT*   OutTransfer,
    PUSB_DEVICE_OBJECT      Device,
    PUSB_PIPE_OBJECT        Pipe,
    ULONG                   TransferFlags,
    SIZE                    DataSize,
    SIZE                    DataAlignment
){
    if((!OutTransfer) || (!Device) || (!Pipe)){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_TRANSFER_OBJECT NewTransferObject = UsbCoreAllocateUsbTransferObject();
    if(!NewTransferObject){
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    NewTransferObject->ObjectType = USB_TRANSFER_OBJECT_CONTROL;
    PUSB_HCD_OBJECT HcdObject = Device->Hcd;

    NewTransferObject->UsbDevice = Device;
    NewTransferObject->Pipe = Pipe;
    NewTransferObject->TransferFlags = TransferFlags;    
    if(DataSize){
        NewTransferObject->SetupData = LouKeDmaDeviceAllocateDmaMemory(&HcdObject->DmaDevice, sizeof(UINT64), GET_ALIGNMENT(UINT64));
        if(!NewTransferObject->SetupData){
            UsbCoreFreeUsbTransferObject(NewTransferObject);
            return STATUS_INSUFFICIENT_RESOURCES;
        }
        NewTransferObject->Transfer = LouKeCreateDmaTransfer(&HcdObject->DmaDevice, DataSize, DataAlignment);
        if(!NewTransferObject->Transfer){
            LouKeDmaDeviceFreeDmaMemory(&HcdObject->DmaDevice, NewTransferObject->SetupData);
            UsbCoreFreeUsbTransferObject(NewTransferObject);
            return STATUS_INSUFFICIENT_RESOURCES;
        }   
        NewTransferObject->TransferSize = DataSize;
    }else{
        NewTransferObject->TransferFlags |= USB_TRANSFER_FLAG_NO_DATA;
        NewTransferObject->Transfer = LouKeCreateDmaTransfer(&HcdObject->DmaDevice, sizeof(UINT64), GET_ALIGNMENT(UINT64));
        if(!NewTransferObject->Transfer){
            UsbCoreFreeUsbTransferObject(NewTransferObject);
            return STATUS_INSUFFICIENT_RESOURCES;
        }
        NewTransferObject->SetupData = LouKeDmaTransferGetOffsetVa(NewTransferObject->Transfer, 0, 0x00);
        NewTransferObject->TransferSize = 0x00;
    }
    *OutTransfer = NewTransferObject;
    return STATUS_SUCCESS;
}

LOUSTATUS
UsbCoreFreeUsbControlTransfer(
    PUSB_TRANSFER_OBJECT Transfer
){
    if((!Transfer) || (Transfer->ObjectType != USB_TRANSFER_OBJECT_CONTROL)){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_HCD_OBJECT HcdObject = Transfer->UsbDevice->Hcd;

    if(Transfer->TransferFlags & USB_TRANSFER_FLAG_NO_DATA){
        LouKeDestroyDmaTransfer(Transfer->Transfer);
    }else{
        LouKeDestroyDmaTransfer(Transfer->Transfer);
        LouKeDmaDeviceFreeDmaMemory(&HcdObject->DmaDevice, Transfer->SetupData);
    }
    UsbCoreFreeUsbTransferObject(Transfer);
    return STATUS_SUCCESS;
}