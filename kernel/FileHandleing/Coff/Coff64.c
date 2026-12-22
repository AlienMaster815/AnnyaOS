#include "Coff.h"

static XARRAY   Coff64VmmTlsIds = {0};
static SIZE     Coff64VmmTlsSectionsLoaded = 0;

PVOID LouKeCreateTlsArray(
    UINT64   ProcessID,
    PVOID**  CallbackAddress
){
    UINT64* TlsData = LouKeAllocateVmmBuffer64Ex2(ProcessID, Coff64VmmTlsSectionsLoaded * sizeof(UINT64), GET_ALIGNMENT(UINT64), true, false, USER_GENERIC_MEMORY);
    PVOID* CallbackData = 0x00;
    if(CallbackAddress){
        CallbackData = LouKeAllocateVmmBuffer64Ex2(ProcessID, (Coff64VmmTlsSectionsLoaded + 1) * sizeof(PVOID*), GET_ALIGNMENT(PVOID*), true, false, USER_GENERIC_MEMORY);
        LouKeMemCpyVmSpace(ProcessID, CallbackData[0], &Coff64VmmTlsSectionsLoaded, sizeof(UINT64));
    }

    for(SIZE i = 0 ; i < Coff64VmmTlsSectionsLoaded; i++){
        UINT64 Data = 0x00;
        if(LouKeXaGet(&Coff64VmmTlsIds, i, &Data) == STATUS_SUCCESS){
            PCFI_TLS_DIRECTORY64 TlsDirectory = (PCFI_TLS_DIRECTORY64)Data;
            if(CallbackAddress){
                if(TlsDirectory->AddressOfCallbacks){
                    SIZE CallbackCount = 0;
                    PVOID* TmpCallback = (PVOID)TlsDirectory->AddressOfCallbacks;
                    while(TmpCallback[CallbackCount++]);
                    PVOID* NewTree = LouKeAllocateVmmBuffer64Ex2(ProcessID, (CallbackCount + 1) * sizeof(PVOID), GET_ALIGNMENT(PVOID), true, false, USER_GENERIC_MEMORY);
                    LouKeMemCpyVmSpace(ProcessID, &CallbackData[i + 1], &NewTree, sizeof(PVOID));
                    LouKeMemCpyVmSpace(ProcessID, &NewTree[0], &CallbackCount, sizeof(UINT64)); 
                    for(SIZE foo = 0 ; foo < CallbackCount; foo++){
                        LouKeMemCpyVmSpace(ProcessID, &NewTree[foo + 1], &TmpCallback[foo], sizeof(PVOID));
                    }
                }
            }
            SIZE RawDataSize = (SIZE)TlsDirectory->RawDataEndVA - (SIZE)TlsDirectory->RawDataStartVA;
            SIZE TotalSize = (RawDataSize) + TlsDirectory->SizeOfZeroFill;
            SIZE Alignment = CfiGetImageSectionAlignment(TlsDirectory->Characteristics);
            PVOID NewTlsObject = LouKeAllocateVmmBuffer64Ex2(ProcessID, TotalSize, Alignment, true, false, USER_GENERIC_MEMORY);
            LouKeMemCpyVmSpace(ProcessID, NewTlsObject, (PVOID)TlsDirectory->RawDataStartVA, RawDataSize);
            TlsData[i] = (UINT64)(UINTPTR)NewTlsObject;
        }else{
            Data = 0x00;
            LouKeMemCpyVmSpace(ProcessID, &TlsData[i], &Data, sizeof(UINT64));
        }
    }
    return (PVOID)TlsData;
}

PCFI_OBJECT LouKeLookupHandleToCfiObject(HANDLE LookupHandle, BOOL AOA64);
void LouKeVmmCommitPrivateSectionVAddress(PVOID VAddress, UINT64 Pml4);

static inline uint8_t FilePathCountBackToDirectory(string FilePath){
    uint16_t i = strlen(FilePath);
    //i know this looks weird this is not
    //my first implementation i couldent 
    //make it work otherwise
    while(*(char*)((uintptr_t)FilePath + i) != '/'){
        i--;
    }
    return i + 1;
}

