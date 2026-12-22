//Copyright GPL-2 Tyler Grenier (2025 - 2026)

#include "UsbCore.h"

void UsbCoreHcdIoQueueManager(PVOID Params);

LOUSTATUS UsbCoreCreateDefaultUsbDeviceObject(PUSB_HCD_OBJECT HostObject);

static ListHeader   UsbDevicesList = {0};
static mutex_t      UsbDevicesListLock = {0};

static ListHeader   UsbHcdList = {0};
static mutex_t      UsbHcdListLock = {0};

static bool RuntimeEnabled = false;

bool UsbCoreIsRuntimeEnabled(){
    return RuntimeEnabled;
}

SIZE 
UsbCoreAllocatePower(
    PUSB_DEVICE_OBJECT  Device,
    SIZE                Power
){
    PUSB_HCD_OBJECT HcdObject = Device->Hcd;
    SIZE Result;
    MutexLock(&HcdObject->PowerWellLock);
    while(Device->Uplink){
        Device = Device->Uplink;
        if((Device->DeviceFlags & (USB_DEVICE_FLAG_HUB_HAS_A_POWER_WELL | USB_DEVICE_FLAG_DEVICE_IS_A_HUB)) == (USB_DEVICE_FLAG_HUB_HAS_A_POWER_WELL | USB_DEVICE_FLAG_DEVICE_IS_A_HUB)){
            break;
        }
    }
    if(Power > Device->RootPowerLeft){
        Result = Device->RootPowerLeft;
    }else{
        Device->RootPowerLeft -= Power;
        Result = 0;
    }
    MutexUnlock(&HcdObject->PowerWellLock);
    return Result;
}

void 
UsbCoreFreePower(
    PUSB_DEVICE_OBJECT  Device,
    SIZE                Power
){
    PUSB_HCD_OBJECT HcdObject = Device->Hcd;
    SIZE Result;
    MutexLock(&HcdObject->PowerWellLock);
    while(Device->Uplink){
        Device = Device->Uplink;
        if((Device->DeviceFlags & (USB_DEVICE_FLAG_HUB_HAS_A_POWER_WELL | USB_DEVICE_FLAG_DEVICE_IS_A_HUB)) == (USB_DEVICE_FLAG_HUB_HAS_A_POWER_WELL | USB_DEVICE_FLAG_DEVICE_IS_A_HUB)){
            break;
        }
    }
    Device->RootPowerLeft += Power;
    MutexUnlock(&HcdObject->PowerWellLock);
}

