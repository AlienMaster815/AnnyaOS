#include "Xhci.h"

RHPORT_STATUS XhciGetHcdRhPortStatus(PUSB_HCD_OBJECT HcdObject, UINT32 Port);
SIZE XhciGetHcdRhPortCount(PUSB_HCD_OBJECT HcdObject);


static SIZE XhciGetDci(PXHCI_DEVICE_PRIVATE_DATA PrivateData, PUSB_PIPE_OBJECT Pipe, BOOLEAN In){
    UINT8 EndpointID = UsbCoreGetPipeId(Pipe);
    if(!EndpointID){
        return 1;
    }else if(Pipe->PipeFlags & USB_PIPE_FLAGS_HAS_DUAL_DIRECTION){
        In = true;
    }
    return ((EndpointID * 2) + (In ? 1 : 0)); 
}

static PXHCI_RING_MANAGER XhciGetRingManager(PXHCI_DEVICE_PRIVATE_DATA PrivateData, PUSB_PIPE_OBJECT Pipe, BOOLEAN In){
    return &PrivateData->TransferRing[(XhciGetDci(PrivateData, Pipe, In) - 1)]; 
}



static LOUSTATUS _XhciStopHcdDevice(PUSB_HCD_OBJECT HcdDevice){
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)HcdDevice->HcdPrivateData;
    UINT32 UsbCommand = XhciDevice->OperationalRegisters->UsbCommand;    
    UsbCommand &= ~(XHCI_USBCMD_RUN_STOP);
    XhciDevice->OperationalRegisters->UsbCommand = UsbCommand;
    sleep(2);
    return LouKeWaitForUlongRegisterConditionMs(
        (PULONG)LouKeCastToUnalignedPointer((PVOID)&XhciDevice->OperationalRegisters->UsbStatus),
        10,
        XHCI_USBSTS_HCH,
        XHCI_USBSTS_HCH
    );
}


LOUSTATUS XhciDelayedinterruptHandler(PVOID Data){
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)(UINT8*)Data;
    TRB_RING_HANDLE EventHandle;
    while(XhciGetNextEventTrb(XhciDevice, &EventHandle) == STATUS_SUCCESS){
        XhciParseEventWaitorList(XhciDevice, &EventHandle);
        if(((EventHandle.Trb->DWord[3] >> XHCI_EVENT_DATA_TRB_TRB_TYPE_SHIFT) & XHCI_EVENT_DATA_TRB_TRB_TYPE_MASK) == 34){
            UINT8 Port = ((EventHandle.Trb->DWord[0] >> 24) & 0xFF) - 1;
            if(Port >= XhciGetHcdRhPortCount(XhciDevice->HcdDevice)){
                continue;
            }
            PULONG PortScReg = (PULONG)LouKeCastToUnalignedPointer(
                (PVOID)&XhciDevice->OperationalRegisters->Ports[Port].PortStatusControl
            );
            ULONG PortSc = *PortScReg;
            *PortScReg = (PortSc & XHCI_PORTSC_PRESERVE_MASK) | (PortSc & XHCI_PORTSC_CHANGE_MASK);
            if(PortSc & XHCI_PORTSC_CSC){
                RHPORT_STATUS Status = XhciGetHcdRhPortStatus(XhciDevice->HcdDevice, Port);
                if(Status == RHPORT_STATUS_NO_DEVICE){
                    UsbCoreRootHubPortDisconnectHotplugEvent(XhciDevice->HcdDevice, Port);
                }else if((Status != RHPORT_STATUS_RUNNING) && (!LouKeGetAtomicBoolean(&XhciDevice->PortLocks[Port]))){
                    UsbCoreRootHubPortConnectHotplugEvent(XhciDevice->HcdDevice, Port);
                }
            }
        }
    }
    return STATUS_SUCCESS;
}

LOUSTATUS XhciInterruptHandler(UINT64 Data){
    //TODO Expand on this to be more usefull
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)(UINT8*)Data;
    UINT32 UsbStatus = XhciDevice->OperationalRegisters->UsbStatus;
    if(!(UsbStatus & XHCI_USBSTS_EINT)){
        return STATUS_SUCCESS;
    }

    LouKeLouQInitializeWork(&XhciDevice->EventChainWork, XhciDelayedinterruptHandler, (PVOID)XhciDevice);
    XhciQueueWork(&XhciDevice->EventChainWork);

    PXHCI_RUNTIME_REGISTERS Runtime = XhciDevice->RuntimeRegisters;
    Runtime->Irqx[0].Iman = 0x03;
    UsbStatus = XHCI_USBSTS_EINT;
    XhciDevice->OperationalRegisters->UsbStatus = UsbStatus;
    return STATUS_SUCCESS;
}

