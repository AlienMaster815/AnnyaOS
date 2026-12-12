//Copyright GPL-2 Tyler Grenier (2025 - 2026)

#include "UsbCore.h"

void UsbCoreHcdIoQueueManager(PVOID Params);
void UsbCoreHcdIoDeQueueManager(PVOID Params);


LOUSTATUS UsbCoreCreateDefaultUsbDeviceObject(PUSB_HCD_OBJECT HostObject);

static ListHeader   UsbDevicesList = {0};
static mutex_t      UsbDevicesListLock = {0};

static ListHeader   UsbHcdList = {0};
static mutex_t      UsbHcdListLock = {0};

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
        8 * KILOBYTE,
        31
    );
    if(!NewHcdObject->IoQueueManager){
        Operations->StopHcdDevice(NewHcdObject);
        LouKeFree(NewHcdObject);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    NewHcdObject->IoDeQueueManager = LouKeCreateDemon(
        (PVOID)UsbCoreHcdIoDeQueueManager,
        (PVOID)NewHcdObject,
        8 * KILOBYTE,
        31
    );
    if(!NewHcdObject->IoDeQueueManager){
        //TODO: Destroy Queue Demon
        Operations->StopHcdDevice(NewHcdObject);
        LouKeFree(NewHcdObject);
        LouPrint("USBCORE.SYS:UsbCoreCreateHcdObject():HERE\n");
        while(1);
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
    LOUSTATUS Status; 
    PUSB_DEVICE_OBJECT NewDevice = LouKeMallocType(USB_DEVICE_OBJECT, KERNEL_GENERIC_MEMORY);
    NewDevice->Uplink = 0x00;
    NewDevice->UplinkPort = 0x00;
    NewDevice->PortNumber = PortNumber;
    NewDevice->Hcd = HcdObject;

    if(HcdObject->Operations->DeviceAllocateAddress){
        Status = HcdObject->Operations->DeviceAllocateAddress(HcdObject, NewDevice);
        if((Status != STATUS_SUCCESS) || (!NewDevice->DeviceAddress)){
            LouKeFree(NewDevice);
            return STATUS_UNSUCCESSFUL;
        }
    }else{
        NewDevice->DeviceAddress = LouKeAcquireIdFromRange(HcdObject->DeviceAddresses, NewDevice);
        if(!NewDevice->DeviceAddress){
            LouKeFree(NewDevice);
            return STATUS_UNSUCCESSFUL;
        }
        Status = UsbCoreDeviceRequestSetAddress(&HcdObject->DefaultDevice, NewDevice->DeviceAddress);
        if(Status != STATUS_SUCCESS){
            LouPrint("UsbCoreCreateRoothubDevice():HERE 1\n");
            while(1);
        }

    }

    Status = UsbCoreCreateDefaultControlPipe(NewDevice);
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreCreateRoothubDevice():HERE 2\n");
        while(1);
    }
    MutexLock(&UsbDevicesListLock);
    LouKeListAddTail(&NewDevice->Peers, &UsbDevicesList);
    MutexUnlock(&UsbDevicesListLock);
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
    MutexLock(&UsbDevicesListLock);
    ForEachListEntry(TmpDev, &UsbDevicesList, Peers){
        UsbCoreInitializeBootUsbDevice(TmpDev);
    }
    MutexUnlock(&UsbDevicesListLock);

    LouPrint("UsbCoreInitializeHostManagementAndBootDevices():STATUS_SUCCESS\n");
    while(1);
    return STATUS_SUCCESS;
}


DRIVER_EXPORT 
LOUSTATUS 
UsbCoreRootHubPortDisconnectHotplugEvent(
    PUSB_HCD_OBJECT HcdDevice, 
    UINT8           Port
){
    LouPrint("UsbCoreRootHubPortDisconnectHotplugEvent(%h, %d)\n", HcdDevice, Port);
    return STATUS_SUCCESS;
}

DRIVER_EXPORT 
LOUSTATUS 
UsbCoreRootHubPortConnectHotplugEvent(
    PUSB_HCD_OBJECT HcdDevice, 
    UINT8           Port
){
    LouPrint("UsbCoreRootHubPortConnectHotplugEvent(%h, %d)\n", HcdDevice, Port);
    return STATUS_SUCCESS;
}