bool 
LouKeLinkerCheckLibraryPresence(string SystemName);


LOUSTATUS Coff64CommitSection(
    HANDLE      Section,
    UINT64      Pml4
){
    if((!Section) || (!Pml4)){
        return STATUS_INVALID_PARAMETER;
    } 

    PCFI_OBJECT CfiObject = (PCFI_OBJECT)Section;
    PCOFF_IMAGE_HEADER PeImageHeader = CfiObject->ImageHeader; 
    UNUSED UINT64 LoadedAddress = (UINT64)CfiObject->LoadedAddress;
    size_t SectionCount = PeImageHeader->StandardHeader.NumberOfSections;

    for(size_t i = 0; i < SectionCount; i++){
        UNUSED UINT32 SectionCharacteristics = PeImageHeader->OptionalHeader.PE64.SectionTables[i].Characteristics;
        if(!CfiObject->KernelObject && !CfiObject->IgnoreVmManager){
            if(SectionCharacteristics & CFI_SCN_MEM_WRITE){
                LouKeVmmCommitPrivateSectionVAddress(
                    (PVOID)LoadedAddress + (UINT64)PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualAddress, 
                    Pml4
                );
            }
        }
    }    
    if(CfiObject->ModDependencies){
        UINT64* ModDependencies = CfiObject->ModDependencies;
        UINT64  ModCount = ModDependencies[0];
        for(size_t i = 0 ; i < ModCount; i++){
            Coff64CommitSection(LouKeLookupHandleToCfiObject((HANDLE)ModDependencies[i + 1], CfiObject->AOA64), Pml4);
        }

    }
    return STATUS_SUCCESS;
}

static bool LoadCoffLoadSupport(string Path, string System){
    HANDLE SectionHandle;
    string File = LouKeAddFileToPath(Path, System);
    FILE* NewCoff = LouKeZwOpenFile(File, FOPEN_READ);
    
    if(!NewCoff){
        return false;
    }

    LOUSTATUS Status = LouKeVmmCreateSectionEx(
        &SectionHandle,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        NewCoff,
        0x00,
        0x00
    );
    return (Status == STATUS_SUCCESS);
}

LOUSTATUS 
LouKeVmmCreateSharedSection(
    PVOID           PBase,
    PVOID           VBase,
    SIZE            Size,
    UINT64          FrameFlags
);

static const char DataSectionName[8] = {'.', 'd','a','t','a','\0','\0','\0'};

