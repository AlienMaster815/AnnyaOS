#include "Blkdev.h"

DRIVER_EXPORT 
LOUSTATUS 
BlkDevApiReadBlockSegment(
    PBLKDEV_OPENED_BLOCK_SEGMENT    Segment, 
    PVOID                           Buffer, 
    SIZE                            ByteOffset, 
    SIZE                            ByteCount
){
    return LouKeDmaTransferMemCopy(Segment->DmaTransfer, ByteOffset, ByteCount, Buffer, false);
}