LOUSTATUS XhciResetHcdDevice(PUSB_HCD_OBJECT HcdDevice){
    LouPrint("XHCI.SYS:XhciResetHcdDevice()\n");
    LOUSTATUS Status = _XhciStopHcdDevice(HcdDevice);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciResetHcdDevice():Unable To Stop The HCD\n");
        return Status;
    }
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)HcdDevice->HcdPrivateData;
    UINT32 Tmp32;
    UINT32 UsbCommand = XhciDevice->OperationalRegisters->UsbCommand;
    XhciDevice->HcdDevice = HcdDevice;
    UsbCommand |= XHCI_USBCMD_HCRST;
    XhciDevice->OperationalRegisters->UsbCommand = UsbCommand;
    sleep(2);
    Status = LouKeWaitForUlongRegisterConditionMs(
        (PULONG)LouKeCastToUnalignedPointer((PVOID)&XhciDevice->OperationalRegisters->UsbCommand),
        500,
        XHCI_USBCMD_HCRST,
        0
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciResetHcdDevice():Unable To Reset HCD\n");
        return Status;
    }
    Status = LouKeWaitForUlongRegisterConditionMs(
        (PULONG)LouKeCastToUnalignedPointer((PVOID)&XhciDevice->OperationalRegisters->UsbStatus),
        500,
        XHCI_USBSTS_CNR,
        0
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciResetHcdDevice():Unable To Reset HCD\n");
        return Status;
    }
    Status = XhciResetCommandRing(XhciDevice);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciResetHcdDevice():Unable To Reset Command Ring\n");
        return Status;
    }
    Status = XhciResetEventRing(XhciDevice);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciResetHcdDevice():Unable To Reset Event Ring\n");
        return Status;
    }
    Tmp32 = XhciDevice->OperationalRegisters->Config;
    Tmp32 &= ~(XHCI_CONFIG_MAX_SLOTS_EN);
    Tmp32 |= ((XhciDevice->Capabilities.MaxSlots & XHCI_CONFIG_MAX_SLOTS_EN_MASK) << XHCI_CONFIG_MAX_SLOTS_EN_SHIFT);
    XhciDevice->OperationalRegisters->Config = Tmp32;

    XhciDevice->OperationalRegisters->Dcbaap = XhciGetDmaAddress(XhciDevice->VirtualDcbaapAddress);
    XhciDevice->OperationalRegisters->Crcr = (UINT64)(UINT8*)&XhciDevice->CommandRingManager.PhysicalRing[0] | 1;

    PXHCI_EVENT_RING_SEGMENT_TABLE_ENTRY Table = (PXHCI_EVENT_RING_SEGMENT_TABLE_ENTRY)XhciDevice->VirtualErstbaAddress;
    XhciDevice->RuntimeRegisters->Irqx[0].Erstsz = 1;
    XhciDevice->RuntimeRegisters->Irqx[0].Erdp = Table->SegmentBuffer;
    XhciDevice->RuntimeRegisters->Irqx[0].Erstba = XhciGetDmaAddress(Table);

    for(SIZE i = 0 ; i < XhciDevice->Capabilities.MaxPorts; i++){
        LouKeSetAtomicBoolean(&XhciDevice->PortLocks[i], 1);
    }

    UsbCommand = XhciDevice->OperationalRegisters->UsbCommand;
    UsbCommand |= XHCI_USBCMD_INTE; 
    XhciDevice->OperationalRegisters->UsbCommand = UsbCommand;

    Tmp32 = XhciDevice->RuntimeRegisters->Irqx[0].Iman;
    Tmp32 |= XHCI_INT_REG_IMAN_IE;
    XhciDevice->RuntimeRegisters->Irqx[0].Iman = Tmp32;
    
    LouKeMemoryBarrier();

    //LouPrint("XHCI.SYS:DCBAAP:%h\n", XhciDevice->OperationalRegisters->Dcbaap);
    //LouPrint("XHCI.SYS:CRCR  :%h\n", XhciDevice->OperationalRegisters->Crcr);
    //LouPrint("XHCI.SYS:ERSTBA:%h\n", XhciDevice->RuntimeRegisters->Irqx[0].Erstba);
    //LouPrint("XHCI.SYS:ERSTSZ:%h\n", XhciDevice->RuntimeRegisters->Irqx[0].Erstsz);
    //LouPrint("XHCI.SYS:ERDP  :%h\n", XhciDevice->RuntimeRegisters->Irqx[0].Erdp);

    LouPrint("XHCI.SYS:XhciResetHcdDevice():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}


LOUSTATUS XhciStartHcdDevice(PUSB_HCD_OBJECT HcdObject){
    LouPrint("XHCI.SYS:XhciStartHcdDevice()\n");
    LOUSTATUS Status;
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)HcdObject->HcdPrivateData;
    UINT32 UsbCommand = XhciDevice->OperationalRegisters->UsbCommand; 
    UsbCommand |= XHCI_USBCMD_RUN_STOP;
    XhciDevice->OperationalRegisters->UsbCommand = UsbCommand;
    Status = LouKeWaitForUlongRegisterConditionMs(
        (PULONG)LouKeCastToUnalignedPointer((PVOID)&XhciDevice->OperationalRegisters->UsbStatus),
        500,
        XHCI_USBSTS_HCH,
        0
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("XHCI.SYS:XhciStartHcdDevice():Failed To Start Controller\n");
        return Status;
    }

    LouPrint("XHCI.SYS:XhciStartHcdDevice():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}

LOUSTATUS XhciStopHcdDevice(PUSB_HCD_OBJECT HcdDevice){
    LouPrint("XHCI.SYS:XhciStopHcdDevice()\n");
    LOUSTATUS Status = _XhciStopHcdDevice(HcdDevice);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciStopHcdDevice():Unable To Stop The HCD\n");
        return Status;
    }
    LouPrint("XHCI.SYS:XhciStopHcdDevice():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;    
}

LOUSTATUS XhciHcdCreateEndpoint(PUSB_HCD_OBJECT HcdObject, PUSB_ENDPOINT_OBJECT NewEndpoint){
    UINT8 DeviceAddress = UsbCoreGetEndpointDeviceAddress(NewEndpoint);
    if(!DeviceAddress){
        return STATUS_SUCCESS;
    }
    UINT8 EndpointID = UsbCoreGetEndpointId(NewEndpoint);
    if(!EndpointID){
        return STATUS_SUCCESS;
    }

    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)HcdObject->HcdPrivateData;
    PUSB_PIPE_OBJECT Pipe = NewEndpoint->PipeObject;
    PUSB_DEVICE_OBJECT UsbDevice = Pipe->UsbDevice;
    PXHCI_DEVICE_PRIVATE_DATA DevPrivateData = (PXHCI_DEVICE_PRIVATE_DATA)UsbDevice->HcdPrivateData;

    BOOLEAN In = (USB_PIPE_FLAGS_GET_INOUT(Pipe->PipeFlags) & USB_PIPE_FLAGS_HAS_INPUT) ? true : false;
    SIZE Dci = XhciGetDci(DevPrivateData, Pipe, In);

    PXHCI_RING_MANAGER NewRingManager = XhciGetRingManager(DevPrivateData, Pipe, In);
    LOUSTATUS Status = XhciInitializeTransferRingManager(XhciDevice, NewRingManager);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciHcdCreateEndpoint():Unable To Initialize Transfer Ring\n");
        return Status;
    }

    SIZE CtxSize = DevPrivateData->ContextSize;
    memset(DevPrivateData->SlotContextInData, 0, CtxSize * 33);

    UINT32* InputCtrlCtx = (UINT32*)((UINT8*)DevPrivateData->SlotContextInData);
    UINT32* SlotCtx      = (UINT32*)((UINT8*)DevPrivateData->SlotContextInData + (1 * CtxSize));
    UINT32* EpContext    = (UINT32*)((UINT8*)DevPrivateData->SlotContextInData + ((Dci + 1) * CtxSize));

    InputCtrlCtx[0] = 0;
    InputCtrlCtx[1] = (1 << 0) | (1 << Dci);

    UINT32* OutSlotCtx = (UINT32*)DevPrivateData->SlotContextOutData;
    memcpy(SlotCtx, OutSlotCtx, sizeof(UINT32) * 8);

    UINT32 CurrentEntries = (SlotCtx[0] >> 27) & 0x1F;
    if(Dci > CurrentEntries){
        SlotCtx[0] = (SlotCtx[0] & ~(0x1F << 27)) | ((UINT32)Dci << 27);
    }

    UINT32 MaxPacketSize = (UINT32)(NewEndpoint->MaxPacketSize);
    UINT32 MaxBurst = 0;
    UINT32 EpType = 0;
    UINT32 CErr = 3;
    UINT32 Interval = 0;
    UINT32 AvgTrbLen = 0;
    UINT32 MaxEsitPayload = 0;

    UINT8 PipeType = USB_PIPE_FLAGS_GET_TYPE(Pipe->PipeFlags);
    if((Pipe->PipeFlags & USB_PIPE_FLAGS_HAS_DUAL_DIRECTION) || (PipeType == USB_PIPE_TYPE_CONTROL)){
        EpType = 4;
        AvgTrbLen = 8;
    }else{
        switch(PipeType){
            case USB_PIPE_TYPE_ISOCH:
                EpType = In ? 5 : 1;
                CErr = 0;
                Interval = 1;
                MaxEsitPayload = MaxPacketSize * (MaxBurst + 1);
                AvgTrbLen = MaxPacketSize;
                break;
            case USB_PIPE_TYPE_BULK:
                EpType = In ? 6 : 2;
                AvgTrbLen = 1024;
                break;
            case USB_PIPE_TYPE_INTERRUPT:
                EpType = In ? 7 : 3;
                Interval = 3;
                MaxEsitPayload = MaxPacketSize * (MaxBurst + 1);
                AvgTrbLen = MaxPacketSize;
                break;
        }
    }

    EpContext[0] = (Interval << 16) | (((MaxEsitPayload >> 16) & 0xFF) << 24);
    EpContext[1] = (MaxPacketSize << 16) | (MaxBurst << 8) | (EpType << 3) | (CErr << 1);

    UINT64 RingPhys = (UINT64)(UINT8*)&NewRingManager->PhysicalRing[0];
    EpContext[2] = ((UINT32)(RingPhys & UINT32_MAX)) | 1;
    EpContext[3] = (UINT32)((RingPhys >> 32) & UINT32_MAX);
    EpContext[4] = AvgTrbLen | ((MaxEsitPayload & 0xFFFF) << 16);

    LouKeMemoryBarrier();

    TRB_RING_HANDLE RingHandle;
    UINT64 InputCtxPhys = (UINT64)(UINT8*)XhciGetDmaAddress(DevPrivateData->SlotContextInData);
    UINT32 Slot = DevPrivateData->SlotID;

    MutexLock(&XhciDevice->CommandRingManager.RingLock);

    Status = XhciAllocateCommandTrb(XhciDevice, &RingHandle);
    if(Status != STATUS_SUCCESS){
        MutexUnlock(&XhciDevice->CommandRingManager.RingLock);
        LouPrint("XhciHcdCreateEndpoint():FAILED_ALLOC_TRB\n");
        return Status;
    }

    RingHandle.Trb->DWord[0] = (UINT32)(InputCtxPhys & UINT32_MAX);
    RingHandle.Trb->DWord[1] = (UINT32)((InputCtxPhys >> 32) & UINT32_MAX);
    RingHandle.Trb->DWord[2] = 0;
    RingHandle.Trb->DWord[3] = ((Slot & 0xFF) << 24) | (12 << 10) | (RingHandle.TrbCycleBit & 1);
    PXHCI_EVENT_WAITOR Waitor = XhciAllocateEventWaitor();
    if(!Waitor){
        LouPrint("XhciHcdCreateEndpoint:XhciAllocateEventWaitor()\n");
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

    LouKeMemoryBarrier();
    XhciDevice->DoorbellRegisters->Doorbell[0] = 0;

    MutexUnlock(&XhciDevice->CommandRingManager.RingLock);

    Status = XhciWaitForEvent(Waitor);
    if(Status != STATUS_SUCCESS){
        XhciDeQueueEventWaitor(XhciDevice, Waitor);
        XhciFreeEventWaitor(Waitor);
        MutexUnlock(&XhciDevice->CommandRingManager.RingLock);
        LouPrint("XhciHcdCreateEndpoint():NO EVENT\n");
        return STATUS_TIMEOUT;
    }

    UINT8 CompletionCode = (Waitor->EventOut.DWord[2] >> 24) & 0xFF;
    XhciDeQueueEventWaitor(XhciDevice, Waitor);
    XhciFreeEventWaitor(Waitor);
    if(CompletionCode != 1){
        LouPrint("XhciHcdCreateEndpoint():BAD COMPLETION:%d\n", CompletionCode);
        return STATUS_UNSUCCESSFUL;
    }

    return STATUS_SUCCESS;
}


LOUSTATUS XhciHcdDestroyEndpoint(PUSB_ENDPOINT_OBJECT Endpoint){
    UINT8 DeviceAddress = UsbCoreGetEndpointDeviceAddress(Endpoint);
    if(!DeviceAddress){
        return STATUS_SUCCESS;
    }
    UINT8 EndpointID = UsbCoreGetEndpointId(Endpoint);
    if(!EndpointID){
        return STATUS_SUCCESS;
    }

    PUSB_PIPE_OBJECT Pipe = Endpoint->PipeObject;
    PUSB_DEVICE_OBJECT UsbDevice = Pipe->UsbDevice;
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)UsbDevice->Hcd->HcdPrivateData;
    PXHCI_DEVICE_PRIVATE_DATA DevPrivateData = (PXHCI_DEVICE_PRIVATE_DATA)UsbDevice->HcdPrivateData;

    BOOLEAN In = (USB_PIPE_FLAGS_GET_INOUT(Pipe->PipeFlags) & USB_PIPE_FLAGS_HAS_INPUT) ? true : false;
    SIZE Dci = XhciGetDci(DevPrivateData, Pipe, In);

    SIZE CtxSize = DevPrivateData->ContextSize;
    memset(DevPrivateData->SlotContextInData, 0, CtxSize * 33);

    UINT32* InputCtrlCtx = (UINT32*)((UINT8*)DevPrivateData->SlotContextInData);
    UINT32* SlotCtx      = (UINT32*)((UINT8*)DevPrivateData->SlotContextInData + (1 * CtxSize));

    InputCtrlCtx[0] = (1 << Dci);
    InputCtrlCtx[1] = (1 << 0);

    UINT32* OutSlotCtx = (UINT32*)DevPrivateData->SlotContextOutData;
    memcpy(SlotCtx, OutSlotCtx, sizeof(UINT32) * 8);

    UINT32 HighestDci = 1;
    for(SIZE i = 31; i >= 2; i--){
        if(i == Dci){
            continue;
        }
        UINT32* OutEpCtx = (UINT32*)((UINT8*)DevPrivateData->SlotContextOutData + (i * CtxSize));
        UINT8 EpState = OutEpCtx[0] & 0x07;
        if(EpState != 0){
            HighestDci = (UINT32)i;
            break;
        }
    }
    SlotCtx[0] = (SlotCtx[0] & ~(0x1F << 27)) | (HighestDci << 27);

    LouKeMemoryBarrier();

    TRB_RING_HANDLE RingHandle;
    UINT64 InputCtxPhys = (UINT64)(UINT8*)XhciGetDmaAddress(DevPrivateData->SlotContextInData);
    UINT32 Slot = DevPrivateData->SlotID;

    MutexLock(&XhciDevice->CommandRingManager.RingLock);

    LOUSTATUS Status = XhciAllocateCommandTrb(XhciDevice, &RingHandle);
    if(Status != STATUS_SUCCESS){
        MutexUnlock(&XhciDevice->CommandRingManager.RingLock);
        LouPrint("XhciHcdDestroyEndpoint():FAILED_ALLOC_TRB\n");
        return Status;
    }

    RingHandle.Trb->DWord[0] = (UINT32)(InputCtxPhys & UINT32_MAX);
    RingHandle.Trb->DWord[1] = (UINT32)((InputCtxPhys >> 32) & UINT32_MAX);
    RingHandle.Trb->DWord[2] = 0;
    RingHandle.Trb->DWord[3] = ((Slot & 0xFF) << 24) | (12 << 10) | (RingHandle.TrbCycleBit & 1);

    PXHCI_EVENT_WAITOR Waitor = XhciAllocateEventWaitor();
    if(!Waitor){
        LouPrint("XhciHcdDestroyEndpoint:XhciAllocateEventWaitor()\n");
        while(1);
    }
    Status =  XhciQueueEventWaitor(
        XhciDevice,
        Waitor,
        33,
        XhciGetDmaAddress(RingHandle.Trb),
        5000
    );

    LouKeMemoryBarrier();
    XhciDevice->DoorbellRegisters->Doorbell[0] = 0;
    MutexUnlock(&XhciDevice->CommandRingManager.RingLock);

    Status = XhciWaitForEvent(Waitor);
    if(Status != STATUS_SUCCESS){
        XhciDeQueueEventWaitor(XhciDevice, Waitor);
        XhciFreeEventWaitor(Waitor);
        LouPrint("XhciHcdDestroyEndpoint():NO EVENT\n");
        return STATUS_TIMEOUT;
    }

    UINT8 CompletionCode = (Waitor->EventOut.DWord[2] >> 24) & 0xFF;
    XhciDeQueueEventWaitor(XhciDevice, Waitor); 
    XhciFreeEventWaitor(Waitor);
    if((CompletionCode != 1) && (!UsbCoreEndpointDeviceHandlingDisconnect(Endpoint))){
        LouPrint("XhciHcdDestroyEndpoint():BAD COMPLETION:%d\n", CompletionCode);
        return STATUS_UNSUCCESSFUL;
    }
    PXHCI_RING_MANAGER RingManager = XhciGetRingManager(DevPrivateData, Pipe, In);
    XhciDeInitializeTransferRingManager(XhciDevice, RingManager);
    
    return STATUS_SUCCESS;
}