UNUSED void EnableCoffImageProtection(
    PCFI_OBJECT CfiObject
){
    //apply paging protections
    PCOFF_IMAGE_HEADER PeImageHeader = CfiObject->ImageHeader; 
    UNUSED UINT64 LoadedAddress = (UINT64)CfiObject->LoadedAddress;
    UNUSED UINT64 PhysicalLoadedAddress = (UINT64)CfiObject->PhysicalLoadedAddress;
        
    size_t SectionCount = PeImageHeader->StandardHeader.NumberOfSections;
    CfiObject->SectionMapping = LouKeMallocArray(UINT64, SectionCount, KERNEL_GENERIC_MEMORY);
    for(size_t i = 0; i < SectionCount; i++){

        UINT64 PageFlags = (CfiObject->KernelObject ? 0 : USER_PAGE);
        
        UINT32 SectionCharacteristics = PeImageHeader->OptionalHeader.PE64.SectionTables[i].Characteristics;
        SIZE VirtualSize = (UINT64)PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualSize;
        VirtualSize = ROUND_UP64(VirtualSize, PeImageHeader->OptionalHeader.PE64.SectionAlignment);
        
        if(!(SectionCharacteristics & CFI_SCN_MEM_NOT_PAGED)){
            PageFlags |= PRESENT_PAGE;
        }

        if(SectionCharacteristics & CFI_SCN_MEM_WRITE){
            PageFlags |= WRITEABLE_PAGE;
        }

        if(SectionCharacteristics & CFI_SCN_MEM_NOT_CACHED){
            PageFlags |= UNCACHEABLE_PAGE;
        }

        CfiObject->SectionMapping[i] = VirtualSize | PageFlags;

        if(!CfiObject->KernelObject && !CfiObject->IgnoreVmManager){
            if(!(SectionCharacteristics & CFI_SCN_MEM_WRITE)){
                LouKeVmmCreateSharedSection(
                    (PVOID)PhysicalLoadedAddress + (UINT64)PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualAddress, 
                    (PVOID)LoadedAddress + (UINT64)PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualAddress, 
                    VirtualSize, 
                    PageFlags
                );
            }
            else{
                BOOL Cow = false;
                BOOL Bss = PeImageHeader->OptionalHeader.PE64.SectionTables[i].SizeOfRawData ? false : true;
                if(memcmp(PeImageHeader->OptionalHeader.PE64.SectionTables[i].Name, DataSectionName, 8)){
                    Cow = true;
                }
                LouKeVmmCreatePrivateSection(
                    (PVOID)LoadedAddress + (UINT64)PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualAddress, 
                    (PVOID)PhysicalLoadedAddress + (UINT64)PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualAddress, 
                    VirtualSize, 
                    PeImageHeader->OptionalHeader.PE64.SectionAlignment,
                    PageFlags,
                    Cow,
                    Bss
                );
            }
        }else{
            LouKeMapContinuousMemoryBlock(
                PhysicalLoadedAddress + (UINT64)PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualAddress, 
                LoadedAddress + (UINT64)PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualAddress,
                VirtualSize,
                PageFlags
            );
        }
    }    

}

void UnpackCoffImage(
    PCFI_OBJECT CfiObject
){
    //do basic unbacking for the loader
    PCOFF_IMAGE_HEADER PeImageHeader = CfiObject->ImageHeader; 
    UNUSED UINT64 LoadedAddress = (UINT64)CfiObject->LoadedAddress;
    UNUSED UINT64 PhysicalLoadedAddress = (UINT64)CfiObject->PhysicalLoadedAddress;
    UINT64 RawData = (UINT64)CfiObject->CoffFile;
    
    memcpy((PVOID)LoadedAddress, (PVOID)RawData, PeImageHeader->OptionalHeader.PE64.SizeOfHeaders);

    size_t SectionCount = PeImageHeader->StandardHeader.NumberOfSections;
    
    for(size_t i = 0; i < SectionCount; i++){
        if(PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualAddress){
            memset(
                (PVOID)(LoadedAddress + (UINT64)PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualAddress),
                0,
                PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualSize
            );
            if(PeImageHeader->OptionalHeader.PE64.SectionTables[i].PointerToRawData){
                memcpy(
                    (PVOID)(LoadedAddress + (UINT64)PeImageHeader->OptionalHeader.PE64.SectionTables[i].VirtualAddress), 
                    (PVOID)(RawData + (UINT64)PeImageHeader->OptionalHeader.PE64.SectionTables[i].PointerToRawData), 
                    PeImageHeader->OptionalHeader.PE64.SectionTables[i].SizeOfRawData
                );
            }
        }
    }
    CfiObject->ImageHeader = (PCOFF_IMAGE_HEADER)((UINT64)LoadedAddress + ((UINT64)PeImageHeader - RawData));
}

