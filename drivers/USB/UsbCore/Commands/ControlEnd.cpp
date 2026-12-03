#include "../UsbCore.h"

static LOUSTATUS UsbCoreDeviceRequestEndFenceTransfer(
    PUSB_TRANSFER_OBJECT TransferObject
){
    PUSB_HCD_OBJECT HcdObject = TransferObject->UsbDevice->Hcd;
    LOUSTATUS Status = UsbCoreFenceTransferObject(TransferObject);
    if(Status != STATUS_SUCCESS){        
        UsbCoreFreeUsbControlTransfer(TransferObject);
        return Status;
    }
    return HcdObject->Operations->GetTransferStatus(TransferObject);
}

LOUSTATUS _UsbCoreDeviceRequestSetAddressEnd(
    PUSB_TRANSFER_OBJECT    TransferObject
){
    LOUSTATUS Status = UsbCoreDeviceRequestEndFenceTransfer(TransferObject);
    if(Status == STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(TransferObject);
    }
    return Status;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetAddressEnd(
    PUSB_TRANSFER_OBJECT    TransferObject
){
    if(!TransferObject){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSetAddressEnd(TransferObject);
}

LOUSTATUS _UsbCoreDeviceRequestGetDescriptorEnd(
    PUSB_TRANSFER_OBJECT    TransferObject,
    PVOID                   Data,
    SIZE                    DataLength
){
    LOUSTATUS Status = UsbCoreDeviceRequestEndFenceTransfer(TransferObject);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    Status = LouKeDmaTransferMemCopy(TransferObject->Transfer, 0, DataLength, Data, false);
    UsbCoreFreeUsbControlTransfer(TransferObject);
    return Status;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestGetDescriptorEnd(
    PUSB_TRANSFER_OBJECT    TransferObject,
    PVOID                   Data,
    SIZE                    DataLength
){
    if((!TransferObject) || (!Data) || (!DataLength)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestGetDescriptorEnd(
        TransferObject,
        Data,
        DataLength
    );
}

LOUSTATUS _UsbCoreDeviceRequestSetDescriptorEnd(PUSB_TRANSFER_OBJECT TransferObject){
    LOUSTATUS Status = UsbCoreDeviceRequestEndFenceTransfer(TransferObject);
    if(Status == STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(TransferObject);
    }
    return Status;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetDescriptorEnd(PUSB_TRANSFER_OBJECT TransferObject){
    if(!TransferObject){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSetDescriptorEnd(TransferObject);
}

LOUSTATUS 
_UsbCoreDeviceRequestGetConfigurationEnd(
    PUSB_TRANSFER_OBJECT    TransferObject,
    UINT8*                  OutConfig
){
    LOUSTATUS Status = UsbCoreDeviceRequestEndFenceTransfer(TransferObject);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    Status = LouKeDmaTransferMemCopy(TransferObject->Transfer, 0, 1, OutConfig, false);
    UsbCoreFreeUsbControlTransfer(TransferObject);
    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestGetConfigurationEnd(
    PUSB_TRANSFER_OBJECT    TransferObject,
    UINT8*                  OutConfig
){
    if((!TransferObject) || (!OutConfig)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestGetConfigurationEnd(
        TransferObject,
        OutConfig
    );
}

LOUSTATUS 
_UsbCoreDeviceRequestSetConfigurationEnd(PUSB_TRANSFER_OBJECT TransferObject){
    LOUSTATUS Status = UsbCoreDeviceRequestEndFenceTransfer(TransferObject);
    if(Status == STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(TransferObject);
    }
    return STATUS_INVALID_PARAMETER;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetConfigurationEnd(PUSB_TRANSFER_OBJECT TransferObject){
    if(!TransferObject){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSetConfigurationEnd(TransferObject);
}

LOUSTATUS
_UsbCoreDeviceRequestGetInterfaceEnd(
    PUSB_TRANSFER_OBJECT    TransferObject,
    UINT8*                  OutSetting
){
    LOUSTATUS Status = UsbCoreDeviceRequestEndFenceTransfer(TransferObject);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    Status = LouKeDmaTransferMemCopy(TransferObject->Transfer, 0, 1, OutSetting, false);
    UsbCoreFreeUsbControlTransfer(TransferObject);
    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestGetInrerfaceEnd(
    PUSB_TRANSFER_OBJECT    TransferObject,
    UINT8*                  OutSetting
){
    if((!TransferObject) || (!OutSetting)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestGetInterfaceEnd(TransferObject, OutSetting);
}

LOUSTATUS 
_UsbCoreDeviceRequestSetInterfaceEnd(PUSB_TRANSFER_OBJECT TransferObject){
    LOUSTATUS Status = UsbCoreDeviceRequestEndFenceTransfer(TransferObject);
    if(Status == STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(TransferObject);
    }
    return STATUS_INVALID_PARAMETER;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetInterfaceEnd(PUSB_TRANSFER_OBJECT TransferObject){
    if(!TransferObject){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSetInterfaceEnd(TransferObject);
}