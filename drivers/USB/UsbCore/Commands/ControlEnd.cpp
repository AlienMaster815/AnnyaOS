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
    Status = HcdObject->Operations->GetTransferStatus(TransferObject);
    if(HcdObject->Operations->CleanupTransfer){
        HcdObject->Operations->CleanupTransfer(TransferObject);
    }
    return Status;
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
    return Status;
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
    return Status;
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
    return Status;
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestGetInterfaceEnd(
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
    return Status;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetInterfaceEnd(PUSB_TRANSFER_OBJECT TransferObject){
    if(!TransferObject){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSetInterfaceEnd(TransferObject);
}

LOUSTATUS _UsbCoreDeviceRequestClearFeatureEnd(PUSB_TRANSFER_OBJECT TransferObject){
    LOUSTATUS Status = UsbCoreDeviceRequestEndFenceTransfer(TransferObject);
    if(Status == STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(TransferObject);
    }
    return Status;
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestClearFeatureEnd(PUSB_TRANSFER_OBJECT TransferObject){
    if(!TransferObject){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestClearFeatureEnd(TransferObject);
}

LOUSTATUS _UsbCoreDeviceRequestSetFeatureEnd(PUSB_TRANSFER_OBJECT TransferObject){
    LOUSTATUS Status = UsbCoreDeviceRequestEndFenceTransfer(TransferObject);
    if(Status == STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(TransferObject);
    }
    return Status;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetFeatureEnd(PUSB_TRANSFER_OBJECT TransferObject){
    if(!TransferObject){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSetFeatureEnd(TransferObject);
}

LOUSTATUS
_UsbCoreDeviceRequestGetStatusEnd(
    PUSB_TRANSFER_OBJECT    TransferObject,
    UINT16*                 Out
){
    LOUSTATUS Status = UsbCoreDeviceRequestEndFenceTransfer(TransferObject);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    Status = LouKeDmaTransferMemCopy(TransferObject->Transfer, 0, 2, Out, false);
    UsbCoreFreeUsbControlTransfer(TransferObject);
    return Status;
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestGetStatusEnd(
    PUSB_TRANSFER_OBJECT    TransferObject,
    UINT16*                 Out
){
    if((!TransferObject) || (!Out)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestGetStatusEnd(TransferObject, Out);
}

LOUSTATUS
_UsbCoreDeviceRequestSyncFrameEnd(
    PUSB_TRANSFER_OBJECT    TransferObject,
    UINT16*                 Out
){
    LOUSTATUS Status = UsbCoreDeviceRequestEndFenceTransfer(TransferObject);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    Status = LouKeDmaTransferMemCopy(TransferObject->Transfer, 0, 2, Out, false);
    UsbCoreFreeUsbControlTransfer(TransferObject);
    return Status;
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestSyncFrameEnd(
    PUSB_TRANSFER_OBJECT    TransferObject,
    UINT16*                 Out
){
    if((!TransferObject) || (!Out)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSyncFrameEnd(TransferObject, Out);
}