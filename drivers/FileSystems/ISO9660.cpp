//Copyright GPL-2 Tyler Grenier (2024 - 2026)
#include <LouDDK.h>
#include <Hal.h>

#define ROOT_DIRECTORY_START 156
#define ROOT_DIRECTORY_END 190
#define SIZE_OF_ROOT_DIRECTORY_ENTRY 34

#define ROOT_DIRECTORY_LBA ROOT_DIRECTORY_START + 2
#define ROOT_DIRECTORY_COUNT ROOT_DIRECTORY_START + 10


static bool IsIsoFileSystemEntryFileToken(PBLKDEV_OPENED_BLOCK_SEGMENT OpenSegment, SIZE EntryOffset, size_t EntrySize){
    //the iso Filesystem has two different entryies
    //it has a directory entry and a file entry the 
    //to determine the difference the files have a 
    //;1 at the end of the files string 
    // so add theentry size
    EntryOffset += EntrySize;
    //Subtract two
    EntryOffset -= 2;
    //compare for a ;1
    int Result;
    if(BlkDevApiStrncmp(OpenSegment, EntryOffset, ";1", 2, &Result) != STATUS_SUCCESS){
        return false;
    }
    return (Result == 0);
}


static bool IsPathAFileToken(string Path){
    //The Losuine Kernel's Path system follows 
    //a c string style path it should be noted
    //that a file token is a path with and null
    //terminator or a dot terminator therfore
    //we 1st get the path length
    uint8_t PathLength = CurrentDirectoryStringLength(Path);
    //we then add the path length 
    //to get the Terminator charecter
    Path += PathLength;
    //then we comare the string to known
    //file tokens and return the results
    switch(Path[0]){
        case '.':
        case '\0':
            return true;
        default:
            return false;
    }
}

static bool IsIso9660ItemOfSearch(PBLKDEV_OPENED_BLOCK_SEGMENT OpenSegment, SIZE EntryOffset, string SearchDirectory){
    LOUSTATUS Status;
    bool SearchDirectoryIsFileToken = IsPathAFileToken(SearchDirectory);
    UCHAR StringSize;
    int tResult1, tResult2;
    Status = BlkDevApiReadBlockSegment(OpenSegment, &StringSize, EntryOffset + 32, 1);
    if(Status != STATUS_SUCCESS){
        return false;
    }
    bool DirectoryEntryIsFileToken = IsIsoFileSystemEntryFileToken(OpenSegment, EntryOffset + 33, StringSize);
    //if the item type dosent match thats a clear sign
    if(SearchDirectoryIsFileToken != DirectoryEntryIsFileToken){
        return false;
    }
    //if the value in Directory not the length 
    //of what we are searching for thats a 
    //tale that its not the the file 
    if((SearchDirectoryIsFileToken) && (DirectoryEntryIsFileToken) && ((UCHAR)strlen(SearchDirectory) != (StringSize - 2)))return false;
    //because iso filesystems have file tokens 
    //";1" the best way to handle is when
    //looking for a file make sure the search
    //and directory are tokens and compare
    //the entry length-2 (FOO[32] - 2)
    else if((!SearchDirectoryIsFileToken) && (!DirectoryEntryIsFileToken) && (CurrentDirectoryStringLength(SearchDirectory) != StringSize))return false;
  
    Status = BlkDevApiStrncmp(OpenSegment, EntryOffset + 33, SearchDirectory, StringSize - 2, &tResult1);
    if(Status != STATUS_SUCCESS){
        return false;
    }
    Status = BlkDevApiStrncmp(OpenSegment, EntryOffset + 33, SearchDirectory, StringSize, &tResult2);
    if(Status != STATUS_SUCCESS){
        return false;
    }
  
    if(((SearchDirectoryIsFileToken) && (DirectoryEntryIsFileToken)) && (tResult1 == 0))return true;
    //other wise check for if both entries are
    //Directories the actual value of the entry
    //length is to be compared
    else if(((!SearchDirectoryIsFileToken) && (!DirectoryEntryIsFileToken)) && (tResult2 == 0))return true;
    //if niether of these two scenarios this isnt
    //the Directory we are looking for
    //https://www.youtube.com/watch?v=ihyjXd2C-E8
    else return false;
}


