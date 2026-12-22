#ifndef _FILE_ABSTRACTION_INTERNAL_H
#define _FILE_ABSTRACTION_INTERNAL_H


typedef struct _LOU_FILE_OBJECT{
    UINT64                  FileClass;
    UINT64                  OpenFlags;
    mutex_t                 FileLock;
    SIZE                    FileSize;
    SIZE                    BlockSize;
    SIZE                    BlockCount;
    string                  PathAndFile;
    PSTREAM_WINDOW_BUFFER   FileSwb;
}LOU_FILE_OBJECT, * PLOU_FILE_OBJECT;

UINT64 LouKeOpenFileGetFileClass(LOUSTR Extention);
LOUAPI LOUSTATUS LouKeGetFileInformation(LOUSTR PathAndFile, PLOUSINE_KERNEL_FILE_INFORMATION FileInformation);

#endif