LOUSTATUS XhciHcdChangeEndpointPacketSize(PUSB_ENDPOINT_OBJECT Endpoint, SIZE PacketSize){
    if(!Endpoint || !Endpoint->PipeObject || !Endpoint->PipeObject->UsbDevice){
        return STATUS_INVALID_PARAMETER;
    }

    PUSB_PIPE_OBJECT Pipe = Endpoint->PipeObject;
    PUSB_DEVICE_OBJECT UsbDevice = Pipe->UsbDevice;

    Endpoint->MaxPacketSize = PacketSize;

    UINT8 DeviceAddress = UsbCoreGetEndpointDeviceAddress(Endpoint);
    if(!DeviceAddress || !UsbDevice->HcdPrivateData){
        return STATUS_SUCCESS;
    }

    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)UsbDevice->Hcd->HcdPrivateData;
    PXHCI_DEVICE_PRIVATE_DATA DevPrivateData = (PXHCI_DEVICE_PRIVATE_DATA)UsbDevice->HcdPrivateData;

    BOOLEAN In = (USB_PIPE_FLAGS_GET_INOUT(Pipe->PipeFlags) & USB_PIPE_FLAGS_HAS_INPUT) ? true : false;
    SIZE Dci = XhciGetDci(DevPrivateData, Pipe, In);

    SIZE CtxSize = DevPrivateData->ContextSize;
    memset(DevPrivateData->SlotContextInData, 0, CtxSize * 33);

    UINT32* InputCtrlCtx = (UINT32*)((UINT8*)DevPrivateData->SlotContextInData);
    UINT32* InEpContext  = (UINT32*)((UINT8*)DevPrivateData->SlotContextInData + ((Dci + 1) * CtxSize));
    UINT32* OutEpContext = (UINT32*)((UINT8*)DevPrivateData->SlotContextOutData + (Dci * CtxSize));

    InputCtrlCtx[0] = 0;
    InputCtrlCtx[1] = (1 << Dci);

    memcpy(InEpContext, OutEpContext, sizeof(UINT32) * 8);

    UINT32 NewMaxPacket = (UINT32)(PacketSize & 0xFFFF);
    InEpContext[1] = (InEpContext[1] & 0x0000FFFF) | (NewMaxPacket << 16);

    LouKeMemoryBarrier();

    TRB_RING_HANDLE RingHandle;
    UINT64 InputCtxPhys = (UINT64)(UINT8*)XhciGetDmaAddress(DevPrivateData->SlotContextInData);
    UINT32 Slot = DevPrivateData->SlotID;

    MutexLock(&XhciDevice->CommandRingManager.RingLock);

    LOUSTATUS Status = XhciAllocateCommandTrb(XhciDevice, &RingHandle);
    if(Status != STATUS_SUCCESS){
        MutexUnlock(&XhciDevice->CommandRingManager.RingLock);
        LouPrint("XhciHcdChangeEndpointPacketSize():FAILED_ALLOC_TRB\n");
        return Status;
    }

    RingHandle.Trb->DWord[0] = (UINT32)(InputCtxPhys & UINT32_MAX);
    RingHandle.Trb->DWord[1] = (UINT32)((InputCtxPhys >> 32) & UINT32_MAX);
    RingHandle.Trb->DWord[2] = 0;
    RingHandle.Trb->DWord[3] = ((Slot & 0xFF) << 24) | (13 << 10) | (RingHandle.TrbCycleBit & 1);

    PXHCI_EVENT_WAITOR Waitor = XhciAllocateEventWaitor();
    if(!Waitor){
        LouPrint("XhciHcdChangeEndpointPacketSize:XhciAllocateEventWaitor()\n");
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
        LouPrint("XhciHcdChangeEndpointPacketSize():Failed To Queue Event Waitor\n");
        return Status;
    }

    LouKeMemoryBarrier();
    XhciDevice->DoorbellRegisters->Doorbell[0] = 0;
    MutexUnlock(&XhciDevice->CommandRingManager.RingLock);

    Status = XhciWaitForEvent(Waitor);
    if(Status != STATUS_SUCCESS){
        XhciDeQueueEventWaitor(XhciDevice, Waitor);
        XhciFreeEventWaitor(Waitor);
        LouPrint("XhciHcdChangeEndpointPacketSize():NO EVENT\n");
        return STATUS_TIMEOUT;
    }

    UINT8 CompletionCode = (Waitor->EventOut.DWord[2] >> 24) & 0xFF;
    XhciDeQueueEventWaitor(XhciDevice, Waitor);
    XhciFreeEventWaitor(Waitor);
    if(CompletionCode != 1){
        LouPrint("XhciHcdChangeEndpointPacketSize():BAD COMPLETION:%d\n", CompletionCode);
        return STATUS_UNSUCCESSFUL;
    }
    return STATUS_SUCCESS;
}