uint32_t ISOGetLBA(PBLKDEV_OPENED_BLOCK_SEGMENT OpenedSeg, SIZE DirectoryOffset){
    uint32_t LBA = 0;
    if(BlkDevApiReadBlockSegment(OpenedSeg, &LBA, DirectoryOffset + 2, sizeof(uint32_t)) != STATUS_SUCCESS){
        return 0x00;
    }
    return LBA;
}

uint32_t ISOGetDirecotrySize(PBLKDEV_OPENED_BLOCK_SEGMENT OpenedSeg, SIZE DirectoryOffset){
    uint32_t DATA_LEN = 0;
    if(BlkDevApiReadBlockSegment(OpenedSeg, &DATA_LEN, DirectoryOffset + 10, sizeof(uint32_t)) != STATUS_SUCCESS){
        return 0x00;
    }
    return DATA_LEN;
}

/*static FILE* ISOLouKeFindDirectory(
    uint32_t RootLBA,
    uint32_t RootSize, 
    uint8_t DrvNum, 
    string Dir,
    bool Seek,
    uint64_t PageFlags
){

    LOUSTATUS Status = STATUS_SUCCESS;
    uint64_t BufferSize = RootSize;

    uint16_t* Test = (uint16_t*)ReadDrive(
        DrvNum,
        RootLBA,
        1,
        &BufferSize,
        &Status
    );
    uint8_t* FOO = (uint8_t*)(uint64_t)Test;

    if(Status != STATUS_SUCCESS){
        ReleaseDriveHandle((PVOID)Test);
        return 0x00;
    }

    
    string NewDir = GetNextDirectoryName(Dir);

    string SearchDirectory = NewDir;

    while(1){
        //LouPrint("SearchDirectory:%s\n", SearchDirectory);
        //LouPrint("String Length:%d\n", FOO[32]);
        //LouPrint("String Value :%s\n", &FOO[33]);

        if (IsIso9660ItemOfSearch(FOO, SearchDirectory)){
            
            //LouPrint("String Length:%d\n", FOO[32]);
            //LouPrint("String Value :%s\n", &FOO[33]);

            //First We are going to look at the LBA
            //to see where the Directory Exists in
            //memory
            RootLBA = ISOGetLBA(FOO);
            //Theen we are going to get the root 
            //size from the directory structure
            RootSize = ISOGetDirecotrySize(FOO);            
            //now if the root size is not 0
            //because some entries will be we
            //are going to round up the data 
            //to the nearest 2048 sector for
            //the sake of the drive 
            if(RootSize){
                BufferSize = ROUND_UP64(RootSize, 2048);
            }
            //now we can free the memory read
            //from the last sector to get ready
            //to allocate memory from the new
            //sector we are about to read
            ReleaseDriveHandle((PVOID)Test);
            
            //before we read the Next sector 
            //we need to return if this is a
            //seek from the OS otherwise we
            //will just waste time reading if
            //we are just looking for a file
            //or Directory
            if(IsPathAFileToken(SearchDirectory) && Seek){
                return (FILE*)1;
            }

            //Now We Can read the next sector
            //now that we cleaned up the last 
            //sector
            Test = (uint16_t*)ReadDrive(
                DrvNum,
                RootLBA,
                BufferSize / 2048,
                &BufferSize,
                &Status
            );
            
            if(Status != STATUS_SUCCESS){
                ReleaseDriveHandle((PVOID)Test);
                return 0x00;
            }

            //now cast from Test to FOO and 
            //then get the next directory
            FOO = (uint8_t*)Test;
            if(IsPathAFileToken(SearchDirectory)){
                //if the end of the path
                //is reached then the file
                //is loaded and can be return
                FILE* LoadedFile = (FILE*)LouKeMallocEx(BufferSize, KILOBYTE_PAGE, PageFlags | UNCACHEABLE_PAGE);
                memcpy(LoadedFile, FOO, BufferSize);
                ReleaseDriveHandle(FOO);

                return LoadedFile;
            }
            SearchDirectory = GetNextDirectoryName(SearchDirectory);

        }
        if(FOO[0] == 0){
            UINT64 Offset = ((UINT64)(FOO - (UINT8*)Test) + 2047) & ~(2047);
            if(Offset >= BufferSize){
                break;
            }
            FOO = ((UINT8*)Test + Offset);
            continue;
        }
        else{
            FOO += FOO[0];   
        }
    }

    LouPrint("Done With Recursion: Could Not Find File\n");
    return 0;
}*/


