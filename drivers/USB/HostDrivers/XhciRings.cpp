#include "Xhci.h"



LOUSTATUS XhciInitializeRingManager(
    PXHCI_DEVICE        XhciDevice,
    PXHCI_RING_MANAGER  RingManager,
    SIZE                RingMembers,
    SIZE                RingAlignment,
    BOOLEAN             CreatingLinkAtEnd
){
    if(
        (!XhciDevice) || (!RingManager) || 
        (!RingMembers) || (!RingAlignment) || 
        (RingMembers > UINT8_MAX)
    ){
        return STATUS_INVALID_PARAMETER;
    }
    LOUSTATUS   Status;
    UINT64      Tmp64;
    PVOID       TmpPvoid;
    RingManager->Pcs = 1;
    MutexUnlock(&RingManager->RingLock);
    RingManager->RingEnqueuePointer = 0;
    RingManager->CurrentUsedEntries = 0x00;
    RingManager->RingMembers = RingMembers;
    if(RingManager->VirtualRing){
        memset(RingManager->VirtualRing, 0, sizeof(XHCI_GENERIC_TRB) * RingMembers);
        if(CreatingLinkAtEnd){
            XhciEncodeLinkTrb(
                (PXHCI_LINK_TRB)&RingManager->VirtualRing[RingMembers - 1],
                (UINT64)(UINT8*)&RingManager->PhysicalRing[0],
                0,
                1,
                1,
                0,
                0
            );   
        }
        return STATUS_SUCCESS;
    }
    Status = XhciAllocateTransferDmaMemory(XhciDevice, sizeof(XHCI_GENERIC_TRB) * RingMembers, RingAlignment, &TmpPvoid);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    RingManager->VirtualRing = (PXHCI_GENERIC_TRB)(UINT8*)TmpPvoid;
    Status = RequestPhysicalAddress(
        (UINT64)(UINT8*)TmpPvoid,
        &Tmp64
    );
    if(Status != STATUS_SUCCESS){
        RingManager->VirtualRing = 0x00;
        XhciFreeTransferDmaMemory(XhciDevice, TmpPvoid);
        return Status;
    }
    RingManager->PhysicalRing = (PXHCI_GENERIC_TRB)(UINT8*)Tmp64;
    if(CreatingLinkAtEnd){
        XhciEncodeLinkTrb(
            (PXHCI_LINK_TRB)&RingManager->VirtualRing[RingMembers - 1],
            (UINT64)(UINT8*)&RingManager->PhysicalRing[0],
            0,
            1,
            1,
            0,
            0
        );   
    }
    return STATUS_SUCCESS;
}

void XhciDeInitializeRingManager(
    PXHCI_DEVICE        XhciDevice,
    PXHCI_RING_MANAGER  RingManager
){
    MutexLock(&RingManager->RingLock);
    XhciFreeTransferDmaMemory(XhciDevice, RingManager->VirtualRing);
    memset(RingManager, 0, sizeof(XHCI_RING_MANAGER));
    MutexUnlock(&RingManager->RingLock);
}

void 
XhciDeInitializeTransferRingManager(
    PXHCI_DEVICE        XhciDevice,
    PXHCI_RING_MANAGER  TransferRing
){
    XhciDeInitializeRingManager(
        XhciDevice,
        TransferRing
    );
}