LOUSTATUS ApplyCoffRelocations(
    PCFI_OBJECT CfiObject
){
    PCOFF_IMAGE_HEADER PeImageHeader = CfiObject->ImageHeader;
    UINT64 RelocAddress = PeImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_BASE_RELOCATION_TABLE].VirtualAddress;
    if(!RelocAddress){
        return STATUS_SUCCESS;
    }
    UINT64 PreferedBase = PeImageHeader->OptionalHeader.PE64.ImageBase;
    UINT64 NewBase = (UINT64)(UINT8*)CfiObject->LoadedAddress;
    UINT64 BaseDelta;
    BOOL AddressDrop = false;

    RelocAddress += NewBase;

    if(NewBase < PreferedBase){
        AddressDrop = true;
        BaseDelta = PreferedBase - NewBase;
    }else{
        BaseDelta = NewBase - PreferedBase;
    }

    size_t Offset = 0;
    size_t RelocSize = PeImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_BASE_RELOCATION_TABLE].Size;
    while(Offset < RelocSize){
        PCFI_BASE_RELOCATION_BLOCK TmpReloc = (PCFI_BASE_RELOCATION_BLOCK)(UINT8*)(RelocAddress + Offset);
        size_t EntryCount = ((TmpReloc->BlockSize - sizeof(UINT64)) / sizeof(UINT16)); 
        for(size_t i = 0 ; i < EntryCount; i++){            
            switch(TmpReloc->RelocationEntries[i].Type){
                case CFI_BASE_RELOCATION_TYPE_BASED_DIR64:{
                    UINT64* Target = (UINT64*)(UINT8*)(((UINT64)TmpReloc->PageRVA + (UINT64)TmpReloc->RelocationEntries[i].Offset) + NewBase);
                    if(AddressDrop){
                        *Target -= BaseDelta;
                    }else{
                        *Target += BaseDelta;
                    }
                    break;
                }
                default:
                    continue;
            }

        }
        Offset += TmpReloc->BlockSize;
    }   

    return STATUS_SUCCESS;
}

LOUSTATUS ConfigureConfigurationStructure(PCFI_OBJECT CfiObject){
    //CFI_DDOFFSET_LOAD_CONFIG_TABLE
    PCOFF_IMAGE_HEADER PeImageHeader = CfiObject->ImageHeader;
    PCOFF_IMAGE_DATA_DIRECTORY LoadConfigTable = &PeImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_LOAD_CONFIG_TABLE];

    if(!LoadConfigTable->VirtualAddress){
        LouPrint("WARNING:Coff Load Config Table Was Not Found\n");
        return STATUS_SUCCESS;
    }



    return STATUS_SUCCESS;
}

//continue from here on with coff 32

void StartupConfigureImportTable(KHANDLE KernelHandle){
    
    UINTPTR ModuleStart = (UINTPTR)KernelHandle;
    PCOFF_IMAGE_HEADER ImageHeader = (PCOFF_IMAGE_HEADER)CoffGetImageHeader(ModuleStart);

    if(!ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_IMPORT_TABLE].VirtualAddress){
        return;
    }
    PIMPORT_DIRECTORY_ENTRY ImportTable = (PIMPORT_DIRECTORY_ENTRY)(ModuleStart + (UINT64)ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_IMPORT_TABLE].VirtualAddress);
    SIZE j = 0;
    SIZE i = 0;
    uint64_t TableEntry;
    uint64_t TableOffset;
    string FunctionName;
    string SYSName = 0;

    while (ImportTable[j].ImportLookupRva) {
        i = 0;
        while ((TableEntry = *(uint64_t*)(uint8_t*)(uintptr_t)(ModuleStart + ImportTable[j].ImportLookupRva + i))){
            TableOffset = (i + ImportTable[j].ImportAddressTableRva + ModuleStart);
            FunctionName = (string)(TableEntry + ModuleStart + sizeof(uint16_t));
            SYSName = (string)(ModuleStart + ImportTable[j].NameRva);
            size_t koo = strlen(SYSName);
            for(size_t foo = 0 ; foo < koo; foo++){
                SYSName[foo] = toupper(SYSName[foo]);
            }
            //LouPrint("Function Requested:%s\n", FunctionName);

            uint64_t AddressOfPeFunction = LouKeLinkerGetAddress(SYSName, FunctionName);
            if (!AddressOfPeFunction){

                if(LouKeLinkerCheckLibraryPresence(SYSName)){
                    LouPrint("ERROR M:E is 0 :: %s:%s\n", SYSName, FunctionName);
                }else{

                    //TODO: Check Current Path

                    if(LoadCoffLoadSupport("C:/ANNYA/SYSTEM64", SYSName)){
                        if((AddressOfPeFunction = LouKeLinkerGetAddress(SYSName, FunctionName))){
                            goto _NULL_LINKER_ADDRESS_ERROR_RESOLVED_LABEL;
                        }
                    }
                    LouPrint("ERROR M:E is 0 :: %s:%s\n", SYSName, FunctionName);
                }
                while(1);
            }

            _NULL_LINKER_ADDRESS_ERROR_RESOLVED_LABEL:

            *(uint64_t*)TableOffset = AddressOfPeFunction;

            i += sizeof(uint64_t);
        }

        j++;
    }

}