SIZE XhciGetHcdRhPortCount(PUSB_HCD_OBJECT HcdObject){
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)HcdObject->HcdPrivateData;
    return XhciDevice->Capabilities.MaxPorts;
}   

RHPORT_STATUS XhciGetHcdRhPortStatus(PUSB_HCD_OBJECT HcdObject, UINT32 Port){
    if(Port >= XhciGetHcdRhPortCount(HcdObject)){
        return RHPORT_STATUS_NO_DEVICE;
    }
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)HcdObject->HcdPrivateData;
    UINT32 PortSc = XhciDevice->OperationalRegisters->Ports[Port].PortStatusControl; 
    UINT32 Pls;

    if(!(PortSc & XHCI_PORTSC_CSS)){
        LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Port], 0);
        return RHPORT_STATUS_NO_DEVICE;
    }

    if(!(PortSc & XHCI_PORTSC_PED)){
        return RHPORT_STATUS_NEEDS_RESET;
    }
    Pls = ((PortSc >> XHCI_PORTSC_PLS_SHIFT) & XHCI_PORTSC_PLS_MASK); 
    if(Pls == XHCI_PLS_U0_STATE){
        return RHPORT_STATUS_RUNNING;
    }

    if((Pls >= XHCI_PLS_U1_STATE) && (Pls <= XHCI_PLS_U3_STATE)){
        return RHPORT_STATUS_IDLE;
    } 

    return RHPORT_STATUS_NEEDS_RESET;
}

UINT8 XhciGetPortMajorVersion(PXHCI_DEVICE XhciDevice, UINT32 ZeroBasedPort){
    UINT32 HccParams1 = XhciDevice->CapRegisters->HccParams1;
    UINT32 ExtOffset  = ((HccParams1 >> 16) & 0xFFFF) << 2;
    if(!ExtOffset){
        return 0;
    }

    UINT8* CapPtr = (UINT8*)XhciDevice->CapRegisters + ExtOffset;
    UINT32 OneBasedPort = ZeroBasedPort + 1;

    while(1){
        UINT32 DWord0 = *(volatile UINT32*)CapPtr;
        UINT8  CapId  = DWord0 & 0xFF;
        UINT8  Next   = (DWord0 >> 8) & 0xFF;

        if(CapId == 2){
            UINT8  MajorRev  = (DWord0 >> 24) & 0xFF;
            UINT32 DWord2    = *(volatile UINT32*)(CapPtr + 8);
            UINT8  PortStart = DWord2 & 0xFF;
            UINT8  PortCount = (DWord2 >> 8) & 0xFF;

            if((OneBasedPort >= PortStart) && (OneBasedPort < (PortStart + PortCount))){
                return MajorRev;
            }
        }

        if(!Next){
            break;
        }
        CapPtr += ((UINT32)Next << 2);
    }

    return 0;
}