LOUAPI
LOUSTATUS
Iso9660FileSystemGetVid(
    PLOUSINE_KERNEL_MOUNTED_FILESYSTEM  FileSystem, 
    LOUSTR*                             OutVid
){
    if(!OutVid){
        return STATUS_INVALID_PARAMETER;
    }
    PBLOCK_DEVICE_OBJECT BlockDevice = FileSystem->BlockDevice;
    if(!BlockDevice){
        LouPrint("Iso9660FileSystemGetVid():ERROR No Block Device In Filesystem\n");
        return STATUS_INVALID_PARAMETER;
    }
    LOUSTATUS Status;
    SIZE DevBlkSize = BlkdevApiGetBlockSize(BlockDevice);
    SIZE SegmentCount = ROUND_UP64(2048, DevBlkSize) / DevBlkSize;
    BLOCK_SEGMENT Segment = {
        .BlockNumber = FileSystem->BlockOffset,
        .BlockCount = SegmentCount,
    };
    PBLKDEV_OPENED_BLOCK_SEGMENT Pvd;
    Status = BlkDevApiOpenBlockSegment(BlockDevice, &Segment, &Pvd);
    if(Status != STATUS_SUCCESS){
        LouPrint("Iso9660FileSystemGetVid():ERROR Unable To Open PVD:BLKDEV%h\n", BlockDevice);
        return Status;
    }
    CHAR Foo;
    INT i;
    for(i = 31; i > 0; i--){
        Status = BlkDevApiReadBlockSegment(Pvd, &Foo, 40 + (i - 1), 1);
        if((Status != STATUS_SUCCESS) || (Foo != ' ')){
            break;
        }
    }

    if(Status != STATUS_SUCCESS){
        LouPrint("Iso9660FileSystemGetVid():ERROR Unable To Parse VID String:BLKDEV%h\n", BlockDevice);
        BlkDevApiCloseBlockSegment(Pvd);
        return Status;
    }
    LOUSTR NewString = LouKeMallocArray(CHAR, i + 1, KERNEL_GENERIC_MEMORY);
    if(!NewString){
        LouPrint("Iso9660FileSystemGetVid():ERROR Unable To Allocate New VID\n", BlockDevice);
        BlkDevApiCloseBlockSegment(Pvd);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    Status = BlkDevApiReadBlockSegment(Pvd, NewString, 40, i);
    if(Status != STATUS_SUCCESS){
        LouPrint("Iso9660FileSystemGetVid():ERROR Unable To Parse VID String:BLKDEV%h\n", BlockDevice);
        BlkDevApiCloseBlockSegment(Pvd);
        return Status;
    }
        
    *OutVid = NewString;
    return STATUS_SUCCESS;
}

LOUAPI
LOUSTATUS Iso9660FileSystemScan(PBLOCK_DEVICE_OBJECT BlockDevice, PLOUSINE_KERNEL_MOUNTED_FILESYSTEM* OutFilesystem){
    if((!BlockDevice) || (!OutFilesystem)){
        return STATUS_INVALID_PARAMETER;
    }
    BLOCK_SEGMENT Mbr = {
        .BlockCount = 1,
    };
    SIZE BlockSize = BlkdevApiGetBlockSize(BlockDevice);
    if(!BlockSize){
        LouPrint("Iso9660FileSystemScan():ERROR BLKDEV Has Invalid Size:BLKDEV:%h\n", BlockDevice);
        return STATUS_INVALID_PARAMETER;
    }
    Mbr.BlockNumber = 32768 / BlockSize;
    SIZE BlockCount = BlkdevApiGetBlockCount(BlockDevice);
    if(Mbr.BlockNumber > BlockCount){
        LouPrint("Iso9660FileSystemScan():ERROR PVD BLKNUMBER Exceeds BLKDEV Size:BLKDEV:%h\n", BlockDevice);
        return STATUS_NO_SUCH_FILE;
    }
    PBLKDEV_OPENED_BLOCK_SEGMENT Pvd;
    LOUSTATUS Status = BlkDevApiOpenBlockSegment(BlockDevice, &Mbr, &Pvd);
    if(Status != STATUS_SUCCESS){
        LouPrint("Iso9660FileSystemScan():ERROR Unable To Open PVD Block:BLKDEV:%h\n", BlockDevice);
        return Status;
    }
    UINT64 TmpData;
    UINT8* pTmpData = (UINT8*)&TmpData; 
    PLOUSINE_KERNEL_MOUNTED_FILESYSTEM NewIsoMountedFilesystem;

    Status = BlkDevApiReadBlockSegment(Pvd, pTmpData, 0, 1);
    if(Status != STATUS_SUCCESS){
        LouPrint("Iso9660FileSystemScan():ERROR Unable To Read PVD Block PVDTC:BLKDEV:%h\n", BlockDevice);
        goto _ERROR_OUT;
    }
    if(pTmpData[0] != 0x01){
        LouPrint("Iso9660FileSystemScan():ERROR Invalid PVD Block PVDTC:BLKDEV:%h\n", BlockDevice);
        goto _ERROR_NO_FILE_OUT;
    }
    Status = BlkDevApiReadBlockSegment(Pvd, pTmpData, 1, 5);
    if(Status != STATUS_SUCCESS){
        LouPrint("Iso9660FileSystemScan():ERROR Unable To Read PVD Block VID:BLKDEV:%h\n", BlockDevice);
        goto _ERROR_OUT;
    }
    if(strcmp((LOUSTR)pTmpData, "CD001")){
        LouPrint("Iso9660FileSystemScan():ERROR Invalid PVD Block VID:BLKDEV:%h\n", BlockDevice);
        goto _ERROR_NO_FILE_OUT;
    }
    Status = BlkDevApiReadBlockSegment(Pvd, pTmpData, 6, 1);
    if(Status != STATUS_SUCCESS){
        LouPrint("Iso9660FileSystemScan():ERROR Unable To Read PVD Block Version:BLKDEV:%h\n", BlockDevice);
        goto _ERROR_OUT;
    }
    if(pTmpData[0] != 0x01){
        LouPrint("Iso9660FileSystemScan():ERROR Invalid PVD Block Version:BLKDEV:%h\n", BlockDevice);
        goto _ERROR_NO_FILE_OUT;
    }
    BlkDevApiCloseBlockSegment(Pvd);
    NewIsoMountedFilesystem = LouKeMallocType(LOUSINE_KERNEL_MOUNTED_FILESYSTEM, KERNEL_GENERIC_MEMORY);
    if(!NewIsoMountedFilesystem){
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    NewIsoMountedFilesystem->BlockDevice = BlockDevice;
    NewIsoMountedFilesystem->BlockOffset = Mbr.BlockNumber;
    *OutFilesystem = NewIsoMountedFilesystem;
    return STATUS_SUCCESS;

_ERROR_NO_FILE_OUT:
    Status = STATUS_NO_SUCH_FILE;
_ERROR_OUT:
    BlkDevApiCloseBlockSegment(Pvd);
    return Status;
}

LOUSTATUS Iso9660ParseFileSystemForFileInfo(
    PLOUSINE_KERNEL_MOUNTED_FILESYSTEM  LouKeFileSystem, 
    LOUSTR                              PathAndFile, 
    PLOUSINE_KERNEL_FILE_INFORMATION    OutFile,
    PBLOCK_SEGMENT                      UpperBlockSeg,
    PBLKDEV_OPENED_BLOCK_SEGMENT        UpperOpenSeg
){
    SIZE CurrentIndex = 0;
    UINT8 NextIndexOffset;
    LOUSTATUS Status;
    SIZE BufferSize = UpperBlockSeg->BlockCount * OutFile->BlockSize;
    BLOCK_SEGMENT NextBlockSeg;
    PBLKDEV_OPENED_BLOCK_SEGMENT NextOpenSeg;

    while(1){
        Status = BlkDevApiReadBlockSegment(UpperOpenSeg, &NextIndexOffset, CurrentIndex, 1);
        if(Status != STATUS_SUCCESS){
            return Status;
        }

        if(IsIso9660ItemOfSearch(UpperOpenSeg, CurrentIndex, PathAndFile)){

            NextBlockSeg.BlockNumber = ISOGetLBA(UpperOpenSeg, CurrentIndex);
            if(!NextBlockSeg.BlockNumber){
                return STATUS_NO_SUCH_FILE;
            }
            NextBlockSeg.BlockCount = ISOGetDirecotrySize(UpperOpenSeg, CurrentIndex);
            if(!NextBlockSeg.BlockCount){
                return STATUS_NO_SUCH_FILE;
            }

            NextBlockSeg.BlockCount = ROUND_UP64(NextBlockSeg.BlockCount, OutFile->BlockSize) / OutFile->BlockSize;

            if(IsPathAFileToken(PathAndFile)){
                OutFile->BlockNumber = NextBlockSeg.BlockNumber;
                OutFile->BlockCount = NextBlockSeg.BlockCount;
                return STATUS_SUCCESS;
            }
            Status = BlkDevApiOpenBlockSegment(LouKeFileSystem->BlockDevice, &NextBlockSeg, &NextOpenSeg);
            if(Status != STATUS_SUCCESS){
                return Status;
            }
            string NextPathAndFile = GetNextDirectoryName(PathAndFile);
            Status = Iso9660ParseFileSystemForFileInfo(
                LouKeFileSystem, 
                NextPathAndFile, 
                OutFile,
                &NextBlockSeg,
                NextOpenSeg
            );
            BlkDevApiCloseBlockSegment(NextOpenSeg);
            return Status;
        }
        if(!NextIndexOffset){
            if(ROUND_UP64(CurrentIndex, 2048) >= BufferSize){
                return STATUS_NO_SUCH_FILE;
            }
            CurrentIndex = ROUND_UP64(CurrentIndex, 2048);
        }else{
            CurrentIndex += NextIndexOffset;  
        }
    }

    return STATUS_NO_SUCH_FILE;
}

LOUSTATUS Iso9660FileSystemGetFileInfo(
    PLOUSINE_KERNEL_MOUNTED_FILESYSTEM  LouKeFileSystem, 
    LOUSTR                              PathAndFile, 
    PLOUSINE_KERNEL_FILE_INFORMATION    OutFile
){
    LOUSTATUS Status;
    SIZE BlockSize = BlkdevApiGetBlockSize(LouKeFileSystem->BlockDevice);
    BLOCK_SEGMENT BlockSeg = {
        .BlockNumber = LouKeFileSystem->BlockOffset,
        .BlockCount = 2048 / BlockSize,
    };
    PBLKDEV_OPENED_BLOCK_SEGMENT OpenSeg;
    Status = BlkDevApiOpenBlockSegment(LouKeFileSystem->BlockDevice, &BlockSeg, &OpenSeg);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    UINT32 Lba;
    UINT32 Count;
    Status = BlkDevApiReadBlockSegment(OpenSeg, &Lba, ROOT_DIRECTORY_LBA, sizeof(UINT32));
    if(Status != STATUS_SUCCESS){
        BlkDevApiCloseBlockSegment(OpenSeg);
        return Status;
    }
    Status = BlkDevApiReadBlockSegment(OpenSeg, &Count, ROOT_DIRECTORY_COUNT, sizeof(UINT32));
    BlkDevApiCloseBlockSegment(OpenSeg);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    BlockSeg.BlockNumber = Lba;
    BlockSeg.BlockCount = ROUND_UP64(Count, BlockSize) / BlockSize;
    Status = BlkDevApiOpenBlockSegment(LouKeFileSystem->BlockDevice, &BlockSeg, &OpenSeg);
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    //ROOT_DIRECTORY_START
    OutFile->BlockSize = BlockSize;
    Status = Iso9660ParseFileSystemForFileInfo(
        LouKeFileSystem,
        PathAndFile, 
        OutFile,
        &BlockSeg,
        OpenSeg
    );
    BlkDevApiCloseBlockSegment(OpenSeg);
    return Status;
}

LOUSTATUS Iso9660FileSystemRead(
    PLOUSINE_KERNEL_MOUNTED_FILESYSTEM  LouKeFileSystem, 
    LOUSTR                              PathAndFile, 
    SIZE                                BlockOffset, 
    SIZE                                BlockCount, 
    PVOID                               BlockData
){
    LOUSINE_KERNEL_FILE_INFORMATION FileInfo;
    BLOCK_SEGMENT BlockSeg;
    PBLKDEV_OPENED_BLOCK_SEGMENT OpenSeg;
    LOUSTATUS Status = Iso9660FileSystemGetFileInfo(
        LouKeFileSystem,
        PathAndFile,
        &FileInfo
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }  
    if(FileInfo.BlockCount < (BlockOffset + BlockCount)){
        return STATUS_INVALID_PARAMETER;
    }

    BlockSeg.BlockNumber = FileInfo.BlockNumber + BlockOffset;
    BlockSeg.BlockCount = BlockCount;
    Status = BlkDevApiOpenBlockSegment(LouKeFileSystem->BlockDevice, &BlockSeg, &OpenSeg);
        
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    Status = BlkDevApiReadBlockSegment(OpenSeg, BlockData, 0, FileInfo.BlockSize * BlockCount);
    BlkDevApiCloseBlockSegment(OpenSeg);
    return Status;
}

LOUSTATUS Iso9660FileSystemWrite(
    PLOUSINE_KERNEL_MOUNTED_FILESYSTEM  LouKeFileSystem, 
    LOUSTR                              PathAndFile, 
    SIZE                                BlockOffset, 
    SIZE                                BlockCount, 
    PVOID                               BlockData
){


    LouPrint("Iso9660FileSystemWrite()\n");
    while(1);
    return STATUS_SUCCESS;
}

LOUAPI
LOUSTATUS Iso9660DriverEntry(){
    LOUSTATUS Status;
    PLOUSINE_KERNEL_FILESYSTEM Iso9660FileSystem;

    Status = LouKeAllocateLousineKernelFilesystem(
        &Iso9660FileSystem
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    Iso9660FileSystem->FileSystemScan = Iso9660FileSystemScan;
    Iso9660FileSystem->FileSystemGetVid = Iso9660FileSystemGetVid;
    Iso9660FileSystem->FileSystemGetFileInfo = Iso9660FileSystemGetFileInfo;
    Iso9660FileSystem->FileSystemRead = Iso9660FileSystemRead;
    Iso9660FileSystem->FileSystemWrite = Iso9660FileSystemWrite;

    return LouKeRegisterFileSystem(Iso9660FileSystem);
}
