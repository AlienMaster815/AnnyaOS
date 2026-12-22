#include "Xhci.h"


LOUSTATUS 
XhciEnableSlot(
    PXHCI_DEVICE    XhciDevice,
    UINT32*         SlotOut
){
    if((!XhciDevice) || (!SlotOut)){
        return STATUS_INVALID_PARAMETER;
    }
    LOUSTATUS Status;    
    TRB_RING_HANDLE RingHandle;
    TRB_RING_HANDLE EventHandle;
    UINT8 TrbType;
    UINT8 CompletionCode;
    SIZE Timeout;
    MutexLock(&XhciDevice->CommandRingManager.RingLock);
    Status = XhciAllocateCommandTrb(
        XhciDevice,
        &RingHandle
    );
    if(Status != STATUS_SUCCESS){
        MutexUnlock(&XhciDevice->CommandRingManager.RingLock);
        return STATUS_INSUFFICIENT_RESOURCES; 
    }

    XhciEncodeEnableSlotTrb(
        (PXHCI_ENABLE_SLOT_COMMAND_TRB)RingHandle.Trb,
        RingHandle.TrbCycleBit
    );

    PXHCI_EVENT_WAITOR Waitor = XhciAllocateEventWaitor();
    if(!Waitor){
        LouPrint("XhciEnableSlot:XhciAllocateEventWaitor()\n");
        while(1);
    }
    Status =  XhciQueueEventWaitor(
        XhciDevice,
        Waitor,
        33,
        XhciGetDmaAddress(RingHandle.Trb),
        5000
    );
    if(Status != STATUS_SUCCESS){
        XhciFreeEventWaitor(Waitor);
        MutexUnlock(&XhciDevice->CommandRingManager.RingLock);
        LouPrint("XhciHcdCreateEndpoint():Failed To Queue Event Waitor\n");
        return Status;
    }
    
    XhciDevice->DoorbellRegisters->Doorbell[0] = 0;
    MutexUnlock(&XhciDevice->CommandRingManager.RingLock);

    Status = XhciWaitForEvent(Waitor);
    if(Status != STATUS_SUCCESS){
        goto _ERROR_OUT;
    }

    CompletionCode = (Waitor->EventOut.DWord[2] >> 24) & 0xFF;
    if(CompletionCode != 1){
        Status = STATUS_UNSUCCESSFUL;
        goto _ERROR_OUT;
    }
    *SlotOut = (Waitor->EventOut.DWord[3] >> 24) & 0xFF;
_ERROR_OUT:
    XhciDeQueueEventWaitor(XhciDevice, Waitor);
    XhciFreeEventWaitor(Waitor);
    return Status;
}