#include "../UsbCore.h"

void UsbCoreHcdIoQueueManager(PVOID Params){
    PTHREAD Thread = LouKeGetCurrentThreadHandle();
    PUSB_HCD_OBJECT HcdObject = (PUSB_HCD_OBJECT)(UINT8*)Params;
    BOOLEAN CommandPolled;
    PUSB_TRANSFER_OBJECT TransferObject;    
    while(1){
        MutexLock(&HcdObject->IoQueueLock);
        TransferObject = ListItemToTypeOrNull(HcdObject->IoQueueItems.NextHeader, USB_TRANSFER_OBJECT, Peers);
        if(!TransferObject){
            MutexUnlock(&HcdObject->IoQueueLock);
            LouKeBlockThread(Thread);
            continue;
        }
        TransferObject->CompletionStatus = HcdObject->Operations->CommitTransfer(TransferObject);
        if(TransferObject->CompletionStatus != STATUS_SUCCESS){
            LouKeListDeleteItem(&TransferObject->Peers);
            LouKeDmaSignalDmaFence(&TransferObject->Transfer->DmaFence);
            goto _NEXT_ITEM;
        }
        TransferObject->CompletionStatus = STATUS_NO_WORK_DONE;
        while(TransferObject->CompletionStatus == STATUS_NO_WORK_DONE){
            TransferObject->CompletionStatus = HcdObject->Operations->GetTransferStatus(TransferObject);
            LouKeYieldExecution();        
        }
        LouKeListDeleteItem(&TransferObject->Peers);
        LouKeDmaSignalDmaFence(&TransferObject->Transfer->DmaFence);
    _NEXT_ITEM:
        MutexUnlock(&HcdObject->IoQueueLock);
    }
}

LOUSTATUS UsbCoreCommitUsbTransferToCommandEngine(
    PUSB_TRANSFER_OBJECT    TransferObject,
    int                     MsTimeout
){
    LouKeSetupDmaTransferFence(TransferObject->Transfer, MsTimeout);
    PUSB_HCD_OBJECT HcdObject = TransferObject->UsbDevice->Hcd;
    LouKIRQL Irql;
    LOUSTATUS Status;
    if(HcdObject->Operations->PrepTransfer){
        Status = HcdObject->Operations->PrepTransfer(TransferObject);
        if(Status != STATUS_SUCCESS){
            return Status;
        }
    }
    MutexLock(&HcdObject->IoQueueLock);
    LouKeListAddTail(&TransferObject->Peers, &HcdObject->IoQueueItems);
    MutexUnlock(&HcdObject->IoQueueLock);
    LouKeUnblockThread(HcdObject->IoQueueManager);
    return STATUS_SUCCESS;
}

LOUSTATUS 
UsbCoreFenceTransferObject(
    PUSB_TRANSFER_OBJECT    TransferObject
){
    PUSB_HCD_OBJECT HcdObject = TransferObject->UsbDevice->Hcd;
    LOUSTATUS Status = LouKeFenceDmaTransfer(TransferObject->Transfer);    
    if(LouKeListItemInList(&TransferObject->Peers)){
        MutexLock(&HcdObject->IoQueueLock);
        LouKeListDeleteItem(&TransferObject->Peers);
        MutexUnlock(&HcdObject->IoQueueLock);
    }
    LOUSTATUS CompletionStatus = TransferObject->CompletionStatus;
    LouKeFinishDmaTransferFence(TransferObject->Transfer);
    if(HcdObject->Operations->CleanupTransfer){
        HcdObject->Operations->CleanupTransfer(TransferObject);
    }
    if(CompletionStatus != STATUS_SUCCESS){
        return CompletionStatus;
    }
    return Status;
}