LOUSTATUS XhciResetRhPort(PUSB_HCD_OBJECT HcdObject, UINT32 Port){
    if(Port >= XhciGetHcdRhPortCount(HcdObject)){
        return STATUS_NO_SUCH_DEVICE;
    }
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)HcdObject->HcdPrivateData;
    PULONG PortScReg = (PULONG)LouKeCastToUnalignedPointer((PVOID)&XhciDevice->OperationalRegisters->Ports[Port].PortStatusControl); 
    ULONG PortSc = *PortScReg;    
    if(!(PortSc & XHCI_PORTSC_CSS)){
        LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Port], 0);
        return STATUS_NO_SUCH_DEVICE;
    }

    UINT32 Pls = (PortSc >> XHCI_PORTSC_PLS_SHIFT) & XHCI_PORTSC_PLS_MASK;
    ULONG ResetBit = XHCI_PORTSC_PR;

    if((XhciGetPortMajorVersion(XhciDevice, Port) == 3) && ((Pls == XHCI_PLS_INACTIVE) || (Pls == XHCI_PLS_COMPLIANCE_MODE))){
        ResetBit = XHCI_PORTSC_WPR;
    }

    PortSc = (PortSc & XHCI_PORTSC_PRESERVE_MASK) | (PortSc & XHCI_PORTSC_CHANGE_MASK) | ResetBit;
    *PortScReg = PortSc;

    LOUSTATUS Status = LouKeWaitForUlongRegisterConditionMs(
        PortScReg,
        5000,
        XHCI_PORTSC_PR | XHCI_PORTSC_WPR,
        0
    );
    if(Status != STATUS_SUCCESS){
        LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Port], 0);
        return Status;
    }

    PortSc = *PortScReg;
    ULONG ResetChangeBits = PortSc & (XHCI_PORTSC_PRC | XHCI_PORTSC_WRC);
    if(ResetChangeBits){
        *PortScReg = (PortSc & XHCI_PORTSC_PRESERVE_MASK) | ResetChangeBits;
    }

    if(!(PortSc & XHCI_PORTSC_CSS) || !(PortSc & XHCI_PORTSC_PED)){
        LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Port], 0);
        return STATUS_NO_SUCH_DEVICE;
    }

    return STATUS_SUCCESS;
}


LOUSTATUS XhciStartRhPort(PUSB_HCD_OBJECT HcdObject, UINT32 Port){
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)HcdObject->HcdPrivateData;
    if(Port >= XhciGetHcdRhPortCount(HcdObject)){
        LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Port], 0);
        return STATUS_NO_SUCH_DEVICE;
    }
    PULONG PortScReg = (PULONG)LouKeCastToUnalignedPointer((PVOID)&XhciDevice->OperationalRegisters->Ports[Port].PortStatusControl);
    ULONG PortSc = *PortScReg;

    if(!(PortSc & XHCI_PORTSC_CSS)){
        LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Port], 0);
        return STATUS_NO_SUCH_DEVICE;
    }
    ULONG Pls = ((PortSc >> XHCI_PORTSC_PLS_SHIFT) & XHCI_PORTSC_PLS_MASK);
    if((PortSc & XHCI_PORTSC_PED) && (Pls == XHCI_PLS_U0_STATE)){
        return STATUS_SUCCESS;
    }
    if(!(PortSc & XHCI_PORTSC_PP)){
        *PortScReg = (PortSc & XHCI_PORTSC_PRESERVE_MASK) | XHCI_PORTSC_PP;
        LOUSTATUS Status = LouKeWaitForUlongRegisterConditionMs(
            PortScReg,
            100,
            XHCI_PORTSC_PP,
            XHCI_PORTSC_PP
        );
        if(Status != STATUS_SUCCESS){
            LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Port], 0);
            return Status;
        }
        PortSc = *PortScReg;
        Pls = ((PortSc >> XHCI_PORTSC_PLS_SHIFT) & XHCI_PORTSC_PLS_MASK);
    }
    if((PortSc & XHCI_PORTSC_PED) && (Pls >= XHCI_PLS_U1_STATE) && (Pls <= XHCI_PLS_U3_STATE)){
        ULONG Next = (PortSc & (XHCI_PORTSC_PRESERVE_MASK & ~(XHCI_PORTSC_PLS_MASK << XHCI_PORTSC_PLS_SHIFT)));
        Next |= (XHCI_PLS_U0_STATE << XHCI_PORTSC_PLS_SHIFT) | XHCI_PORTSC_LWS;
        *PortScReg = Next;

        return LouKeWaitForUlongRegisterConditionMs(
            PortScReg,
            100,
            (XHCI_PORTSC_PLS_MASK << XHCI_PORTSC_PLS_SHIFT),
            (XHCI_PLS_U0_STATE << XHCI_PORTSC_PLS_SHIFT)
        );
    }
    return XhciResetRhPort(HcdObject, Port);
}

LOUSTATUS XhciStopRhPort(PUSB_HCD_OBJECT HcdObject, UINT32 Port){
    if(Port >= XhciGetHcdRhPortCount(HcdObject)){
        return STATUS_NO_SUCH_DEVICE;
    }
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)HcdObject->HcdPrivateData;
    PULONG PortScReg = (PULONG)LouKeCastToUnalignedPointer((PVOID)&XhciDevice->OperationalRegisters->Ports[Port].PortStatusControl);
    ULONG PortSc = *PortScReg;
    if(!(PortSc & XHCI_PORTSC_CSS)){
        LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Port], 0);
        return STATUS_NO_SUCH_DEVICE;
    }
    ULONG Pls = ((PortSc >> XHCI_PORTSC_PLS_SHIFT) & XHCI_PORTSC_PLS_MASK);
    if(!(PortSc & XHCI_PORTSC_PED) || (Pls == XHCI_PLS_U3_STATE)){
        LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Port], 0);
        return STATUS_SUCCESS;
    }
    ULONG Next = (PortSc & (XHCI_PORTSC_PRESERVE_MASK & ~XHCI_PORTSC_PLS));
    Next |= (XHCI_PLS_U3_STATE << XHCI_PORTSC_PLS_SHIFT) | XHCI_PORTSC_LWS;
    *PortScReg = Next;
    LOUSTATUS Status = LouKeWaitForUlongRegisterConditionMs(
        PortScReg,
        100,
        XHCI_PORTSC_PLS,
        (XHCI_PLS_U3_STATE << XHCI_PORTSC_PLS_SHIFT)
    );
    if(Status != STATUS_SUCCESS){
        LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Port], 0);
        return Status;
    }
    *PortScReg = ((*PortScReg) & XHCI_PORTSC_PRESERVE_MASK) | XHCI_PORTSC_PLC;
    return STATUS_SUCCESS;
}