void StartupConfigureExportTable(KHANDLE KernelHandle){

    UINTPTR ModuleStart = (UINTPTR)KernelHandle;
    PCOFF_IMAGE_HEADER ImageHeader = (PCOFF_IMAGE_HEADER)CoffGetImageHeader(ModuleStart);

    if(!ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_EXPORT_TABLE].VirtualAddress){
        return;
    }

    PCFI_EXPORT_DIRECTORY_TABLE ExportTable = (PCFI_EXPORT_DIRECTORY_TABLE)(ModuleStart + (UINT64)ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_EXPORT_TABLE].VirtualAddress);
    string FormalName = (string)(ModuleStart + ExportTable->NameRVA);
    size_t Koo = strlen(FormalName);
    for(size_t Foo = 0 ; Foo < Koo; Foo++){
        FormalName[Foo] = toupper(FormalName[Foo]);
    }
    
    uint64_t* FunctionPointers = LouKeMallocArray(uint64_t, ExportTable->NumberOfNamePointers, KERNEL_GENERIC_MEMORY);
    string* FunctionNames = LouKeMallocArray(string, ExportTable->NumberOfNamePointers, KERNEL_GENERIC_MEMORY);

    uint16_t* OTR = (uint16_t*)(ModuleStart + ExportTable->OrdinalTableRVA);
    uint32_t* NPR = (uint32_t*)(ModuleStart + ExportTable->NamePointerTableRVA);
    uint32_t* ATR = (uint32_t*)(ModuleStart + ExportTable->ExportAddressTableRVA);

    for (uint32_t i = 0; i < ExportTable->NumberOfNamePointers; i++) {

        uint16_t OTRIndex = OTR[i];

        FunctionNames[i] = (string)(ModuleStart + (uint64_t)(uint32_t)NPR[i]);
        FunctionPointers[i] = ModuleStart + (uint64_t)(uint32_t)ATR[OTRIndex];
        
        //LouPrint("Function Name:%s\n", FunctionNames[i]);
        //LouPrint("Function Pointer:%h\n", FunctionPointers[i]);
    }

    LouKeInitializeLibraryLookup(
        FormalName,
        ExportTable->NumberOfNamePointers,
        FunctionNames,
        FunctionPointers,
        true
    );
}

