//Copyright GPL-2 Tyler Grenier (2025 - 2026)
#include "UsbCore.h"

static PLOUQ_WORK_QUEUE UsbCoreWq = 0x00;

DRIVER_EXPORT
LOUSTATUS
UsbCoreQueueWork(
    PLOUQ_WORK  NewWork
){
    return LouKeWqQueueWork(
        UsbCoreWq,
        NewWork
    );
}

DRIVER_EXPORT LOUSTATUS UsbCoreInitializeUsbWorkQueue(){
    LOUSTATUS Status = LouKeCreateWorkQueue(
        &UsbCoreWq,
        31,
        "UsbCoreWq"
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreSubsystemEntry():ERROR:Unable To Create Workqueue\n");
        return Status;
    }
    return LouKeWaitForWorkQueue(UsbCoreWq);
}

DRIVER_EXPORT LOUSTATUS UsbCoreInitializeUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject, SIZE Wait){
    return LouKeInitializeEventObject(EventObject, Wait, 0x00);
}

DRIVER_EXPORT LOUSTATUS UsbCoreFenceUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject){
    return LouKeFenceEventObject(EventObject);
}

DRIVER_EXPORT LOUSTATUS UsbCoreSignalUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject){
    return LouKeSignalEventObject(EventObject);
}

DRIVER_EXPORT LOUSTATUS UsbCoreDeInitializeUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject){
    return LouKeDeInitializeEventObject(EventObject);
}

KERNEL_ENTRY LOUSTATUS UsbCoreSubsystemEntry(){

    LouKeCreateFastObjectClass("USB_TRANSFER_OBJECT", 64, sizeof(USB_TRANSFER_OBJECT), GET_ALIGNMENT(USB_TRANSFER_OBJECT), 0, KERNEL_GENERIC_MEMORY);
    LouKeCreateFastObjectClass("USB_DEVICE_HOTPLUG_WORK", 64, sizeof(USB_DEVICE_HOTPLUG_WORK), GET_ALIGNMENT(USB_DEVICE_HOTPLUG_WORK), 0, KERNEL_GENERIC_MEMORY);
    
    //while(1);
    return STATUS_SUCCESS;
}