LOUSTATUS XhciDeviceAllocateAddress(
    PUSB_HCD_OBJECT     HcdObject, 
    PUSB_DEVICE_OBJECT  Device
){
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)HcdObject->HcdPrivateData;
    UINT32 Slot;
    SIZE CtxSize = XhciDevice->Capabilities.Context64Byte ? 64 : 32;
    PXHCI_DEVICE_PRIVATE_DATA PrivateData = LouKeMallocType(XHCI_DEVICE_PRIVATE_DATA, KERNEL_GENERIC_MEMORY);
    BOOLEAN RoothubDevice = Device->Uplink ? false : true;
    if(!PrivateData){
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    PrivateData->ContextSize = CtxSize;

    if(RoothubDevice){
        UINT32 PortSc = XhciDevice->OperationalRegisters->Ports[Device->PortNumber].PortStatusControl;
        UINT32 PortSpeed = (PortSc >> 10) & 0xF;
        Device->PortSpeed = PortSpeed;
    }    

    Device->HcdPrivateData = (PVOID)PrivateData;

    LOUSTATUS Status = XhciAllocateTransferDmaMemory(XhciDevice, CtxSize * 32, 64, &PrivateData->SlotContextOutData);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciDeviceAllocateAddress():Unable To Allocate Slot Out Data\n");
        LouKeFree(PrivateData);
        if(RoothubDevice)LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Device->PortNumber], 0);
        return Status;
    }
    Status = XhciAllocateTransferDmaMemory(XhciDevice, CtxSize * 33, 64, &PrivateData->SlotContextInData);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciDeviceAllocateAddress():Unable To Allocate Slot In Data\n");
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextOutData);
        LouKeFree(PrivateData);
        if(RoothubDevice)LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Device->PortNumber], 0);
        return Status;
    }
    Status = XhciInitializeTransferRingManager(XhciDevice, &PrivateData->TransferRing[0]);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciDeviceAllocateAddress():Unable To Initialize Transfer Ring\n");
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextInData);
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextOutData);
        LouKeFree(PrivateData);
        if(RoothubDevice)LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Device->PortNumber], 0);
        return Status;
    }
    Status = XhciEnableSlot(XhciDevice, &Slot);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciDeviceAllocateAddress():FAILED_ES\n");
        XhciDeInitializeTransferRingManager(XhciDevice, &PrivateData->TransferRing[0]);
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextInData);
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextOutData);
        LouKeFree(PrivateData);
        if(RoothubDevice)LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Device->PortNumber], 0);
        return Status;
    }

    PrivateData->SlotID = Slot;

    UINT64* Dcbaa = (UINT64*)(UINT8*)XhciDevice->VirtualDcbaapAddress;
    Dcbaa[Slot] = (UINT64)(UINT8*)XhciGetDmaAddress(PrivateData->SlotContextOutData);

    UINT32* InputCtrlCtx = (UINT32*)((UINT8*)PrivateData->SlotContextInData);
    UINT32* SlotCtx      = (UINT32*)((UINT8*)PrivateData->SlotContextInData + (1 * CtxSize));
    UINT32* Ep0Context   = (UINT32*)((UINT8*)PrivateData->SlotContextInData + (2 * CtxSize));

    InputCtrlCtx[0] = 0;
    InputCtrlCtx[1] = 0x3;

    SlotCtx[0] = (1 << 27) | (Device->PortSpeed << 20);
    SlotCtx[1] = (((Device->PortNumber + 1) & 0xFF) << 16);

    UINT32 MaxPacketSize = 8;
    if(Device->PortSpeed == 3){
        MaxPacketSize = 64;
    }
    else if(Device->PortSpeed >= 4){
        MaxPacketSize = 512;
    }

    Ep0Context[1] = (MaxPacketSize << 16) | (4 << 3) | (3 << 1);

    UINT64 RingPhys = (UINT64)(UINT8*)&PrivateData->TransferRing[0].PhysicalRing[0];
    Ep0Context[2] = ((UINT32)(RingPhys & UINT32_MAX)) | 1;
    Ep0Context[3] = (UINT32)((RingPhys >> 32) & UINT32_MAX);
    Ep0Context[4] = 8;

    LouKeMemoryBarrier();

    TRB_RING_HANDLE RingHandle;
    UINT64 InputCtxPhys = (UINT64)(UINT8*)XhciGetDmaAddress(PrivateData->SlotContextInData);

    MutexLock(&XhciDevice->CommandRingManager.RingLock);

    Status = XhciAllocateCommandTrb(XhciDevice, &RingHandle);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciDeviceAllocateAddress():FAILED_ALLOC_TRB\n");
        XhciDeInitializeTransferRingManager(XhciDevice, &PrivateData->TransferRing[0]);
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextInData);
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextOutData);
        LouKeFree(PrivateData);
        if(RoothubDevice)LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Device->PortNumber], 0);
        return Status;
    }

    RingHandle.Trb->DWord[0] = (UINT32)(InputCtxPhys & UINT32_MAX);
    RingHandle.Trb->DWord[1] = (UINT32)((InputCtxPhys >> 32) & UINT32_MAX);
    RingHandle.Trb->DWord[2] = 0;
    RingHandle.Trb->DWord[3] = ((Slot & 0xFF) << 24) | (11 << 10) | (RingHandle.TrbCycleBit & 1);

    PXHCI_EVENT_WAITOR Waitor = XhciAllocateEventWaitor();
    if(!Waitor){
        LouPrint("XhciHcdAllocateAddress:XhciAllocateEventWaitor()\n");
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
        LouPrint("XhciHcdAllocateAddress():Failed To Queue Event Waitor\n");
        XhciDeInitializeTransferRingManager(XhciDevice, &PrivateData->TransferRing[0]);
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextInData);
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextOutData);
        LouKeFree(PrivateData);
        if(RoothubDevice)LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Device->PortNumber], 0);
        return Status;
    }

    LouKeMemoryBarrier();
    XhciDevice->DoorbellRegisters->Doorbell[0] = 0;

    MutexUnlock(&XhciDevice->CommandRingManager.RingLock);

    Status = XhciWaitForEvent(Waitor);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciDeviceAllocateAddress():NO EVENT\n");
        XhciDeQueueEventWaitor(XhciDevice, Waitor);
        XhciFreeEventWaitor(Waitor);
        XhciDeInitializeTransferRingManager(XhciDevice, &PrivateData->TransferRing[0]);
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextInData);
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextOutData);
        LouKeFree(PrivateData);
        if(RoothubDevice)LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Device->PortNumber], 0);
        return Status;
    }
    UINT8 CompletionCode = (Waitor->EventOut.DWord[2] >> 24) & 0xFF;
        
    XhciDeQueueEventWaitor(XhciDevice, Waitor);
    XhciFreeEventWaitor(Waitor);

    if(CompletionCode != 1){
        LouPrint("XhciDeviceAllocateAddress():BAD COMPLETION:%d\n", CompletionCode);
        XhciDeInitializeTransferRingManager(XhciDevice, &PrivateData->TransferRing[0]);
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextInData);
        XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextOutData);
        LouKeFree(PrivateData);
        if(RoothubDevice)LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Device->PortNumber], 0);
        return Status;
    }

    UINT32* OutSlotCtx = (UINT32*)PrivateData->SlotContextOutData;
    Device->DeviceAddress = OutSlotCtx[3] & 0xFF;

    if(RoothubDevice)LouKeSetAtomicBoolean(&XhciDevice->PortLocks[Device->PortNumber], 0);
    return STATUS_SUCCESS;
}

LOUSTATUS XhciDeviceFreeAddress(
    PUSB_HCD_OBJECT     HcdObject, 
    PUSB_DEVICE_OBJECT  Device
){
    if(!HcdObject || !Device || !Device->HcdPrivateData){
        return STATUS_INVALID_PARAMETER;
    }

    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)HcdObject->HcdPrivateData;
    PXHCI_DEVICE_PRIVATE_DATA PrivateData = (PXHCI_DEVICE_PRIVATE_DATA)Device->HcdPrivateData;
    UINT32 Slot = PrivateData->SlotID;

    TRB_RING_HANDLE RingHandle;
    PXHCI_EVENT_WAITOR Waitor = XhciAllocateEventWaitor();
    if(!Waitor){
        LouPrint("XhciDeviceFreeAddress:XhciAllocateEventWaitor()\n");
        while(1);
    }

    MutexLock(&XhciDevice->CommandRingManager.RingLock);

    LOUSTATUS Status = XhciAllocateCommandTrb(XhciDevice, &RingHandle);
    if(Status != STATUS_SUCCESS){
        XhciFreeEventWaitor(Waitor);
        MutexUnlock(&XhciDevice->CommandRingManager.RingLock);
        LouPrint("XhciDeviceFreeAddress():FAILED_ALLOC_TRB\n");
        return Status;
    }

    RingHandle.Trb->DWord[0] = 0;
    RingHandle.Trb->DWord[1] = 0;
    RingHandle.Trb->DWord[2] = 0;
    RingHandle.Trb->DWord[3] = ((Slot & 0xFF) << 24) | (10 << 10) | (RingHandle.TrbCycleBit & 1);

    Status = XhciQueueEventWaitor(
        XhciDevice,
        Waitor,
        33,
        XhciGetDmaAddress(RingHandle.Trb),
        5000
    );
    if(Status != STATUS_SUCCESS){
        XhciFreeEventWaitor(Waitor);
        MutexUnlock(&XhciDevice->CommandRingManager.RingLock);
        LouPrint("XhciDeviceFreeAddress():Failed To Queue Event Waitor\n");
        return Status;
    }

    LouKeMemoryBarrier();
    XhciDevice->DoorbellRegisters->Doorbell[0] = 0;

    MutexUnlock(&XhciDevice->CommandRingManager.RingLock);

    Status = XhciWaitForEvent(Waitor);
    if(Status != STATUS_SUCCESS){
        XhciDeQueueEventWaitor(XhciDevice, Waitor);
        XhciFreeEventWaitor(Waitor);
        LouPrint("XhciDeviceFreeAddress():NO EVENT\n");
        return Status;
    }

    UINT8 CompletionCode = (Waitor->EventOut.DWord[2] >> 24) & 0xFF;

    XhciDeQueueEventWaitor(XhciDevice, Waitor);
    XhciFreeEventWaitor(Waitor);

    if((CompletionCode != 1) && (CompletionCode != 11)){
        LouPrint("XhciDeviceFreeAddress():BAD COMPLETION:%d\n", CompletionCode);
        return STATUS_UNSUCCESSFUL;
    }

    UINT64* Dcbaa = (UINT64*)(UINT8*)XhciDevice->VirtualDcbaapAddress;
    Dcbaa[Slot] = 0;
    LouKeMemoryBarrier();

    XhciDeInitializeTransferRingManager(XhciDevice, &PrivateData->TransferRing[0]);

    XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextInData);
    XhciFreeTransferDmaMemory(XhciDevice, PrivateData->SlotContextOutData);

    LouKeFree(PrivateData);
    Device->HcdPrivateData = NULL;
    Device->DeviceAddress = 0;

    return STATUS_SUCCESS;
}