LOUSTATUS ConfigureExportTables(
    PCFI_OBJECT CfiObject
){

    if(!CfiObject->ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_EXPORT_TABLE].VirtualAddress){
        return STATUS_SUCCESS;
    }

    UINTPTR ImageBase = (UINTPTR)CfiObject->LoadedAddress;
    PCFI_EXPORT_DIRECTORY_TABLE ExportTable = (PCFI_EXPORT_DIRECTORY_TABLE)((UINTPTR)CfiObject->LoadedAddress + (UINTPTR)CfiObject->ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_EXPORT_TABLE].VirtualAddress);
    CfiObject->FormalName = (string)(ImageBase + ExportTable->NameRVA);
    size_t Koo = strlen(CfiObject->FormalName);
    for(size_t Foo = 0 ; Foo < Koo; Foo++){
        CfiObject->FormalName[Foo] = toupper(CfiObject->FormalName[Foo]);
    }

    uint64_t* FunctionPointers = LouKeMallocArray(uint64_t, ExportTable->NumberOfNamePointers, KERNEL_GENERIC_MEMORY);
    string* FunctionNames = LouKeMallocArray(string, ExportTable->NumberOfNamePointers, KERNEL_GENERIC_MEMORY);


    uint16_t* OTR = (uint16_t*)(ImageBase + ExportTable->OrdinalTableRVA);
    uint32_t* NPR = (uint32_t*)(ImageBase + ExportTable->NamePointerTableRVA);
    uint32_t* ATR = (uint32_t*)(ImageBase + ExportTable->ExportAddressTableRVA);

    for (uint32_t i = 0; i < ExportTable->NumberOfNamePointers; i++) {

        uint16_t OTRIndex = OTR[i];

        FunctionNames[i] = (string)(ImageBase + (uint64_t)(uint32_t)NPR[i]);
        FunctionPointers[i] = ImageBase + (uint64_t)(uint32_t)ATR[OTRIndex];
        
        //LouPrint("Function Name:%s\n", FunctionNames[i]);
        //LouPrint("Function Pointer:%h\n", FunctionPointers[i]);
    }
    
    LouKeInitializeLibraryLookup(
        CfiObject->FormalName,
        ExportTable->NumberOfNamePointers,
        FunctionNames,
        FunctionPointers,
        CfiObject->AOA64 ? 0 : 1
    );

    return STATUS_SUCCESS;
}


LOUSTATUS ConfigureImportTables(
    PCFI_OBJECT CfiObject,
    UINT64**    OutDependencies
){
    if(!CfiObject->ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_IMPORT_TABLE].VirtualAddress){
        return STATUS_SUCCESS;
    }

    //TODO: redo the error Handleing of this file
    uint64_t ModuleStart = (uint64_t)CfiObject->LoadedAddress;
    PIMPORT_DIRECTORY_ENTRY ImportTable = (PIMPORT_DIRECTORY_ENTRY)((UINTPTR)CfiObject->LoadedAddress + (UINTPTR)CfiObject->ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_IMPORT_TABLE].VirtualAddress);
    //string FilePath;

    uint64_t i = 0;
    uint64_t j = 0;
    uint64_t TotalImportModules = 0;
    uint64_t TableEntry;
    uint64_t TableOffset;
    string FunctionName;
    string SYSName = 0;
    HANDLE TmpHandle = 0;
    //size_t DirectoryLength;
    //string Directory;

    while (ImportTable[TotalImportModules].ImportLookupRva){
        TotalImportModules++;
    }

    UINT64* Mods = LouKeMallocArray(UINT64, TotalImportModules + 1, KERNEL_GENERIC_MEMORY);
    Mods[0] = TotalImportModules;
    *OutDependencies = &Mods[0]; 

    while (ImportTable[j].ImportLookupRva) {
        i = 0;
        while ((TableEntry = *(uint64_t*)(uint8_t*)(uintptr_t)(ModuleStart + ImportTable[j].ImportLookupRva + i))){
            TableOffset = (i + ImportTable[j].ImportAddressTableRva + ModuleStart);
            FunctionName = (string)(TableEntry + ModuleStart + sizeof(uint16_t));
            SYSName = (string)(ModuleStart + ImportTable[j].NameRva);
            size_t koo = strlen(SYSName);
            for(size_t foo = 0 ; foo < koo; foo++){
                SYSName[foo] = toupper(SYSName[foo]);
            }
            //LouPrint("Function Requested:%s\n", FunctionName);

            uint64_t AddressOfPeFunction = LouKeLinkerGetAddress(SYSName, FunctionName);
            if (!AddressOfPeFunction){

                if(LouKeLinkerCheckLibraryPresence(SYSName)){
                    LouPrint("ERROR M:E is 0 :: %s:%s\n", SYSName, FunctionName);
                }else{

                    //TODO: Check Current Path

                    if(LoadCoffLoadSupport("C:/ANNYA/SYSTEM64", SYSName)){
                        if((AddressOfPeFunction = LouKeLinkerGetAddress(SYSName, FunctionName))){
                            goto _NULL_LINKER_ADDRESS_ERROR_RESOLVED_LABEL;
                        }
                    }
                    LouPrint("ERROR M:E is 0 :: %s:%s\n", SYSName, FunctionName);
                }
                while(1);
                return STATUS_UNSUCCESSFUL;
            }

            _NULL_LINKER_ADDRESS_ERROR_RESOLVED_LABEL:

            *(uint64_t*)TableOffset = AddressOfPeFunction;

            i += sizeof(uint64_t);
        }
        j++;
        if((TmpHandle = LouKeLinkerGetModuleLookupHandle(SYSName))){
            Mods[j] = (UINT64)TmpHandle;
        }
    }
    return STATUS_SUCCESS;
}

