#include <LouDDK.h>
#include "file.h"

LOUAPI LOUSTATUS LouKeReadRawFileData(LOUSTR PathAndFile, SIZE BlockOffset, SIZE BlockCount, PVOID BlockData);

static LOUSTATUS LouKeFileSwbFetchData(PVOID PrivateData, SIZE Offset, SIZE* Size, UINT8* Data){
    PLOU_FILE_OBJECT FileObject = (PLOU_FILE_OBJECT)PrivateData;
    SIZE tSize = *Size;
    tSize = MIN(FileObject->FileSize - Offset, tSize);
    *Size = tSize;

    if(!tSize){
        return STATUS_SUCCESS;
    }
    if(
        (ROUND_UP64(Offset, FileObject->BlockSize) != Offset) ||
        (ROUND_UP64(tSize, FileObject->BlockSize) != tSize)
    ){
        return STATUS_INVALID_PARAMETER;
    }

    Offset /= FileObject->BlockSize;
    tSize /= FileObject->BlockSize;

    return LouKeReadRawFileData(FileObject->PathAndFile, Offset, tSize, Data);
}

FILE* LouKeZwOpenFile(
    LOUSTR  FilePath,
    UINT64  OpenFlags
){
    UINT64 FileClass = 0;
    LOUSTR Extention = StrFingFirstFromEnd(FilePath, ".");
    if(!Extention){
        LouPrint("LouKeZwOpenFile():Warning Path Parameter Withought Extention\n");
    }else{
        FileClass = LouKeOpenFileGetFileClass(Extention);
    }

    LOUSINE_KERNEL_FILE_INFORMATION FileInfo;
    LOUSTATUS Status = LouKeGetFileInformation(FilePath, &FileInfo);
    if((Status != STATUS_SUCCESS) && (Status != STATUS_NO_SUCH_FILE)){
        return 0x00;    
    }

    PLOU_FILE_OBJECT FileObject = LouKeMallocType(LOU_FILE_OBJECT, KERNEL_GENERIC_MEMORY);
    if(!FileObject){
        LouPrint("LouKeZwOpenFile():ERROR: Unable To Allocate File Object\n");
        return 0x00;
    }

    FileObject->PathAndFile = LouKeMallocArray(CHAR, strlen(FilePath) + 1, KERNEL_GENERIC_MEMORY);
    if(!FileObject->PathAndFile){
        LouPrint("LouKeZwOpenFile():ERROR: Unable To Fork Path And File\n");
        LouKeFree(FileObject);
        return 0x00;
    }

    strcpy(FileObject->PathAndFile, FilePath);

    FileObject->FileSize = FileInfo.BlockCount * FileInfo.BlockSize;
    FileObject->BlockSize = FileInfo.BlockSize;
    FileObject->BlockCount = FileInfo.BlockCount;
    FileObject->FileClass = FileClass;
    FileObject->OpenFlags = OpenFlags;

    Status = LouKeSwbInitializeStreamWindowBuffer(
        &FileObject->FileSwb,
        LouKeFileSwbFetchData,
        FileObject
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("LouKeZwOpenFile():ERROR: Unable To Create Stream Window:%h\n", Status);
        LouKeFree(FileObject->PathAndFile);
        LouKeFree(FileObject);
        return 0x00;
    }
    return (FILE*)FileObject;
}