static LOUSTATUS XhciAllocateFromTransferBuffer(PXHCI_RING_MANAGER TransferRing, PTRB_RING_HANDLE TmpHandle){
    SIZE Timeout = 10000;
    LOUSTATUS Status = STATUS_INSUFFICIENT_RESOURCES;
    while(Status != STATUS_SUCCESS){
        Status = XhciAllocateTransferTrb(TransferRing, TmpHandle);
        if(Status != STATUS_SUCCESS){
            LouKeThreadSleep(100);
            Timeout -= 100;
        }
        if(!Timeout){
            return STATUS_FATAL_MEMORY_EXHAUSTION; //this status signifies USB Core the device to trigger a complete reset on the HCD (no loustatus variables at this time reflect a hung device specificaly)
        }
    }
    return STATUS_SUCCESS;
}


static LOUSTATUS XhciPrepControlTransfer(
    PUSB_TRANSFER_OBJECT    Transfer
){
    UINT32* SetupPacket = (UINT32*)Transfer->SetupData;
    PXHCI_DEVICE_PRIVATE_DATA DevPrivateData = (PXHCI_DEVICE_PRIVATE_DATA)Transfer->UsbDevice->HcdPrivateData;
    PXHCI_TRANSFER_PRIVATE_DATA PrivateData = (PXHCI_TRANSFER_PRIVATE_DATA)Transfer->HcdPrivateData;
    PXHCI_RING_MANAGER TransferRing = XhciGetRingManager(DevPrivateData, Transfer->Pipe, (Transfer->TransferFlags & USB_TRANSFER_FLAG_DATA_OUT) ? false : true);
    TRB_RING_HANDLE TmpData, TmpStatus;
    LOUSTATUS Status;
    UINT8 Trt = Transfer->TransferFlags & USB_TRANSFER_FLAG_NO_DATA ? 0 : 1;
    UINT32 StatusDirection = 1; 
    if(Trt){
        Trt = (Transfer->TransferFlags & USB_TRANSFER_FLAG_DATA_OUT) ? 2 : 3; 
    }
    if(Trt == 3){
        StatusDirection = 0;
    }

    if(Transfer->Transfer->Type == LOUSINE_DMA_TRANSFER_TYPE_SCATTERED){
        LouPrint("XhciPrepTransfer() ScatterGather\n");
        while(1);
    }
    Status = XhciAllocateFromTransferBuffer(TransferRing, &PrivateData->Trb0);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    if(Trt){
        Status = XhciAllocateFromTransferBuffer(TransferRing, &TmpData);
        if(Status != STATUS_SUCCESS){
            return Status;
        }
    }
    Status = XhciAllocateFromTransferBuffer(TransferRing, &TmpStatus);
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    XhciEncodeGenericTransferTrb(&PrivateData->Trb0Data, SetupPacket[0], SetupPacket[1], 8, (Trt << 16) | (2 << 10) | (1 << 6) | (PrivateData->Trb0.TrbCycleBit & 1));
    if(Trt){
        UINT64 PhysAddr = XhciGetDmaAddress((UINT8*)Transfer->Transfer->StandardTransfer.DmaAddress);
        UINT32 Dir = (Transfer->TransferFlags & USB_TRANSFER_FLAG_DATA_OUT) ? 0 : (1 << 16);
        XhciEncodeGenericTransferTrb(
            TmpData.Trb,
            (UINT32)(PhysAddr & UINT32_MAX),
            (UINT32)((PhysAddr >> 32) & UINT32_MAX),
            (UINT32)Transfer->TransferSize,
            Dir | (3 << 10) | (TmpData.TrbCycleBit & 1)
        );
    }
    XhciEncodeGenericTransferTrb(TmpStatus.Trb, 0,0,0, (StatusDirection << 16) | (4 << 10) | (1 << 5) | (TmpStatus.TrbCycleBit & 1));
    
    
    PrivateData->TransferStatus = STATUS_NO_WORK_DONE;
    PrivateData->EndEventIdentifier = XhciGetDmaAddress(TmpStatus.Trb);

    return STATUS_SUCCESS;
}

static LOUSTATUS XhciPrepNormalTransfer(
    PUSB_TRANSFER_OBJECT Transfer
){
    PXHCI_DEVICE_PRIVATE_DATA DevPrivateData = (PXHCI_DEVICE_PRIVATE_DATA)Transfer->UsbDevice->HcdPrivateData;
    PXHCI_TRANSFER_PRIVATE_DATA PrivateData = (PXHCI_TRANSFER_PRIVATE_DATA)Transfer->HcdPrivateData;
    BOOLEAN IsIn = (Transfer->TransferFlags & USB_TRANSFER_FLAG_DATA_OUT) ? false : true;
    PXHCI_RING_MANAGER TransferRing = XhciGetRingManager(DevPrivateData, Transfer->Pipe, IsIn);
    LOUSTATUS Status;

    if(Transfer->Transfer->Type == LOUSINE_DMA_TRANSFER_TYPE_SCATTERED){
        LouPrint("XhciPrepNormalTransfer() ScatterGather\n");
        while(1);
    }

    Status = XhciAllocateFromTransferBuffer(TransferRing, &PrivateData->Trb0);
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    UINT64 PhysAddr = XhciGetDmaAddress((UINT8*)Transfer->Transfer->StandardTransfer.DmaAddress);
    UINT32 Isp = IsIn ? (1 << 2) : 0;
    UINT32 Ioc = (1 << 5);

    XhciEncodeGenericTransferTrb(
        &PrivateData->Trb0Data,
        (UINT32)(PhysAddr & UINT32_MAX),
        (UINT32)((PhysAddr >> 32) & UINT32_MAX),
        (UINT32)(Transfer->TransferSize & 0x1FFFF),
        (1 << 10) | Ioc | Isp | (PrivateData->Trb0.TrbCycleBit & 1)
    );

    PrivateData->TransferStatus = STATUS_NO_WORK_DONE;
    PrivateData->EndEventIdentifier = XhciGetDmaAddress(PrivateData->Trb0.Trb);

    return STATUS_SUCCESS;
}

