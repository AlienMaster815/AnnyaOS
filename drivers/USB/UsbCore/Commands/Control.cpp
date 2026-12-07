#include "../UsbCore.h"

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetAddress(
    PUSB_DEVICE_OBJECT  UsbDevice,
    UINT8               Address
){
    if((!UsbDevice) || (!Address)){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_TRANSFER_OBJECT Transfer;
    LOUSTATUS Status = _UsbCoreDeviceRequestSetAddressStart(&Transfer, UsbDevice, Address);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    return _UsbCoreDeviceRequestSetAddressEnd(Transfer);
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestGetDescriptor(
    PUSB_DEVICE_OBJECT  UsbDevice,
    UINT8               DescriptorType,
    UINT8               DescriptorIndex,
    UINT16              LanguageID, //or zero
    UINT16              DescriptorLength,
    PVOID               Data
){
    if((!UsbDevice) || (!DescriptorLength) || (!Data)){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_TRANSFER_OBJECT TransferObject;
    LOUSTATUS Status = _UsbCoreDeviceRequestGetDescriptorStart(
        &TransferObject, 
        UsbDevice,
        DescriptorType,
        DescriptorIndex,
        LanguageID,
        DescriptorLength
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    return _UsbCoreDeviceRequestGetDescriptorEnd(TransferObject, Data, DescriptorLength);
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetDescriptor(
    PUSB_DEVICE_OBJECT  UsbDevice,
    UINT8               DescriptorType,
    UINT8               DescriptorIndex,
    UINT16              LanguageID, //or zero
    UINT16              DescriptorLength,
    PVOID               Data
){
    if((!UsbDevice) || (!DescriptorLength) || (!Data)){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_TRANSFER_OBJECT TransferObject;
    LOUSTATUS Status;
    Status = _UsbCoreDeviceRequestSetDescriptorStart(
        &TransferObject, 
        UsbDevice,
        DescriptorType,
        DescriptorIndex,
        LanguageID,
        DescriptorLength,
        Data
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    return _UsbCoreDeviceRequestSetDescriptorEnd(TransferObject);
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestGetConfiguration(
    PUSB_DEVICE_OBJECT  UsbDevice,
    UINT8*              OutConfig 
){
    if((!UsbDevice) || (!OutConfig)){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_TRANSFER_OBJECT TransferObject;
    LOUSTATUS Status = _UsbCoreDeviceRequestGetConfigurationStart(
        &TransferObject, 
        UsbDevice
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    return _UsbCoreDeviceRequestGetConfigurationEnd(TransferObject, OutConfig);
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestSetConfiguration(
    PUSB_DEVICE_OBJECT  UsbDevice,
    UINT8               OutConfig 
){
    if(!UsbDevice){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_TRANSFER_OBJECT TransferObject;
    LOUSTATUS Status = _UsbCoreDeviceRequestSetConfigurationStart(
        &TransferObject, 
        UsbDevice,
        OutConfig
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    return _UsbCoreDeviceRequestSetConfigurationEnd(TransferObject);
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestGetInterface(
    PUSB_DEVICE_OBJECT  UsbDevice,
    UINT16              Interface,
    UINT8*              OutSetting
){
    PUSB_TRANSFER_OBJECT TransferObject;
    LOUSTATUS Status = _UsbCoreDeviceRequestGetInterfaceStart(
        &TransferObject, 
        UsbDevice, 
        Interface
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    return _UsbCoreDeviceRequestGetInterfaceEnd(TransferObject, OutSetting);
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestSetInterface(
    PUSB_DEVICE_OBJECT  UsbDevice,
    UINT16              Interface,
    UINT16              OutSetting
){
    PUSB_TRANSFER_OBJECT TransferObject;
    LOUSTATUS Status = _UsbCoreDeviceRequestSetInterfaceStart(
        &TransferObject, 
        UsbDevice, 
        Interface,
        OutSetting
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    return _UsbCoreDeviceRequestSetInterfaceEnd(TransferObject);
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestClearFeature(
    PUSB_DEVICE_OBJECT  UsbDevice,
    UINT8               Recipient,
    UINT16              FeatureSelector,
    UINT16              Zie
){
    PUSB_TRANSFER_OBJECT TransferObject;
    LOUSTATUS Status = _UsbCoreDeviceRequestClearFeatureStart(
        &TransferObject, 
        UsbDevice, 
        Recipient,
        FeatureSelector,
        Zie
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    return _UsbCoreDeviceRequestClearFeatureEnd(TransferObject);
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestSetFeature(
    PUSB_DEVICE_OBJECT  UsbDevice,
    UINT8               Recipient,
    UINT16              FeatureSelector,
    UINT8               TestSelector,
    UINT16              Zie
){
    PUSB_TRANSFER_OBJECT TransferObject;
    LOUSTATUS Status = _UsbCoreDeviceRequestSetFeatureStart(
        &TransferObject, 
        UsbDevice, 
        Recipient,
        FeatureSelector,
        TestSelector,
        Zie
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    return _UsbCoreDeviceRequestSetFeatureEnd(TransferObject);
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestGetStatus(
    PUSB_DEVICE_OBJECT  UsbDevice,
    UINT8               Recipient,
    UINT16              Zie,
    UINT16*             Out
){
    PUSB_TRANSFER_OBJECT TransferObject;
    LOUSTATUS Status = _UsbCoreDeviceRequestGetStatusStart(&TransferObject, UsbDevice, Recipient, Zie);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    return _UsbCoreDeviceRequestGetStatusEnd(TransferObject, Out);
}


DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestSyncFrame(
    PUSB_DEVICE_OBJECT  UsbDevice,
    UINT8               Recipient,
    UINT16              Endpoint,
    UINT16*             Out
){
    PUSB_TRANSFER_OBJECT TransferObject;
    LOUSTATUS Status = _UsbCoreDeviceRequestSyncFrameStart(&TransferObject, UsbDevice, Endpoint);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    return _UsbCoreDeviceRequestSyncFrameEnd(TransferObject, Out);
}