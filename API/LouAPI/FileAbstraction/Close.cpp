#include <LouDDK.h>
#include "file.h"

LOUAPI void LouKeCloseFile(FILE* KFileHandle){
    PLOU_FILE_OBJECT FileObject = (PLOU_FILE_OBJECT)KFileHandle;
    LouKeSwbDeInitializeStreamWindowBuffer(FileObject->FileSwb);
    LouKeFree(FileObject->PathAndFile);
    LouKeFree(FileObject);
}