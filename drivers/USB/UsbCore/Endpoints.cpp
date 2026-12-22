#include "UsbCore.h"

DRIVER_EXPORT SIZE UsbCoreGetEndpointId(PUSB_ENDPOINT_OBJECT EndpointObject){
    return EndpointObject->PipeObject->PipeID;
}

DRIVER_EXPORT SIZE UsbCoreGetEndpointDeviceAddress(PUSB_ENDPOINT_OBJECT EndpointObject){
    return EndpointObject->PipeObject->UsbDevice->DeviceAddress;
}

PUSB_HCD_OBJECT UsbGetHcdObjectFromEndpoint(PUSB_ENDPOINT_OBJECT EndpointObject){
    return EndpointObject->PipeObject->UsbDevice->Hcd;
}

DRIVER_EXPORT ULONG UsbCoreGetPortFromEndpoint(PUSB_ENDPOINT_OBJECT EndpointObject){
    return EndpointObject->PipeObject->UsbDevice->PortNumber;
}

LOUSTATUS UsbCoreCreateDualDirectionEndpoint(PUSB_PIPE_OBJECT Pipe){
    LOUSTATUS Status;
    if(!(Pipe->PipeFlags & USB_PIPE_FLAGS_HAS_DUAL_DIRECTION)){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_ENDPOINT_OBJECT InputEndpoint = Pipe->EndpointObject[USB_PIPE_FLAGS_IOFLAG_TO_VECTOR(USB_PIPE_FLAGS_HAS_INPUT)];
    if(!InputEndpoint){
        return STATUS_UNSUCCESSFUL;
    }   
    InputEndpoint->PipeObject = Pipe;
    InputEndpoint->Direction = USB_ENDPOINT_DIRECTION_IO;
    InputEndpoint->MaxPacketSize = 8;
    PUSB_HCD_OBJECT HcdObject = UsbGetHcdObjectFromEndpoint(InputEndpoint);
    
    if(HcdObject->Operations->HcdCreateEndpoint){
        Status = HcdObject->Operations->HcdCreateEndpoint(HcdObject, InputEndpoint);
        if(Status != STATUS_SUCCESS){
            LouPrint("UsbCoreCreateDualDirectionEndpoint():Unable To Create Endpoint\n");
            return Status;
        }
    }
    //LouPrint("UsbCoreCreateDualDirectionEndpoint():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}

LOUSTATUS UsbCoreDestroyDualDirectionEndpoint(PUSB_PIPE_OBJECT Pipe){
    LOUSTATUS Status;
    if(!(Pipe->PipeFlags & USB_PIPE_FLAGS_HAS_DUAL_DIRECTION)){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_ENDPOINT_OBJECT InputEndpoint = Pipe->EndpointObject[USB_PIPE_FLAGS_IOFLAG_TO_VECTOR(USB_PIPE_FLAGS_HAS_INPUT)];
    if(!InputEndpoint){
        return STATUS_UNSUCCESSFUL;
    }   
    PUSB_HCD_OBJECT HcdObject = UsbGetHcdObjectFromEndpoint(InputEndpoint);

    if(HcdObject->Operations->HcdDestroyEndpoint){
        Status = HcdObject->Operations->HcdDestroyEndpoint(InputEndpoint);
        if(Status != STATUS_SUCCESS){
            LouPrint("UsbCoreDestroyDualDirectionEndpoint():Unable To Destroy Endpoint\n");
            return Status;
        }
    }

    InputEndpoint->PipeObject = 0x00;
    InputEndpoint->MaxPacketSize = 0x00;

    //LouPrint("UsbCoreDestroyDualDirectionEndpoint():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}

LOUSTATUS UsbCoreCreateDefaultInEndpoint(PUSB_PIPE_OBJECT Pipe){
    LOUSTATUS Status;
    if((!(USB_PIPE_FLAGS_GET_INOUT(Pipe->PipeFlags) & USB_PIPE_FLAGS_HAS_INPUT)) || (Pipe->PipeFlags & USB_PIPE_FLAGS_HAS_DUAL_DIRECTION)){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_ENDPOINT_OBJECT InputEndpoint = Pipe->EndpointObject[USB_PIPE_FLAGS_IOFLAG_TO_VECTOR(USB_PIPE_FLAGS_HAS_INPUT)];
    if(!InputEndpoint){
        return STATUS_UNSUCCESSFUL;
    }   
    InputEndpoint->PipeObject = Pipe;
    InputEndpoint->Direction = USB_ENDPOINT_DIRECTION_IN;
    InputEndpoint->MaxPacketSize = 8;

    PUSB_HCD_OBJECT HcdObject = UsbGetHcdObjectFromEndpoint(InputEndpoint);
    
    if(HcdObject->Operations->HcdCreateEndpoint){
        Status = HcdObject->Operations->HcdCreateEndpoint(HcdObject, InputEndpoint);
        if(Status != STATUS_SUCCESS){
            LouPrint("UsbCoreCreateDefaultInEndpoint():Unable To Create Endpoint\n");
            return Status;
        }
    }
    LouPrint("UsbCoreCreateDefaultInEndpoint():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}

LOUSTATUS UsbCoreCreateDefaultOutEndpoint(PUSB_PIPE_OBJECT Pipe){
    LOUSTATUS Status;
    if((!(USB_PIPE_FLAGS_GET_INOUT(Pipe->PipeFlags) & USB_PIPE_FLAGS_HAS_OUTPUT)) || (Pipe->PipeFlags & USB_PIPE_FLAGS_HAS_DUAL_DIRECTION)){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_ENDPOINT_OBJECT OutputEndpoint = Pipe->EndpointObject[USB_PIPE_FLAGS_IOFLAG_TO_VECTOR(USB_PIPE_FLAGS_HAS_OUTPUT)];
    if(!OutputEndpoint){
        return STATUS_UNSUCCESSFUL;
    }   
    OutputEndpoint->PipeObject = Pipe;
    OutputEndpoint->Direction = USB_ENDPOINT_DIRECTION_OUT;
    OutputEndpoint->MaxPacketSize = 8;


    PUSB_HCD_OBJECT HcdObject = UsbGetHcdObjectFromEndpoint(OutputEndpoint);
    
    if(HcdObject->Operations->HcdCreateEndpoint){
        Status = HcdObject->Operations->HcdCreateEndpoint(HcdObject, OutputEndpoint);
        if(Status != STATUS_SUCCESS){
            LouPrint("UsbCoreCreateDefaultOutEndpoint():Unable To Create Endpoint\n");
            return Status;
        }
    }
    LouPrint("UsbCoreCreateDefaultOutEndpoint():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}

LOUSTATUS
UsbCoreChangeEndpointPacketSize(
    PUSB_ENDPOINT_OBJECT    Endpoint,
    SIZE                    PacketSize
){
    if((!Endpoint) || (!PacketSize)){
        return STATUS_INVALID_PARAMETER;
    }
    return Endpoint->PipeObject->UsbDevice->Hcd->Operations->HcdChangeEndpointPacketSize(Endpoint, PacketSize);
}

LOUSTATUS UsbCoreChangeDevicesControlEndpointPacketSize(
    PUSB_DEVICE_OBJECT  UsbDevice,
    SIZE                PacketSize
){
    if(!UsbDevice){
        return STATUS_INVALID_PARAMETER;
    }
    PUSB_PIPE_OBJECT Pipe = &UsbDevice->DefaultControlPipe;
    PUSB_ENDPOINT_OBJECT ControlEndpoint = Pipe->EndpointObject[USB_PIPE_FLAGS_IOFLAG_TO_VECTOR(USB_PIPE_FLAGS_HAS_INPUT)];
    if(!ControlEndpoint){
        return STATUS_UNSUCCESSFUL;
    }   
    return UsbCoreChangeEndpointPacketSize(ControlEndpoint, PacketSize);
}

DRIVER_EXPORT BOOLEAN UsbCoreEndpointDeviceHandlingDisconnect(PUSB_ENDPOINT_OBJECT Endpoint){
    LouPrint("UsbCoreEndpointDeviceHandlingDisconnect()\n");
    while(1);
    return false;
}