LOUSTATUS 
XhciInitializeTransferRingManager(
    PXHCI_DEVICE                XhciDevice,
    PXHCI_RING_MANAGER          TransferRing
){    
    LOUSTATUS Status;
    if((!XhciDevice) || (!TransferRing)){
        return STATUS_INVALID_PARAMETER;
    }
    Status = XhciInitializeRingManager(
        XhciDevice,
        TransferRing,
        0xFF,
        64,
        true
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    LouPrint("XHCI.SYS:New Transfer Ring:%h\n", &TransferRing->PhysicalRing[0]);
    return STATUS_SUCCESS;
}

LOUSTATUS 
XhciInitializeCommandRingManager(
    PXHCI_DEVICE XhciDevice
){
    LOUSTATUS Status;
    if(!XhciDevice){
        return STATUS_INVALID_PARAMETER;
    }
    Status = XhciInitializeRingManager(
        XhciDevice,
        &XhciDevice->CommandRingManager,
        0xFF,
        64,
        true
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    LouPrint("XHCI.SYS:New Command Ring:%h\n", &XhciDevice->CommandRingManager.PhysicalRing[0]);
    return STATUS_SUCCESS;  
}

LOUSTATUS 
XhciResetCommandRing(
    PXHCI_DEVICE    XhciDevice
){
    LOUSTATUS Status;
    if(!XhciDevice){
        return STATUS_INVALID_PARAMETER;
    }
    Status = XhciInitializeRingManager(
        XhciDevice,
        &XhciDevice->CommandRingManager,
        0xFF,
        64,
        true
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    LouPrint("XHCI.SYS:Reset Command Ring:%h\n", &XhciDevice->CommandRingManager.PhysicalRing[0]);
    return STATUS_SUCCESS;
}


LOUSTATUS XhciAllocateCommandTrb(
    PXHCI_DEVICE        XhciDevice,
    PTRB_RING_HANDLE    TrbHandle
){
    if((!XhciDevice) || (!TrbHandle)){
        return STATUS_INVALID_PARAMETER;
    }
    if((XhciDevice->CommandRingManager.RingMembers - 1) == XhciDevice->CommandRingManager.RingEnqueuePointer){
        XhciEncodeLinkTrb(
            (PXHCI_LINK_TRB)&XhciDevice->CommandRingManager.VirtualRing[XhciDevice->CommandRingManager.RingMembers - 1],
            (UINT64)(UINT8*)&XhciDevice->CommandRingManager.PhysicalRing[0],
            0,
            XhciDevice->CommandRingManager.Pcs,
            1,
            0,
            0
        );  
        XhciDevice->CommandRingManager.Pcs = (XhciDevice->CommandRingManager.Pcs + 1) % 2;
        XhciDevice->CommandRingManager.RingEnqueuePointer = 0;
    }
    TrbHandle->RingEntry = XhciDevice->CommandRingManager.RingEnqueuePointer;
    TrbHandle->TrbCycleBit = XhciDevice->CommandRingManager.Pcs;
    TrbHandle->Trb = (PXHCI_GENERIC_TRB)&XhciDevice->CommandRingManager.VirtualRing[XhciDevice->CommandRingManager.RingEnqueuePointer++];
    return STATUS_SUCCESS;
}

LOUSTATUS XhciAllocateTransferTrb(
    PXHCI_RING_MANAGER  RingManager,
    PTRB_RING_HANDLE    TrbHandle
){
    if((!RingManager) || (!TrbHandle)){
        return STATUS_INVALID_PARAMETER;
    }
    if((RingManager->RingMembers - 1) == RingManager->RingEnqueuePointer){
        XhciEncodeLinkTrb(
            (PXHCI_LINK_TRB)&RingManager->VirtualRing[RingManager->RingMembers - 1],
            (UINT64)(UINT8*)&RingManager->PhysicalRing[0],
            0,
            RingManager->Pcs,
            1,
            0,
            0
        );  
        RingManager->Pcs = (RingManager->Pcs + 1) % 2;
        RingManager->RingEnqueuePointer = 0;
    }
    TrbHandle->RingEntry = RingManager->RingEnqueuePointer;
    TrbHandle->TrbCycleBit = RingManager->Pcs;
    TrbHandle->Trb = (PXHCI_GENERIC_TRB)&RingManager->VirtualRing[RingManager->RingEnqueuePointer++];
    return STATUS_SUCCESS;
}

LOUSTATUS XhciGetNextEventTrb(
    PXHCI_DEVICE        XhciDevice,
    PTRB_RING_HANDLE    TrbHandle
){
    if((!XhciDevice) || (!TrbHandle)){
        return STATUS_INVALID_PARAMETER;
    }
    if(XhciDevice->EventRingManager.RingMembers == XhciDevice->EventRingManager.RingEnqueuePointer){
        XhciDevice->EventRingManager.Pcs = (XhciDevice->EventRingManager.Pcs + 1) % 2;
        XhciDevice->EventRingManager.RingEnqueuePointer = 0;
    }
    PXHCI_GENERIC_TRB Trb = (PXHCI_GENERIC_TRB)&XhciDevice->EventRingManager.VirtualRing[XhciDevice->EventRingManager.RingEnqueuePointer];
    if(((Trb->DWord[3] >> XHCI_NORMAL_TRB_CYCLE_BIT_SHIFT) & XHCI_NORMAL_TRB_CYCLE_BIT_MASK) != XhciDevice->EventRingManager.Pcs){
        return STATUS_NO_WORK_DONE;
    }
    TrbHandle->RingEntry = XhciDevice->EventRingManager.RingEnqueuePointer;
    TrbHandle->TrbCycleBit = XhciDevice->EventRingManager.Pcs;
    TrbHandle->Trb = Trb;
    XhciDevice->EventRingManager.RingEnqueuePointer++;

    SIZE NextIndex = XhciDevice->EventRingManager.RingEnqueuePointer % XhciDevice->EventRingManager.RingMembers;
    UINT64 NewErdp = (UINT64)(UINT8*)&XhciDevice->EventRingManager.PhysicalRing[NextIndex];
    XhciDevice->RuntimeRegisters->Irqx[0].Erdp = NewErdp | (1ULL << 3);
    return STATUS_SUCCESS;
}

LOUSTATUS
XhciInitializeEventRingManager(
    PXHCI_DEVICE    XhciDevice
){
    LOUSTATUS Status;
    if(!XhciDevice){
        return STATUS_INVALID_PARAMETER;
    }
    Status = XhciInitializeRingManager(
        XhciDevice,
        &XhciDevice->EventRingManager,
        0xFF,
        64,
        false
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    PXHCI_EVENT_RING_SEGMENT_TABLE_ENTRY Table = (PXHCI_EVENT_RING_SEGMENT_TABLE_ENTRY)XhciDevice->VirtualErstbaAddress;
    Table->SegmentBuffer = (UINT64)(UINT8*)&XhciDevice->EventRingManager.PhysicalRing[0]; 
    Table->SegmentSize = 0xFF;
    LouKeMemoryBarrier();
    LouPrint("XHCI.SYS:New Event Segment Buffer:%h\n", Table->SegmentBuffer);
    return STATUS_SUCCESS;
}

LOUSTATUS XhciResetEventRing(PXHCI_DEVICE XhciDevice){
    LOUSTATUS Status;
    if(!XhciDevice){
        return STATUS_INVALID_PARAMETER;
    }
    Status = XhciInitializeRingManager(
        XhciDevice,
        &XhciDevice->EventRingManager,
        0xFF,
        64,
        false
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    PXHCI_EVENT_RING_SEGMENT_TABLE_ENTRY Table = (PXHCI_EVENT_RING_SEGMENT_TABLE_ENTRY)XhciDevice->VirtualErstbaAddress;
    Table->SegmentBuffer = (UINT64)(UINT8*)&XhciDevice->EventRingManager.PhysicalRing[0]; 
    Table->SegmentSize = 0xFF;
    LouKeMemoryBarrier();
    LouPrint("XHCI.SYS:Reset Event Segment Buffer:%h\n", Table->SegmentBuffer);
    return STATUS_SUCCESS;
}


void XhciParseEventWaitorList(PXHCI_DEVICE XhciDevice, PTRB_RING_HANDLE RingHandle){
    PXHCI_EVENT_WAITOR TmpWaitor;
    UINT64  Parameter = ((UINT64)RingHandle->Trb->DWord[1] << 32) | ((UINT64)RingHandle->Trb->DWord[0]); 
    UINT8   TrbType = (RingHandle->Trb->DWord[3] >> XHCI_EVENT_DATA_TRB_TRB_TYPE_SHIFT) & XHCI_EVENT_DATA_TRB_TRB_TYPE_MASK;
    //LouPrint("TRB_TYPE :%d\n", TrbType);
    //LouPrint("PARAMETER:%h\n", Parameter);
    //LouPrint("COMP_CODE:%d\n", (RingHandle->Trb->DWord[2] >> 24) & 0xFF);

    //LouPrint("RingHandle->Trb->DWord[0]:%h\n", RingHandle->Trb->DWord[0]);
    //LouPrint("RingHandle->Trb->DWord[1]:%h\n", RingHandle->Trb->DWord[1]);
    //LouPrint("RingHandle->Trb->DWord[2]:%h\n", RingHandle->Trb->DWord[2]);
    //LouPrint("RingHandle->Trb->DWord[3]:%h\n", RingHandle->Trb->DWord[3]);

    MutexLock(&XhciDevice->EventWaitorLock);
    ForEachListEntry(TmpWaitor, &XhciDevice->EventWaitorList, Peers){
        //LouPrint("WAITOR_TRB_TYPE :%d\n", TmpWaitor->TrbType);
        //LouPrint("WAITOR_PARAMETER:%h\n", TmpWaitor->Parameter);
        if(
            (TmpWaitor->TrbType == TrbType) && 
            (TmpWaitor->Parameter == Parameter)
        ){
            //LouPrint("RingHandle->Trb->DWord[0]:%h\n", RingHandle->Trb->DWord[0]);
            //LouPrint("RingHandle->Trb->DWord[1]:%h\n", RingHandle->Trb->DWord[1]);
            //LouPrint("RingHandle->Trb->DWord[2]:%h\n", RingHandle->Trb->DWord[2]);
            //LouPrint("RingHandle->Trb->DWord[3]:%h\n", RingHandle->Trb->DWord[3]);
            TmpWaitor->EventOut.DWord[0] = RingHandle->Trb->DWord[0];
            TmpWaitor->EventOut.DWord[1] = RingHandle->Trb->DWord[1];
            TmpWaitor->EventOut.DWord[2] = RingHandle->Trb->DWord[2];
            TmpWaitor->EventOut.DWord[3] = RingHandle->Trb->DWord[3];
            LouKeListDeleteItem(&TmpWaitor->Peers);
            UsbCoreSignalUsbEventObject(&TmpWaitor->WaitorFence);
            break;
        }
    }
    MutexUnlock(&XhciDevice->EventWaitorLock);
}

LOUSTATUS XhciQueueEventWaitor(
    PXHCI_DEVICE        XhciDevice,
    PXHCI_EVENT_WAITOR  Waitor,
    UINT8               TrbType,
    UINT64              Parameter,
    SIZE                Timeout
){  
    if((!Waitor) || (!Timeout)){
        return STATUS_INVALID_PARAMETER;
    }
    Waitor->TrbType = TrbType;
    Waitor->Parameter = Parameter;
    LOUSTATUS Status =  UsbCoreInitializeUsbEventObject(&Waitor->WaitorFence, Timeout);    
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    MutexLock(&XhciDevice->EventWaitorLock);
    LouKeListAddTail(&Waitor->Peers, &XhciDevice->EventWaitorList);
    MutexUnlock(&XhciDevice->EventWaitorLock);
    return STATUS_SUCCESS;
}

void XhciDeQueueEventWaitor(
    PXHCI_DEVICE        XhciDevice,
    PXHCI_EVENT_WAITOR  Waitor
){

    //LouPrint("Waitor->EventOut.DWord[0]:%h\n", Waitor->EventOut.DWord[0]);
    //LouPrint("Waitor->EventOut.DWord[1]:%h\n", Waitor->EventOut.DWord[1]);
    //LouPrint("Waitor->EventOut.DWord[2]:%h\n", Waitor->EventOut.DWord[2]);
    //LouPrint("Waitor->EventOut.DWord[3]:%h\n", Waitor->EventOut.DWord[3]);

    MutexLock(&XhciDevice->EventWaitorLock);
    LouKeListDeleteItem(&Waitor->Peers);
    MutexUnlock(&XhciDevice->EventWaitorLock);
    UsbCoreDeInitializeUsbEventObject(&Waitor->WaitorFence);
}

LOUSTATUS XhciWaitForEvent(PXHCI_EVENT_WAITOR Waitor){
    return UsbCoreFenceUsbEventObject(&Waitor->WaitorFence);
}