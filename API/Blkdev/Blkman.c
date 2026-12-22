#include "Blkdev.h"

static 
LOUSTATUS
_BlkDevApiAllocateNewSegmentObject(
    PBLKDEV_OPENED_BLOCK_SEGMENT*   NewSegment
){
    if(!NewSegment){
        return STATUS_INVALID_PARAMETER;
    }
    *NewSegment = LouKeMallocType(BLKDEV_OPENED_BLOCK_SEGMENT, KERNEL_GENERIC_MEMORY);
    return *NewSegment ? STATUS_SUCCESS : STATUS_INSUFFICIENT_RESOURCES;
}

static void _BlkDevApiFreeSegmentObject(
    PBLKDEV_OPENED_BLOCK_SEGMENT Segment
){
    if(Segment){
        LouKeFree(Segment);
    }
}


DRIVER_EXPORT 
LOUSTATUS
BlkDevApiOpenBlockSegment(
    PBLOCK_DEVICE_OBJECT            BlockDevice,
    PBLOCK_SEGMENT                  BlockSegment,
    PBLKDEV_OPENED_BLOCK_SEGMENT*   SegmentOut
){
    if(!BlockDevice || !SegmentOut || !BlockSegment){
        return STATUS_INVALID_PARAMETER;
    }
    SIZE i;
    PBLKDEV_OPENED_BLOCK_SEGMENT TmpSegment;
    MutexLock(&BlockDevice->Loto);
    PBLKDEV_OPENED_BLOCK_SEGMENT NewSegment = 0x00;
    LOUSTATUS Status = STATUS_SUCCESS;
    SIZE BlockNumber = BlockSegment->BlockNumber;
    SIZE BlockCount = BlockSegment->BlockCount;
    SIZE BlockSize = BlkdevApiGetBlockSize(BlockDevice);
    if(!BlockSize){
        BlkDevDbgPrint("BLKDEV.SYS:Block Device(%h) Has An Invalid Block Size\n", BlockDevice);
        MutexUnlock(&BlockDevice->Loto);
        return STATUS_IO_DEVICE_ERROR;
    }
    Status = _BlkDevApiAllocateNewSegmentObject(SegmentOut);
    if(Status != STATUS_SUCCESS){
        BlkDevDbgPrint("BLKDEV.SYS:Block Device(%h) Unable To Allocate New Segment Object\n", BlockDevice);
        goto _ERROR_OUT;
    }
    NewSegment = *SegmentOut;
    NewSegment->BlockSize = BlockSize;
    NewSegment->TotalSize = BlockSize * BlockCount;
    NewSegment->DmaTransfer = LouKeCreateDmaTransfer(BlockDevice->DmaDevice, NewSegment->TotalSize, BlockSize);
    if(!NewSegment->DmaTransfer){
        BlkDevDbgPrint("BLKDEV.SYS:Block Device(%h) Unable To Create Dma Transfer:TransferSize:%h:BlockSize:%h\n", BlockDevice, NewSegment->TotalSize, BlockSize);
        Status = STATUS_INSUFFICIENT_RESOURCES;
        goto _ERROR_OUT;
    }
    NewSegment->BlockSegment = *BlockSegment;
    NewSegment->Device = BlockDevice;
        
    Status = BlkDevReadDeviceSegment(BlockDevice, NewSegment);
    if(Status != STATUS_SUCCESS){   
        BlkDevDbgPrint("BLKDEV.SYS:Block Device(%h) Unable To Read Device Segment\n", BlockDevice);
        goto _ERROR_OUT;
    }
    LouKeListAddTail(&NewSegment->Peers, &BlockDevice->OpenedSegments);
    MutexUnlock(&BlockDevice->Loto);
    return STATUS_SUCCESS;
_ERROR_OUT:
    if(NewSegment && NewSegment->DmaTransfer){
        LouKeDestroyDmaTransfer(NewSegment->DmaTransfer);
    }
    _BlkDevApiFreeSegmentObject(NewSegment);
    MutexUnlock(&BlockDevice->Loto);
    return Status;
}

DRIVER_EXPORT 
LOUSTATUS
BlkDevApiCloseBlockSegment(
    PBLKDEV_OPENED_BLOCK_SEGMENT    Segment
){
    if(!Segment){
        return STATUS_INVALID_PARAMETER;
    }
    PBLOCK_DEVICE_OBJECT BlockDevice = Segment->Device;
    SIZE CurrentReferences;
    MutexLock(&BlockDevice->Loto);
    LouKeListDeleteItem(&Segment->Peers);    
    LouKeDestroyDmaTransfer(Segment->DmaTransfer);
    MutexUnlock(&BlockDevice->Loto);
    _BlkDevApiFreeSegmentObject(Segment);
    return STATUS_SUCCESS;
}