void LouKeLibTraceInitializeLibrarary(
    UINT64      LibraryBase,
    UINT64      LibrarySize,
    PCHAR       ModID
);

LOUSTATUS LouKeLoadCoffImage64(
    PCFI_OBJECT CfiObject
){
    LOUSTATUS Status;
    CfiObject->CoffCommitSection = Coff64CommitSection;

    PCOFF_IMAGE_HEADER Pe64ImageHeader = CfiObject->ImageHeader; 

    CfiObject->LoadedAddress = (PVOID)Pe64ImageHeader->OptionalHeader.PE64.ImageBase;
    
    UINT64 ISize = Pe64ImageHeader->OptionalHeader.PE64.SizeOfImage;
    ISize = ROUND_UP64(ISize, KILOBYTE_PAGE);

    CfiObject->LoadedSize = ISize;

    if(CfiObject->KernelObject){
        if(!(Pe64ImageHeader->OptionalHeader.PE64.DllCharacteristics & CFI_DLLCHARACTERISTICS_DYNAMIC_BASE)){
            LouPrint("Error Loading Coff Image: Image Cannot Be Relocated\n");
            while(1);
            return STATUS_UNSUCCESSFUL;
        }
        CfiObject->LoadedAddress = LouVMallocEx(        
            ISize, 
            Pe64ImageHeader->OptionalHeader.PE64.SectionAlignment
        );
        CfiObject->PhysicalLoadedAddress = LouAllocatePhysical64UpEx(ISize, Pe64ImageHeader->OptionalHeader.PE64.SectionAlignment);
        LouKeMapContinuousMemoryBlock((UINT64)CfiObject->PhysicalLoadedAddress, (UINT64)CfiObject->LoadedAddress, ISize, KERNEL_GENERIC_MEMORY);
    }else{
        CfiObject->LoadedAddress = LouKeAllocateVmmSharedBuffer64(
            ISize,
            Pe64ImageHeader->OptionalHeader.PE64.SectionAlignment,
            true,
            KERNEL_GENERIC_MEMORY
        );
        UINT64 NewPhyAddress;
        Status = RequestPhysicalAddress((UINT64)CfiObject->LoadedAddress, &NewPhyAddress);
        if(Status != STATUS_SUCCESS){
            return STATUS_UNSUCCESSFUL;
        }
        CfiObject->PhysicalLoadedAddress = (PVOID)NewPhyAddress;
    }


    UnpackCoffImage(CfiObject);

    //image header location changed
    Pe64ImageHeader = CfiObject->ImageHeader;

    if(
        (memcmp((PVOID)(UINT8*)&Pe64ImageHeader->StandardHeader.PeSignature, (PVOID)(UINT8*)COFF_PE_SIGNATURE, sizeof(UINT32))) &&
        (memcmp((PVOID)(UINT8*)&Pe64ImageHeader->StandardHeader.PeSignature, (PVOID)(UINT8*)CFI_HEADER_LOUCOFF_SIGNATURE, sizeof(UINT32)))
    ){
        LouPrint("Error Loading Coff Image: File Could Not Fork\n");
        return STATUS_UNSUCCESSFUL;
    }


    if((UINT64)CfiObject->LoadedAddress != (UINT64)Pe64ImageHeader->OptionalHeader.PE64.ImageBase){
        
        LouPrint("Applying New Relocations\n");
    
        Status = ApplyCoffRelocations(CfiObject);

        if(Status != STATUS_SUCCESS){
            LouPrint("Error Loading Coff Image: Image Relocations Could Not Be Applied\n");
        }

        LouPrint("Finished Applying Relocations\n");
    }

    Status = ConfigureConfigurationStructure(CfiObject);
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    Status = ConfigureExportTables(CfiObject);
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    LouKeLibTraceInitializeLibrarary(
        (UINT64)CfiObject->LoadedAddress,
        ISize,
        CfiObject->FormalName
    );


    UINT64* ModDependencies = 0;
    Status = ConfigureImportTables(CfiObject, &ModDependencies);
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    CfiObject->ModDependencies = ModDependencies;

    if(CfiObject->ImageHeader->OptionalHeader.PE64.AddressOfEntryPoint){
        CfiObject->Entry = (PVOID)((UINT64)CfiObject->ImageHeader->OptionalHeader.PE64.AddressOfEntryPoint + (UINT64)CfiObject->LoadedAddress);
    }

    CfiObject->StackReserve = Pe64ImageHeader->OptionalHeader.PE64.SizeOfStackReserve;
    CfiObject->StackCommit = Pe64ImageHeader->OptionalHeader.PE64.SizeOfStackCommit;
    CfiObject->HeapReserve = Pe64ImageHeader->OptionalHeader.PE64.SizeOfHeapReserve;
    CfiObject->HeapCommit = Pe64ImageHeader->OptionalHeader.PE64.SizeOfHeapCommit;
    CfiObject->IgnoreSeh = (Pe64ImageHeader->OptionalHeader.PE64.DllCharacteristics & (CFI_DLLCHARACTERISTICS_NO_SEH)) ? true : false;

    if(Pe64ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_TLS_TABLE].VirtualAddress){
        if(CfiObject->KernelObject){
            LouPrint("ERROR:Kernel Object Cannot Have TLS Data\n");
            while(1);
        }
        PCFI_TLS_DIRECTORY64 TlsDirectory = (PCFI_TLS_DIRECTORY64)((UINTPTR)CfiObject->LoadedAddress + (UINTPTR)Pe64ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_TLS_TABLE].VirtualAddress);
        TlsDirectory->AddressOfIndex = 0x00;
        LouKeXaAllocateUint64(&Coff64VmmTlsIds, &TlsDirectory->AddressOfIndex, TlsDirectory, UINT64_MAX, KERNEL_GENERIC_MEMORY);
        Coff64VmmTlsSectionsLoaded++;
        CfiObject->TlsDirectory = TlsDirectory;
    }

    if((!CfiObject->IgnoreSeh) && (Pe64ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_EXCEPTION_TABLE].VirtualAddress) && (Pe64ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_EXCEPTION_TABLE].Size)){
        PX64_PLATFORM_FUNCTION_TABLE SehTable = (PX64_PLATFORM_FUNCTION_TABLE)((UINTPTR)Pe64ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_EXCEPTION_TABLE].VirtualAddress + (UINTPTR)CfiObject->LoadedAddress);
        SIZE SehItemCount = Pe64ImageHeader->OptionalHeader.PE64.DataDirectories[CFI_DDOFFSET_EXCEPTION_TABLE].Size / sizeof(X64_PLATFORM_FUNCTION_TABLE);
        
        CfiObject->ExceptionData.ExceptionTableType = X86_64_EXCEPTION_TABLE;
        CfiObject->ExceptionData.ExceptionTable = (PVOID)SehTable;
        CfiObject->ExceptionData.ExceptionTableSize = SehItemCount;


        LouPrint("SEH Data:%h :: Seh Item Count:%d\n", SehTable, SehItemCount);
    }


    EnableCoffImageProtection(CfiObject);
        
    if(CfiObject->FormalName){
        LouPrint("%s Loaded At Address:%h\n", CfiObject->FormalName, CfiObject->LoadedAddress);
    }else{
        //TODO:
        LouPrint("TODO:LouKeLoadCoffImage64():GetPathName\n");
    }


    return STATUS_SUCCESS;
}