static LOUSTATUS XhciPrepIsochTransfer(
    PUSB_TRANSFER_OBJECT Transfer
){
    PXHCI_DEVICE_PRIVATE_DATA DevPrivateData = (PXHCI_DEVICE_PRIVATE_DATA)Transfer->UsbDevice->HcdPrivateData;
    PXHCI_TRANSFER_PRIVATE_DATA PrivateData = (PXHCI_TRANSFER_PRIVATE_DATA)Transfer->HcdPrivateData;
    BOOLEAN IsIn = (Transfer->TransferFlags & USB_TRANSFER_FLAG_DATA_OUT) ? false : true;
    PXHCI_RING_MANAGER TransferRing = XhciGetRingManager(DevPrivateData, Transfer->Pipe, IsIn);
    LOUSTATUS Status;

    if(Transfer->Transfer->Type == LOUSINE_DMA_TRANSFER_TYPE_SCATTERED){
        LouPrint("XhciPrepIsochTransfer() ScatterGather\n");
        while(1);
    }

    Status = XhciAllocateFromTransferBuffer(TransferRing, &PrivateData->Trb0);
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    UINT64 PhysAddr = XhciGetDmaAddress((UINT8*)Transfer->Transfer->StandardTransfer.DmaAddress);
    UINT32 Isp = IsIn ? (1 << 2) : 0;
    UINT32 Ioc = (1 << 5);
    UINT32 Sia = (1U << 31);

    XhciEncodeGenericTransferTrb(
        &PrivateData->Trb0Data,
        (UINT32)(PhysAddr & UINT32_MAX),
        (UINT32)((PhysAddr >> 32) & UINT32_MAX),
        (UINT32)(Transfer->TransferSize & 0x1FFFF),
        Sia | (5 << 10) | Ioc | Isp | (PrivateData->Trb0.TrbCycleBit & 1)
    );

    PrivateData->TransferStatus = STATUS_NO_WORK_DONE;
    PrivateData->EndEventIdentifier = XhciGetDmaAddress(PrivateData->Trb0.Trb);

    return STATUS_SUCCESS;
}

LOUSTATUS XhciPrepTransfer(PUSB_TRANSFER_OBJECT Transfer){
    if(!Transfer->UsbDevice->DeviceAddress){
        return STATUS_INVALID_PARAMETER;
    }
    LOUSTATUS Status;
    PXHCI_TRANSFER_PRIVATE_DATA NewPrivateData = LouKeMallocType(XHCI_TRANSFER_PRIVATE_DATA, KERNEL_GENERIC_MEMORY);
    if(!NewPrivateData){
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    NewPrivateData->TransferStatus = STATUS_NO_WORK_DONE;
    Transfer->HcdPrivateData = NewPrivateData;
    return STATUS_SUCCESS;
}

LOUSTATUS XhciCommitTransfer(PUSB_TRANSFER_OBJECT Transfer){
    LOUSTATUS Status;
    if(!Transfer->UsbDevice->DeviceAddress){
        return STATUS_INVALID_PARAMETER;
    }   
    PXHCI_DEVICE_PRIVATE_DATA DevPrivateData = (PXHCI_DEVICE_PRIVATE_DATA)Transfer->UsbDevice->HcdPrivateData;
    PXHCI_TRANSFER_PRIVATE_DATA PrivateData = (PXHCI_TRANSFER_PRIVATE_DATA)Transfer->HcdPrivateData;
    PXHCI_DEVICE XhciDevice = (PXHCI_DEVICE)Transfer->UsbDevice->Hcd->HcdPrivateData;
    UINT8 CompletionCode;
    SIZE Timeout;
    UINT8 TrbType;
    
    if(!PrivateData){
        return STATUS_INVALID_PARAMETER;
    }

    MutexLock(&DevPrivateData->TransferLockOut);

    switch(Transfer->ObjectType){
        case USB_TRANSFER_OBJECT_CONTROL:
            Status = XhciPrepControlTransfer(Transfer);
            break;
        case USB_TRANSFER_OBJECT_BULK:
        case USB_TRANSFER_OBJECT_INTERRUPT:
            Status = XhciPrepNormalTransfer(Transfer);
            break;
        case USB_TRANSFER_OBJECT_ISOCH:
            Status = XhciPrepIsochTransfer(Transfer);
            break;
        default:
            MutexUnlock(&DevPrivateData->TransferLockOut);
            return STATUS_INVALID_PARAMETER;
    }

    if(Status != STATUS_SUCCESS){
        MutexUnlock(&DevPrivateData->TransferLockOut);
        return Status;
    }

    XhciEncodeGenericTransferTrb(
        PrivateData->Trb0.Trb, 
        PrivateData->Trb0Data.DWord[0],
        PrivateData->Trb0Data.DWord[1],
        PrivateData->Trb0Data.DWord[2],
        PrivateData->Trb0Data.DWord[3]
    );
    BOOLEAN IsIn = (Transfer->TransferFlags & USB_TRANSFER_FLAG_DATA_OUT) ? false : true;
    UINT32 Dci = (UINT32)XhciGetDci(DevPrivateData, Transfer->Pipe, IsIn);
    PXHCI_EVENT_WAITOR Waitor = XhciAllocateEventWaitor();
    if(!Waitor){
        LouPrint("XhciHcdCommitTransfer:XhciAllocateEventWaitor()\n");
        while(1);
    }
    Status =  XhciQueueEventWaitor(
        XhciDevice,
        Waitor,
        32,
        PrivateData->EndEventIdentifier,
        5000
    );
    if(Status != STATUS_SUCCESS){
        XhciFreeEventWaitor(Waitor);
        MutexUnlock(&DevPrivateData->TransferLockOut);
        LouPrint("XhciCommitTransfer():Failed To Queue Event Waitor\n");
        return Status;
    }
    LouKeMemoryBarrier();
    
    XhciDevice->DoorbellRegisters->Doorbell[DevPrivateData->SlotID] = Dci;
    
    MutexUnlock(&DevPrivateData->TransferLockOut);
    
    //LouPrint("UsbPortSpeed:%h\n", Transfer->UsbDevice->PortSpeed);

    Status = XhciWaitForEvent(Waitor);
    if(Status != STATUS_SUCCESS){
        LouPrint("XhciCommitTransfer():Timeout While Waiting For Event\n");
        goto _ERROR_OUT;
    }
    CompletionCode = (Waitor->EventOut.DWord[2] >> 24) & 0xFF;
    if((CompletionCode != 1) && (CompletionCode != 13)){
        Status = STATUS_UNSUCCESSFUL;
        goto _ERROR_OUT;
    }
    Status = STATUS_SUCCESS;
_ERROR_OUT:
    XhciDeQueueEventWaitor(XhciDevice, Waitor);
    XhciFreeEventWaitor(Waitor);
    PrivateData->TransferStatus = Status;
    return Status;
}

LOUSTATUS XhciGetTransferStatus(PUSB_TRANSFER_OBJECT Transfer){
    if(!Transfer){
        return STATUS_INVALID_PARAMETER;
    }else if(!Transfer->UsbDevice){
        return STATUS_INVALID_PARAMETER;
    }else if(!Transfer->UsbDevice->DeviceAddress){
        return STATUS_INVALID_PARAMETER;
    }else if(!Transfer->HcdPrivateData){
        return STATUS_UNSUCCESSFUL;
    }
    return ((PXHCI_TRANSFER_PRIVATE_DATA)Transfer->HcdPrivateData)->TransferStatus;
}

LOUSTATUS XhciCleanupTransfer(PUSB_TRANSFER_OBJECT Transfer){
    if(!Transfer->UsbDevice->DeviceAddress){
        return STATUS_INVALID_PARAMETER;
    }
    LouKeFree(Transfer->HcdPrivateData);
    Transfer->HcdPrivateData = 0x00;
    return STATUS_SUCCESS;
}