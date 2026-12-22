#include "../UsbCore.h"

LOUSTATUS _UsbCoreDeviceRequestSetAddressStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   Address
){
    LOUSTATUS Status = UsbCoreAllocateUsbControlTransfer(
        OutObject,
        UsbDevice,
        &UsbDevice->DefaultControlPipe,
        USB_TRANSFER_FLAG_NO_DATA,
        0,
        0
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    PUSB_TRANSFER_OBJECT NewTransfer = *OutObject;
    UINT8* Setup = (UINT8*)NewTransfer->SetupData;
    
    //Request Type
    Setup[0] = 0x00;
    
    //Request
    Setup[1] = USB_DEVREQ_REQUEST_SET_ADDRESS; 
    
    //value
    Setup[2] = Address;
    Setup[3]  = 0x00;
    
    //index
    Setup[4]  = 0x00;
    Setup[5]  = 0x00;
    
    //length
    Setup[6]  = 0x00;
    Setup[7]  = 0x00;

    UsbCoreCommitUsbTransferToCommandEngine(NewTransfer, 5000);

    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetAddressStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   Address
){
    if((!OutObject) || (!UsbDevice) || (!Address)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSetAddressStart(OutObject, UsbDevice, Address);
}


LOUSTATUS _UsbCoreDeviceRequestGetDescriptorStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   DescriptorType,
    UINT8                   DescriptorIndex,
    UINT16                  LanguageID, //or zero
    UINT16                  DescriptorLength
){
    LOUSTATUS Status = UsbCoreAllocateUsbControlTransfer(
        OutObject,
        UsbDevice,
        &UsbDevice->DefaultControlPipe,
        USB_TRANSFER_FLAG_NONE,
        DescriptorLength,
        64
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    PUSB_TRANSFER_OBJECT NewTransfer = *OutObject;
    UINT8* Setup = (UINT8*)NewTransfer->SetupData;

    Setup[0] = 0x80;
    Setup[1] = USB_DEVREQ_REQUEST_GET_DESCRIPTOR;
    Setup[2] = DescriptorIndex;
    Setup[3] = DescriptorType;
    Setup[4] = LanguageID & 0xFF;
    Setup[5] = (LanguageID >> 8) & 0xFF;
    Setup[6] = DescriptorLength & 0xFF;
    Setup[7] = (DescriptorLength >> 8) & 0xFF;
        
    Status = UsbCoreCommitUsbTransferToCommandEngine(NewTransfer, 5000);
    if(Status != STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(NewTransfer);   
        return Status;
    }

    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestGetDescriptorStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   DescriptorType,
    UINT8                   DescriptorIndex,
    UINT16                  LanguageID, //or zero
    UINT16                  DescriptorLength
){

    return _UsbCoreDeviceRequestGetDescriptorStart(
        OutObject,
        UsbDevice,
        DescriptorType,
        DescriptorIndex,
        LanguageID,
        DescriptorLength
    );
}

LOUSTATUS _UsbCoreDeviceRequestSetDescriptorStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   DescriptorType,
    UINT8                   DescriptorIndex,
    UINT16                  LanguageID, //or zero
    UINT16                  DescriptorLength,
    PVOID                   Data
){
    LOUSTATUS Status = UsbCoreAllocateUsbControlTransfer(
        OutObject,
        UsbDevice,
        &UsbDevice->DefaultControlPipe,
        USB_TRANSFER_FLAG_DATA_OUT,
        DescriptorLength,
        64
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    PUSB_TRANSFER_OBJECT NewTransfer = *OutObject;
    UINT8* Setup = (UINT8*)NewTransfer->SetupData;

    Status = LouKeDmaTransferMemCopy(NewTransfer->Transfer, 0, DescriptorLength, Data, true);
    if(Status != STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(NewTransfer);   
        return Status;
    }

    Setup[0] = 0x00;
    Setup[1] = USB_DEVREQ_REQUEST_SET_DESCRIPTOR;
    Setup[2] = DescriptorIndex;
    Setup[3] = DescriptorType;
    Setup[4] = LanguageID & 0xFF;
    Setup[5] = (LanguageID >> 8) & 0xFF;
    Setup[6] = DescriptorLength & 0xFF;
    Setup[7] = (DescriptorLength >> 8) & 0xFF;
        
    Status = UsbCoreCommitUsbTransferToCommandEngine(NewTransfer, 5000);
    if(Status != STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(NewTransfer);   
        return Status;
    }

    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetDescriptorStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   DescriptorType,
    UINT8                   DescriptorIndex,
    UINT16                  LanguageID, //or zero
    UINT16                  DescriptorLength,
    PVOID                   Data
){
    if((!OutObject) || (!UsbDevice) || (!DescriptorLength) || (!Data)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSetDescriptorStart(
        OutObject,
        UsbDevice,
        DescriptorType,
        DescriptorIndex,
        LanguageID,
        DescriptorLength,
        Data
    );
}

LOUSTATUS _UsbCoreDeviceRequestGetConfigurationStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice
){
    LOUSTATUS Status = UsbCoreAllocateUsbControlTransfer(
        OutObject,
        UsbDevice,
        &UsbDevice->DefaultControlPipe,
        USB_TRANSFER_FLAG_NONE,
        1,
        64
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    PUSB_TRANSFER_OBJECT NewTransfer = *OutObject;
    UINT8* Setup = (UINT8*)NewTransfer->SetupData;

    Setup[0] = 0x80;
    Setup[1] = USB_DEVREQ_REQUEST_GET_CONFIGURATION;
    Setup[2] = 0;
    Setup[3] = 0;
    Setup[4] = 0;
    Setup[5] = 0;
    Setup[6] = 1;
    Setup[7] = 0;
        
    Status = UsbCoreCommitUsbTransferToCommandEngine(NewTransfer, 5000);
    if(Status != STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(NewTransfer);   
        return Status;
    }

    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS UsbCoreDeviceRequestGetConfigurationStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice
){
    if((!OutObject) || (!UsbDevice)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestGetConfigurationStart(
        OutObject,
        UsbDevice
    );
}

LOUSTATUS _UsbCoreDeviceRequestSetConfigurationStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT8 OutConfig){
    LOUSTATUS Status = UsbCoreAllocateUsbControlTransfer(
        OutObject,
        UsbDevice,
        &UsbDevice->DefaultControlPipe,
        USB_TRANSFER_FLAG_NO_DATA,
        0,
        0
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    PUSB_TRANSFER_OBJECT NewTransfer = *OutObject;
    UINT8* Setup = (UINT8*)NewTransfer->SetupData;

    Setup[0] = 0x00;
    Setup[1] = USB_DEVREQ_REQUEST_SET_CONFIGURATION;
    Setup[2] = OutConfig;
    Setup[3] = 0;
    Setup[4] = 0;
    Setup[5] = 0;
    Setup[6] = 0;
    Setup[7] = 0;
        
    Status = UsbCoreCommitUsbTransferToCommandEngine(NewTransfer, 5000);
    if(Status != STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(NewTransfer);   
        return Status;
    }

    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetConfigurationStart(PUSB_TRANSFER_OBJECT* OutObject, PUSB_DEVICE_OBJECT UsbDevice, UINT8 OutConfig){
    if((!OutObject) || (!UsbDevice)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSetConfigurationStart(OutObject, UsbDevice, OutConfig);
}

LOUSTATUS 
_UsbCoreDeviceRequestGetInterfaceStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT16                  Interface
){
    LOUSTATUS Status = UsbCoreAllocateUsbControlTransfer(
        OutObject,
        UsbDevice,
        &UsbDevice->DefaultControlPipe,
        USB_TRANSFER_FLAG_NONE,
        1,
        64
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    PUSB_TRANSFER_OBJECT NewTransfer = *OutObject;
    UINT8* Setup = (UINT8*)NewTransfer->SetupData;

    Setup[0] = 0x81;
    Setup[1] = USB_DEVREQ_REQUEST_GET_INTERFACE;
    Setup[2] = 0;
    Setup[3] = 0;
    Setup[4] = Interface & 0xFF;
    Setup[5] = (Interface >> 8) & 0xFF;
    Setup[6] = 1;
    Setup[7] = 0;

    Status = UsbCoreCommitUsbTransferToCommandEngine(NewTransfer, 5000);
    if(Status != STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(NewTransfer);   
        return Status;
    }

    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestGetInterfaceStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT16                  Interface
){
    if((!OutObject) || (!UsbDevice)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestGetInterfaceStart(
        OutObject,
        UsbDevice,
        Interface
    );
}

LOUSTATUS 
_UsbCoreDeviceRequestSetInterfaceStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT16                  Interface,
    UINT16                  AlternateSetting
){
    LOUSTATUS Status = UsbCoreAllocateUsbControlTransfer(
        OutObject,
        UsbDevice,
        &UsbDevice->DefaultControlPipe,
        USB_TRANSFER_FLAG_NO_DATA,
        0,
        0
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    PUSB_TRANSFER_OBJECT NewTransfer = *OutObject;
    UINT8* Setup = (UINT8*)NewTransfer->SetupData;

    Setup[0] = 0x01;
    Setup[1] = USB_DEVREQ_REQUEST_SET_INTERFACE;
    Setup[2] = AlternateSetting & 0xFF;
    Setup[3] = (AlternateSetting >> 8) & 0xFF;
    Setup[4] = Interface & 0xFF;
    Setup[5] = (Interface >> 8) & 0xFF;
    Setup[6] = 0;
    Setup[7] = 0;

    Status = UsbCoreCommitUsbTransferToCommandEngine(NewTransfer, 5000);
    if(Status != STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(NewTransfer);   
        return Status;
    }

    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSetInterfaceStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT16                  AlternateSetting,
    UINT16                  Interface
){
    if((!OutObject) || (!UsbDevice)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSetInterfaceStart(
        OutObject,
        UsbDevice,
        Interface,
        AlternateSetting
    );
}


LOUSTATUS
_UsbCoreDeviceRequestClearFeatureStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   Recipient,
    UINT16                  FeatureSelector,
    UINT16                  Zie //Zero, Interface, or Endpoint
){
    LOUSTATUS Status = UsbCoreAllocateUsbControlTransfer(
        OutObject,
        UsbDevice,
        &UsbDevice->DefaultControlPipe,
        USB_TRANSFER_FLAG_NO_DATA,
        0,
        0
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    PUSB_TRANSFER_OBJECT NewTransfer = *OutObject;
    UINT8* Setup = (UINT8*)NewTransfer->SetupData;

    Setup[0] = Recipient;
    Setup[1] = USB_DEVREQ_REQUEST_CLEAR_FEATURE;
    Setup[2] = FeatureSelector & 0xFF;
    Setup[3] = (FeatureSelector >> 8) & 0xFF;
    Setup[4] = Zie & 0xFF;
    Setup[5] = (Zie >> 8) & 0xFF;
    Setup[6] = 0;
    Setup[7] = 0;

    Status = UsbCoreCommitUsbTransferToCommandEngine(NewTransfer, 5000);
    if(Status != STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(NewTransfer);   
        return Status;
    }

    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestClearFeatureStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   Recipient,
    UINT16                  FeatureSelector,
    UINT16                  Zie //Zero, Interface, or Endpoint
){
    if((!OutObject) || (!UsbDevice)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestClearFeatureStart(
        OutObject,
        UsbDevice,
        Recipient,
        FeatureSelector,
        Zie
    );
}

LOUSTATUS
_UsbCoreDeviceRequestSetFeatureStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   Recipient,
    UINT16                  FeatureSelector,
    UINT8                   TestSelector,
    UINT16                  Zie //Zero, Interface, or Endpoint
){
    LOUSTATUS Status = UsbCoreAllocateUsbControlTransfer(
        OutObject,
        UsbDevice,
        &UsbDevice->DefaultControlPipe,
        USB_TRANSFER_FLAG_NO_DATA,
        0,
        0
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    PUSB_TRANSFER_OBJECT NewTransfer = *OutObject;
    UINT8* Setup = (UINT8*)NewTransfer->SetupData;



    Setup[0] = Recipient;
    Setup[1] = USB_DEVREQ_REQUEST_SET_FEATURE;
    Setup[2] = FeatureSelector & 0xFF;
    Setup[3] = (FeatureSelector >> 8) & 0xFF;
    if(FeatureSelector == USB_FEATURE_SELECTOR_TEST_MODE){
        Setup[4] = Zie & 0xFF;
        Setup[5] = TestSelector;
    }else{
        Setup[4] = Zie & 0xFF;
        Setup[5] = (Zie >> 8) & 0xFF;
    }
    Setup[6] = 0;
    Setup[7] = 0;

    Status = UsbCoreCommitUsbTransferToCommandEngine(NewTransfer, 5000);
    if(Status != STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(NewTransfer);   
        return Status;
    }

    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreDeviceRequestSetFeatureStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   Recipient,
    UINT16                  FeatureSelector,
    UINT8                   TestSelector,
    UINT16                  Zie //Zero, Interface, or Endpoint
){
    if((!OutObject) || (!UsbDevice)){
        return STATUS_INVALID_PARAMETER;       
    }
    return _UsbCoreDeviceRequestSetFeatureStart(
        OutObject,
        UsbDevice,
        Recipient,
        FeatureSelector,
        TestSelector,
        Zie
    );
}

LOUSTATUS 
_UsbCoreDeviceRequestGetStatusStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   Recipient,
    UINT16                  Zie //Zero, Interface, or Endpoint 
){
    LOUSTATUS Status = UsbCoreAllocateUsbControlTransfer(
        OutObject,
        UsbDevice,
        &UsbDevice->DefaultControlPipe,
        USB_TRANSFER_FLAG_NO_DATA,
        2,
        64
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    PUSB_TRANSFER_OBJECT NewTransfer = *OutObject;
    UINT8* Setup = (UINT8*)NewTransfer->SetupData;

    Setup[0] = 0x80 | Recipient;
    Setup[1] = USB_DEVREQ_REQUEST_GET_STATUS;
    Setup[2] = 0;
    Setup[3] = 0;
    Setup[4] = Zie & 0xFF;
    Setup[5] = (Zie >> 8) & 0xFF;
    Setup[6] = 2;
    Setup[7] = 0;

    Status = UsbCoreCommitUsbTransferToCommandEngine(NewTransfer, 5000);
    if(Status != STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(NewTransfer);   
        return Status;
    }

    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestGetStatusStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT8                   Recipient,
    UINT16                  Zie //Zero, Interface, or Endpoint 
){
    if((!OutObject) || (!UsbDevice)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestGetStatusStart(
        OutObject,
        UsbDevice,
        Recipient,
        Zie 
    );
}

LOUSTATUS 
_UsbCoreDeviceRequestSyncFrameStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT16                  Endpoint
){

    LOUSTATUS Status = UsbCoreAllocateUsbControlTransfer(
        OutObject,
        UsbDevice,
        &UsbDevice->DefaultControlPipe,
        USB_TRANSFER_FLAG_NO_DATA,
        2,
        64
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    PUSB_TRANSFER_OBJECT NewTransfer = *OutObject;
    UINT8* Setup = (UINT8*)NewTransfer->SetupData;

    Setup[0] = 0x82;
    Setup[1] = USB_DEVREQ_REQUEST_SYNC_FRAME;
    Setup[2] = 0;
    Setup[3] = 0;
    Setup[4] = Endpoint & 0xFF;
    Setup[5] = (Endpoint >> 8) & 0xFF;
    Setup[6] = 2;
    Setup[7] = 0;

    Status = UsbCoreCommitUsbTransferToCommandEngine(NewTransfer, 5000);
    if(Status != STATUS_SUCCESS){
        UsbCoreFreeUsbControlTransfer(NewTransfer);   
        return Status;
    }

    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS 
UsbCoreDeviceRequestSyncFrameStart(
    PUSB_TRANSFER_OBJECT*   OutObject,
    PUSB_DEVICE_OBJECT      UsbDevice,
    UINT16                  Endpoint
){
    if((!OutObject) || (!UsbDevice)){
        return STATUS_INVALID_PARAMETER;
    }
    return _UsbCoreDeviceRequestSyncFrameStart(OutObject, UsbDevice, Endpoint);
}