static LOUSTATUS FreeUsbAddress(
    PUSB_HCD_OBJECT     HcdObject,
    PUSB_DEVICE_OBJECT  DeviceObject
){
    LOUSTATUS Status;
    if(HcdObject->Operations->DeviceFreeAddress){
        Status = HcdObject->Operations->DeviceFreeAddress(HcdObject, DeviceObject);
        if(Status != STATUS_SUCCESS){
            LouPrint("UsbCoreDestroyRoothubDevice():Could Not Free Address\n");
            return Status;
        }
    }else{
        LouPrint("UsbCoreDestroyRoothubDevice()\n");
        while(1);
        LouKeReleaseIdFromRange(HcdObject->DeviceAddresses, DeviceObject->DeviceAddress);
    }
    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS UsbCoreCreateHcdObject(
    PPCI_DEVICE_OBJECT  PDEV,
    ULONG               Flags,
    PVOID               PrivateData,
    PLOUSINE_DMA_DEVICE DmaDevice,
    PUSB_HCD_OPERATIONS Operations
){
    PUSB_HCD_OBJECT NewHcdObject;
    LOUSTATUS Status;
    if((!Operations) || (!DmaDevice)){
        return STATUS_INVALID_PARAMETER;
    }
    NewHcdObject = LouKeMallocType(USB_HCD_OBJECT, KERNEL_GENERIC_MEMORY);
    if(!NewHcdObject){
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    NewHcdObject->PDEV = PDEV;
    NewHcdObject->HcdFlags = Flags;
    NewHcdObject->HcdPrivateData = PrivateData;
    NewHcdObject->Operations = Operations;
    NewHcdObject->DeviceAddresses = LouKeCreateIdentificationRange(1, 127);
    memcpy(&NewHcdObject->DmaDevice, DmaDevice, sizeof(LOUSINE_DMA_DEVICE));

    if(Operations->ResetHcdDevice){
        Status = Operations->ResetHcdDevice(NewHcdObject);
        if(Status != STATUS_SUCCESS){
            LouKeFree(NewHcdObject);
            return Status;
        }
    }

    if(Operations->StartHcdDevice){
        Status = Operations->StartHcdDevice(NewHcdObject);
        if(Status != STATUS_SUCCESS){
            LouKeFree(NewHcdObject);
            return Status;
        }
    }

    NewHcdObject->IoQueueManager = LouKeCreateDemon(
        (PVOID)UsbCoreHcdIoQueueManager,
        (PVOID)NewHcdObject,
        32 * KILOBYTE,
        31
    );
    if(!NewHcdObject->IoQueueManager){
        Operations->StopHcdDevice(NewHcdObject);
        LouKeFree(NewHcdObject);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    MutexLock(&UsbHcdListLock);
    LouKeListAddTail(&NewHcdObject->Peers, &UsbHcdList);
    MutexUnlock(&UsbHcdListLock);
    return STATUS_SUCCESS;
}

LOUSTATUS UsbCoreCreateRoothubDevice(
    PUSB_HCD_OBJECT HcdObject, 
    SIZE            PortNumber
){
    LouPrint("UsbCoreCreateRoothubDevice()\n");
    LOUSTATUS Status; 
    PUSB_DEVICE_OBJECT NewDevice = LouKeMallocType(USB_DEVICE_OBJECT, KERNEL_GENERIC_MEMORY);
    if(!NewDevice){
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    NewDevice->Uplink = 0x00;
    NewDevice->UplinkPort = 0x00;
    NewDevice->PortNumber = PortNumber;
    NewDevice->Hcd = HcdObject;
    UINT8 Version = USBHCD_FLAGS_GET_VERSION(HcdObject->HcdFlags);
    switch(Version){
        case 3:{
            NewDevice->RootPowerLeft = 900;
            break; 
        }
        default:{
            NewDevice->RootPowerLeft = 500;
            break;
        }
    }
    if(HcdObject->Operations->DeviceAllocateAddress){
        Status = HcdObject->Operations->DeviceAllocateAddress(HcdObject, NewDevice);
        if((Status != STATUS_SUCCESS) || (!NewDevice->DeviceAddress)){
            goto _ERROR_BAD_ADDRESS;
        }
    }else{
        NewDevice->DeviceAddress = LouKeAcquireIdFromRange(HcdObject->DeviceAddresses, NewDevice);
        if(!NewDevice->DeviceAddress){
            Status = STATUS_INSUFFICIENT_RESOURCES;
            goto _ERROR_BAD_ADDRESS;
        }
        Status = UsbCoreDeviceRequestSetAddress(&HcdObject->DefaultDevice, NewDevice->DeviceAddress);
        if(Status != STATUS_SUCCESS){
            LouPrint("UsbCoreCreateRoothubDevice():HERE 1\n");
            while(1);
        }

    }

    Status = UsbCoreCreateDefaultControlPipe(NewDevice);
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreCreateRoothubDevice():ERROR:Unable To Initialize Default Control\n");
        goto _ERROR_BAD_CONTROL_PIPE;
    }

    Status = UsbCoreInitializeUsbDevice(NewDevice);
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreCreateRoothubDevice():ERROR:Unable To Initialize Device\n");
        goto _ERROR_BAD_INIT;
    }

    MutexLock(&UsbDevicesListLock);
    LouKeListAddTail(&NewDevice->Peers, &UsbDevicesList);
    MutexUnlock(&UsbDevicesListLock);
    LouPrint("UsbCoreCreateRoothubDevice():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;

_ERROR_BAD_INIT:
    UsbCoreDestroyDefaultControlPipe(NewDevice);
_ERROR_BAD_CONTROL_PIPE:
    FreeUsbAddress(HcdObject, NewDevice);
_ERROR_BAD_ADDRESS:
    LouKeFree(NewDevice);
    return Status;
}



LOUSTATUS UsbCoreDestroyRoothubDevice(
    PUSB_HCD_OBJECT HcdObject, 
    SIZE            PortNumber
){
    LouPrint("UsbCoreDestroyRoothubDevice()\n");

    PUSB_DEVICE_OBJECT TmpDev;
    PUSB_DEVICE_OBJECT TmpDevSafe;
    LOUSTATUS Status = STATUS_NO_SUCH_DEVICE;
    MutexLock(&UsbDevicesListLock);
    ForEachListEntrySafe(TmpDev, TmpDevSafe, &UsbDevicesList, Peers){
        if(
            (TmpDev->Hcd == HcdObject) &&
            (TmpDev->PortNumber == PortNumber)
        ){
            Status = STATUS_SUCCESS;
            LouKeListDeleteItem(&TmpDev->Peers);
            break;
        }
    }
    MutexUnlock(&UsbDevicesListLock);
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreDestroyRoothubDevice():STATUS_NO_SUCH_DEVICE\n");
        return Status;
    }


    Status = UsbCoreDeInitializeUsbDevice(TmpDev);
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreDestroyRoothubDevice():Could Not DeInit Device\n");
        return Status;
    }

    //TODO DeInitialize Device
    
    Status = UsbCoreDestroyDefaultControlPipe(TmpDev);
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreDestroyRoothubDevice():Could Not Destroy Default Control Pipe\n");
        return Status;
    }
    
    Status = FreeUsbAddress(HcdObject, TmpDev);
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreDestroyRoothubDevice():Could Not Free Address\n");
        return Status;
    }

    LouPrint("UsbCoreDestroyRoothubDevice():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}

LOUSTATUS UsbCoreProbeRootHub(PUSB_HCD_OBJECT HcdObject){
    LouPrint("UsbCoreProbeRootHub()\n");
    SIZE RhPortCount = 0;
    LOUSTATUS Status;
    if(HcdObject->Operations->GetHcdRhPortCount){
        RhPortCount = HcdObject->Operations->GetHcdRhPortCount(HcdObject);
    }

    for(SIZE i = 0; i < RhPortCount; i++){
        if(!HcdObject->Operations->GetHcdRhPortStatus){
            continue;
        }

        RHPORT_STATUS RhPortStatus = HcdObject->Operations->GetHcdRhPortStatus(HcdObject, i);
        if(RhPortStatus == RHPORT_STATUS_NO_DEVICE){
            //LouPrint("No Device On RootHub Port%d\n", i);
            continue;
        }

        if(!HcdObject->Operations->ResetRhPort){
            continue;
        }

        Status = HcdObject->Operations->ResetRhPort(HcdObject, i);
        if(Status != STATUS_SUCCESS){
            LouPrint("Unable To Reset RootHub Port%d\n", i);
            continue;
        }

        sleep(20);

        Status = UsbCoreCreateRoothubDevice(HcdObject, i);
        if(Status == STATUS_SUCCESS){
            LouPrint("Device Created For RootHub Port%d\n", i);
        }
    }


    LouPrint("UsbCoreProbeRootHub():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}

DRIVER_EXPORT
LOUSTATUS
UsbCoreInitializeHostManagementAndBootDevices(){
    LouPrint("UsbCoreInitializeHostManagementAndBootDevices()\n");
    PUSB_HCD_OBJECT TmpHcd;
    PUSB_DEVICE_OBJECT TmpDev;

    MutexLock(&UsbHcdListLock);
    ForEachListEntry(TmpHcd, &UsbHcdList, Peers){
        if(USBHCD_FLAGS_GET_VERSION(TmpHcd->HcdFlags) == 1){
            continue;
        }
        UsbCoreCreateDefaultUsbDeviceObject(TmpHcd);
        UsbCoreProbeRootHub(TmpHcd);
    }

    ForEachListEntry(TmpHcd, &UsbHcdList, Peers){
        if(USBHCD_FLAGS_GET_VERSION(TmpHcd->HcdFlags) != 1){
            continue;
        }
        UsbCoreCreateDefaultUsbDeviceObject(TmpHcd);
        UsbCoreProbeRootHub(TmpHcd);
    }
    MutexUnlock(&UsbHcdListLock);

    LouPrint("UsbCoreInitializeHostManagementAndBootDevices():STATUS_SUCCESS\n");
    //while(1);
    return STATUS_SUCCESS;
}

LOUSTATUS _UsbCoreRootHubPortDisconnectHotplugEvent(PVOID Data){
    PUSB_DEVICE_HOTPLUG_WORK NewWork = (PUSB_DEVICE_HOTPLUG_WORK)Data;
    UsbCoreDestroyRoothubDevice(NewWork->HcdDevice, NewWork->PortNumber);
    UsbCoreFreeDeviceHotplugWork(NewWork);
    return STATUS_SUCCESS;
}

DRIVER_EXPORT 
LOUSTATUS 
UsbCoreRootHubPortDisconnectHotplugEvent(
    PUSB_HCD_OBJECT HcdDevice, 
    UINT8           Port
){
    PUSB_DEVICE_HOTPLUG_WORK NewWork = UsbCoreAllocateDeviceHotplugWork();
    NewWork->HcdDevice = HcdDevice;
    NewWork->PortNumber = Port;
    LouKeLouQInitializeWork(&NewWork->HotplugWork, _UsbCoreRootHubPortDisconnectHotplugEvent, NewWork);
    UsbCoreQueueWork(&NewWork->HotplugWork);
    return STATUS_SUCCESS;
}

LOUSTATUS _UsbCoreRootHubPortConnectHotplugEvent(PVOID Data){
    PUSB_DEVICE_HOTPLUG_WORK NewWork = (PUSB_DEVICE_HOTPLUG_WORK)Data;
    LOUSTATUS Status = NewWork->HcdDevice->Operations->ResetRhPort(NewWork->HcdDevice, NewWork->PortNumber);
    if(Status != STATUS_SUCCESS){
        LouPrint("Unable To Reset RootHub Port:%d\n", NewWork->PortNumber);
        return STATUS_SUCCESS;
    }
    UsbCoreCreateRoothubDevice(NewWork->HcdDevice, NewWork->PortNumber);
    UsbCoreFreeDeviceHotplugWork(NewWork);
    return STATUS_SUCCESS;
}

DRIVER_EXPORT 
LOUSTATUS 
UsbCoreRootHubPortConnectHotplugEvent(
    PUSB_HCD_OBJECT HcdDevice, 
    UINT8           Port
){
    PUSB_DEVICE_HOTPLUG_WORK NewWork = UsbCoreAllocateDeviceHotplugWork();
    NewWork->HcdDevice = HcdDevice;
    NewWork->PortNumber = Port;
    LouKeLouQInitializeWork(&NewWork->HotplugWork, _UsbCoreRootHubPortConnectHotplugEvent, NewWork);
    UsbCoreQueueWork(&NewWork->HotplugWork);
    return STATUS_SUCCESS;
}