//Copyright GPL-2 Tyler Grenier (2024 - 2026)
#include <LouDDK.h>
#include "file.h"


LOUAPI
SIZE 
LouKeZwGetFileSize(
    FILE* File
){
    return ((PLOU_FILE_OBJECT)File)->FileSize;
}

LOUAPI
UINT64 
LouKeZwGetFileClass(
    FILE* File
){
    return ((PLOU_FILE_OBJECT)File)->FileClass;
}

LOUAPI
LOUSTATUS
LouKeZwReadFileBuffer(
    FILE*   File,
    SIZE    Index,
    SIZE    Length,
    PVOID   Out
){
    if((!File) || (!Length) || (!Out)){
        return STATUS_INVALID_PARAMETER;
    }
    PLOU_FILE_OBJECT FileObject = (PLOU_FILE_OBJECT)File;
    UNUSED LOUSTATUS Status;

    MutexLock(&FileObject->FileLock);

    Status = LouKeSwbSetStreamIndexor(FileObject->FileSwb, Index);
    if(Status != STATUS_SUCCESS){
        MutexUnlock(&FileObject->FileLock);
        return Status;
    }
        
    Status = LouKeSwbReadStream(FileObject->FileSwb, Length, Out);
    if(Status != STATUS_SUCCESS){
        MutexUnlock(&FileObject->FileLock);
        return Status;
    }

    MutexUnlock(&FileObject->FileLock);

    return STATUS_SUCCESS;
}
