#include "UsbCore.h"

//Vendor/Device/BaseClass/SubClass/Protocol/InterfaceNumber
static LPWSTR GenericDeviceString = L"0xFFFF\\0xFFFF\\0xFF\\0xFF\\0xFF\\0xFF";

static void SantiyPrintLString(LPWSTR Lstring){
    SIZE StrSize = wcslen(Lstring);
    for(SIZE i = 0 ; i < StrSize; i++){
        LouPrint("%c", (CHAR)(Lstring[i] & 0xFF));
    }
    LouPrint("\n");
}

LOUSTATUS UsbCoreGetDeviceTableMember(
    PUSB_DEVICE_OBJECT                  DeviceObject,
    PUSB_DEVICE_INTERFACE_DESCRIPTOR    Interface,
    PLOUSINE_USB_DEVICE_TABLE           DeviceTable,
    PLOUSINE_USB_DEVICE_TABLE*          OutTableMember
){
    if((!DeviceTable) || (!DeviceObject) || (!OutTableMember)){
        return STATUS_INVALID_PARAMETER;
    }
    SIZE i = 0;
    while((DeviceTable[i].SimpleEntry) || (DeviceTable[i].SimpleWithClass) || (DeviceTable[i].GenericEntry)){
        if(DeviceTable[i].SimpleEntry){
            if(
                ((DeviceTable[i].VendorID == DeviceObject->VendorID) || (DeviceTable[i].VendorID == 0xFF)) &&
                ((DeviceTable[i].DeviceID == DeviceObject->DeviceID) || (DeviceTable[i].DeviceID == 0xFF))
            ){
                *OutTableMember = &DeviceTable[i];
                return STATUS_SUCCESS;
            }
        }else if(DeviceTable[i].SimpleWithClass){
            if(
                (Interface) && 
                ((DeviceTable[i].VendorID == DeviceObject->VendorID) || (DeviceTable[i].VendorID == 0xFF)) &&
                ((DeviceTable[i].DeviceID == DeviceObject->DeviceID) || (DeviceTable[i].DeviceID == 0xFF)) &&
                ((DeviceTable[i].BaseClass == Interface->BaseClass) || (DeviceTable[i].BaseClass == 0xFF)) &&
                ((DeviceTable[i].SubClass == Interface->SubClass) || (DeviceTable[i].SubClass == 0xFF)) &&
                ((DeviceTable[i].Protocol == Interface->Protocol) || (DeviceTable[i].Protocol == 0xFF)) &&
                ((DeviceTable[i].InterfaceNumber == Interface->InterfaceNumber) || (DeviceTable[i].InterfaceNumber == 0xFF))
            ){
                *OutTableMember = &DeviceTable[i];
                return STATUS_SUCCESS;
            }
        }else if(DeviceTable[i].GenericEntry){
            if(
                (Interface) && 
                ((DeviceTable[i].BaseClass == Interface->BaseClass) || (DeviceTable[i].BaseClass == 0xFF)) &&
                ((DeviceTable[i].SubClass == Interface->SubClass) || (DeviceTable[i].SubClass == 0xFF)) &&
                ((DeviceTable[i].Protocol == Interface->Protocol) || (DeviceTable[i].Protocol == 0xFF)) &&
                ((DeviceTable[i].InterfaceNumber == Interface->InterfaceNumber) || (DeviceTable[i].InterfaceNumber == 0xFF))
            ){
                *OutTableMember = &DeviceTable[i];
                return STATUS_SUCCESS;
            }
        }
        i++;
    }
    return STATUS_NO_SUCH_DEVICE;
}




HANDLE UsbCoreWalkDeviceTree(
    HANDLE  LastResult,
    LPWSTR  DevSpecific,
    LPWSTR  DevGenric
){
    LPWSTR  NextSpecificBackSlash = wcschr(DevSpecific, L'\\');
    LPWSTR  NextGenericBackSlash = wcschr(DevGenric, L'\\');
    LPWSTR  NextSpecific;  
    LPWSTR  NextGeneric;  
    NextSpecific = (LPWSTR)(UINT8*)NextSpecificBackSlash;
    NextGeneric = (LPWSTR)(UINT8*)NextGenericBackSlash;
    if(!NextSpecific){
        NextSpecific = (LPWSTR)(UINT8*)((UINT64)(UINT8*)DevSpecific + (wcslen(DevSpecific) * sizeof(WCHAR)));
    }
    if(!NextGeneric){
        NextGeneric = (LPWSTR)(UINT8*)((UINT64)(UINT8*)DevGenric + (wcslen(DevGenric) * sizeof(WCHAR)));
    }
    SIZE    i = 0;
    WCHAR   TmpStr[7] = {0};
    while(&DevSpecific[i] < NextSpecific){
        TmpStr[i] = DevSpecific[i];
        i++;
    }
    HANDLE  Result2;
    HANDLE  Result1 = LouKeOpenRegistryHandle(
        TmpStr,
        LastResult
    );
    if((!NextSpecificBackSlash) && (Result1)){
        return Result1;
    }else if(Result1){
        Result2 = UsbCoreWalkDeviceTree(
            Result1,
            NextSpecificBackSlash + 1,   
            NextGenericBackSlash + 1   
        );
        if(Result2){
            LouKeCloseRegistryHandle(Result1);
            return Result2;
        }
        LouKeCloseRegistryHandle(Result1);
    }
    i = 0;
    memset(TmpStr, 0, 7 * sizeof(WCHAR));
    while(&DevGenric[i] < NextGeneric){
        TmpStr[i] = DevGenric[i];
        i++;
    }
    Result1 = LouKeOpenRegistryHandle(
        TmpStr,
        LastResult
    );
    if(!Result1){
        return Result1;
    }
    if(!NextGenericBackSlash){
        return Result1;
    }
    Result2 = UsbCoreWalkDeviceTree(
        Result1, 
        NextSpecificBackSlash + 1,   
        NextGenericBackSlash + 1   
    );
    LouKeCloseRegistryHandle(Result1);
    return Result2;
}

LOUSTATUS UsbCoreInitializeDeviceRegistryString(
    UINT16  VendorID,
    UINT16  DeviceID,
    UINT8   BaseClass,
    UINT8   SubClass,
    UINT8   Protocol,
    UINT8   InterfaceNumber,  
    LPWSTR  OutString
){
    if((!OutString) || (wcslen(OutString))){
        return STATUS_INVALID_PARAMETER;
    }

    WCHAR TmpString[7];
    _ui64tow(VendorID, TmpString, 0x10);
    _wcsupr(TmpString);
    wcscat(OutString, L"0x");
    wcscat(OutString, TmpString);
    wcscat(OutString, L"\\");

    _ui64tow(DeviceID, TmpString, 0x10);
    _wcsupr(TmpString);
    wcscat(OutString, L"0x");
    wcscat(OutString, TmpString);
    wcscat(OutString, L"\\");

    _ui64tow(BaseClass, TmpString, 0x10);
    _wcsupr(TmpString);
    wcscat(OutString, L"0x");
    wcscat(OutString, TmpString);
    wcscat(OutString, L"\\");

    _ui64tow(SubClass, TmpString, 0x10);
    _wcsupr(TmpString);
    wcscat(OutString, L"0x");
    wcscat(OutString, TmpString);
    wcscat(OutString, L"\\");

    _ui64tow(Protocol, TmpString, 0x10);
    _wcsupr(TmpString);
    wcscat(OutString, L"0x");
    wcscat(OutString, TmpString);
    wcscat(OutString, L"\\");

    _ui64tow(InterfaceNumber, TmpString, 0x10);
    _wcsupr(TmpString);
    wcscat(OutString, L"0x");
    wcscat(OutString, TmpString);

    return STATUS_SUCCESS;
}

void UsbCorePutDeviceRegistryHandle(
    HANDLE  Key
){
    LouKeCloseRegistryHandle(Key);
}

HANDLE UsbCoreGetDeviceRegistryHandle(
    LPWSTR DeviceRegistryEntry
){
    HANDLE Result;
    HANDLE UsbRoot;
    
    UsbRoot = LouKeOpenRegistryHandle(L"KERNEL_DEFAULT_CONFIG\\Drivers\\USB", 0x00);
    if(!UsbRoot){
        return 0x00;
    }
    Result = UsbCoreWalkDeviceTree(
        UsbRoot,
        DeviceRegistryEntry,
        GenericDeviceString
    );
    LouKeCloseRegistryHandle(UsbRoot);
    return Result;
}


static LOUSTATUS UsbCoreGetConfigurationBlockItem(
    PVOID                           ConfigDesc,
    SIZE                            ConfigSize,
    PUSB_DEVICE_DESCRIPTOR_HEADER*  ItemOut,
    UINT8                           ItemType,
    SIZE                            ItemIndex
){
    UINT64                          ConfigCurrent = (UINT64)(UINT8*)ConfigDesc;
    UINT64                          ConfigEnd = ConfigCurrent + ConfigSize;
    PUSB_DEVICE_DESCRIPTOR_HEADER   TmpHeader;
    SIZE                            tMiscIndex = 0;
    while(ConfigCurrent < ConfigEnd){
        TmpHeader = (PUSB_DEVICE_DESCRIPTOR_HEADER)(UINT8*)ConfigCurrent;
        if(((ConfigCurrent + TmpHeader->Length) > ConfigEnd) || (!TmpHeader->Length)){
            return STATUS_IO_DEVICE_ERROR;
        }
        if((ItemOut) && (ItemType == TmpHeader->DescriptorType)){
            if(tMiscIndex != ItemIndex){
                tMiscIndex++;
            }else{
                *ItemOut = TmpHeader;
                return STATUS_SUCCESS; 
            }
        }
        ConfigCurrent = ConfigCurrent + TmpHeader->Length;
    }
    return STATUS_NO_SUCH_FILE;
}


static SIZE DecodeEndpoint0MaxPacketSize(UINT8* Desc8Bytes){
    UINT16 BcdUsb = (UINT16)Desc8Bytes[2] | ((UINT16)Desc8Bytes[3] << 8);
    UINT8 RawMaxPacketSize0 = Desc8Bytes[7];
    if(BcdUsb >= 0x0300){
        if(RawMaxPacketSize0 > 16){
            return 512;
        }
        return ToThePowerOf2(RawMaxPacketSize0);
    }
    return (SIZE)RawMaxPacketSize0;
}



PUSB_DEVICE_OBJECT UsbCoreGetDeviceFromEndpoint(PUSB_ENDPOINT_OBJECT EndpointObject){
    return EndpointObject->PipeObject->UsbDevice;
}

LOUSTATUS 
UsbCoreCreateDefaultUsbDeviceObject(
    PUSB_HCD_OBJECT HostObject
){
    HostObject->DefaultDevice.Hcd = HostObject;
    HostObject->DefaultDevice.DeviceAddress = 0;
    return UsbCoreCreateDefaultControlPipe(&HostObject->DefaultDevice);
}

LOUSTATUS UsbCoreInitializeConfiguration(
    PUSB_DEVICE_OBJECT  DeviceObject,
    SIZE                ConfigurationID
){
    LouPrint("UsbCoreInitializeConfiguration()\n");
    PSRCU_OBJECT    NewPrivateData;
    SIZE            PowerAllocResult;
    PVOID           ConfigDesc;
    SIZE            ConfigSize;
    LOUSTATUS       Status;

    Status = UsbCoreGetDeviceConfigurationDescriptor(
        DeviceObject,
        &ConfigDesc,
        &ConfigSize,
        ConfigurationID
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreInitializeConfiguration():Unable To Get Configuration Descriptor\n");
        return Status;
    }

    PUSB_DEVICE_DESCRIPTOR_HEADER TmpHeader;

    Status = UsbCoreGetConfigurationBlockItem(
        ConfigDesc,
        ConfigSize,
        &TmpHeader, 
        USB_CONFIGURATION_TYPE_CONFIG,
        0
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreInitializeConfiguration():Unable To Get Configuration Descriptor Item\n");
        UsbCorePutDeviceConfigurationDescriptor(ConfigDesc);
        return Status;
    }
    PUSB_CONFIGURATION_DESCRIPTOR Config = CONTAINER_OF(TmpHeader, USB_CONFIGURATION_DESCRIPTOR, Header);
    DeviceObject->InterfaceCount = Config->NumInterfaces;
    if(!DeviceObject->InterfaceCount){
        LouPrint("UsbCoreInitializeConfiguration():No Interfaces Available\n");
        UsbCorePutDeviceConfigurationDescriptor(ConfigDesc);
        return STATUS_UNSUCCESSFUL;
    }
    DeviceObject->Interfaces = LouKeMallocArray(USB_DEVICE_INTERFACE_DESCRIPTOR, DeviceObject->InterfaceCount, KERNEL_GENERIC_MEMORY);
    if(!DeviceObject->Interfaces){
        LouPrint("UsbCoreInitializeConfiguration():Unable To Allocate Data For Interface Descriptors\n");
        UsbCorePutDeviceConfigurationDescriptor(ConfigDesc);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    
    PUSB_INTERFACE_CONFIGURATION_DESCRIPTOR TmpInterface;
    for(SIZE i = 0; i < DeviceObject->InterfaceCount; i++){
        Status = UsbCoreGetConfigurationBlockItem(
            ConfigDesc,
            ConfigSize,
            &TmpHeader,
            USB_CONFIGURATION_TYPE_INTERFACE,
            i
        );
        if(Status != STATUS_SUCCESS){
            break;
        }
        TmpInterface = CONTAINER_OF(TmpHeader, USB_INTERFACE_CONFIGURATION_DESCRIPTOR, Header);
        DeviceObject->Interfaces[i].InterfaceNumber = TmpInterface->InterfaceNumber;
        DeviceObject->Interfaces[i].AlternateSetting = TmpInterface->AlternateSetting;
        DeviceObject->Interfaces[i].EndpointCount = TmpInterface->NumEndpoint;
        DeviceObject->Interfaces[i].BaseClass = TmpInterface->InterfaceClass;
        DeviceObject->Interfaces[i].SubClass = TmpInterface->InterfaceSubClass;
        DeviceObject->Interfaces[i].Protocol = TmpInterface->InterfaceProtocol;
        DeviceObject->Interfaces[i].InterfaceIndex = TmpInterface->InterfaceIndex;
        
        if(DeviceObject->Interfaces[i].AlternateSetting){
            continue;
        }
        
        WCHAR TmpString[35] = {0};

        UsbCoreInitializeDeviceRegistryString(
            DeviceObject->VendorID, 
            DeviceObject->DeviceID, 
            DeviceObject->Interfaces[i].BaseClass, 
            DeviceObject->Interfaces[i].SubClass, 
            DeviceObject->Interfaces[i].Protocol, 
            DeviceObject->Interfaces[i].InterfaceNumber, 
            TmpString
        );
        
        HANDLE TmpKey2;
        HANDLE TmpKey1 = UsbCoreGetDeviceRegistryHandle(
            TmpString
        );
        if(!TmpKey1){
            continue;
        }
        TmpKey2 = TmpKey1;
        TmpKey1 = LouKeOpenRegistryHandle(L"DriverKey", TmpKey1);
        UsbCorePutDeviceRegistryHandle(TmpKey2);
        if(!TmpKey1){
            continue;
        }
        SIZE TmpKeySize = LouKeGetRegistryKeySize(TmpKey1);
        DeviceObject->Interfaces[i].DeviceRegistryEntry = LouKeMallocArray(WCHAR, TmpKeySize + 1, KERNEL_GENERIC_MEMORY);
        if(!DeviceObject->Interfaces[i].DeviceRegistryEntry){
            LouKeCloseRegistryHandle(TmpKey1);
            for(SIZE j = 0; j < i; j++){
                if(DeviceObject->Interfaces[j].DeviceRegistryEntry){
                    LouKeFree(DeviceObject->Interfaces[j].DeviceRegistryEntry);
                }
                if(DeviceObject->Interfaces[j].DevManagerRegHandle){
                    LouKeCloseRegistryHandle(DeviceObject->Interfaces[j].DevManagerRegHandle);
                }
            }
            Status = STATUS_INSUFFICIENT_RESOURCES;
            break;
        }
        LouKeReadRegistryWcsValue(TmpKey1, DeviceObject->Interfaces[i].DeviceRegistryEntry);
        LouKeCloseRegistryHandle(TmpKey1);

        DeviceObject->Interfaces[i].DevManagerRegHandle = LouKeOpenRegistryHandle(DeviceObject->Interfaces[i].DeviceRegistryEntry, 0x00);
        if(!DeviceObject->Interfaces[i].DevManagerRegHandle){
            LouKeFree(DeviceObject->Interfaces[i].DeviceRegistryEntry);
        }        
    }
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreInitializeConfiguration():Unable To Gather Interface Descriptors\n");
        LouKeFree(DeviceObject->Interfaces); 
        UsbCorePutDeviceConfigurationDescriptor(ConfigDesc);
        return STATUS_UNSUCCESSFUL;
    }

    PowerAllocResult = UsbCoreAllocatePower(DeviceObject, Config->MaxPower);
    if(PowerAllocResult){
        LouPrint("UsbCoreInitializeConfiguration():Unable To Allocate Power\n");
        LouKeFree(DeviceObject->Interfaces); 
        UsbCorePutDeviceConfigurationDescriptor(ConfigDesc);
        return STATUS_UNSUCCESSFUL;
    }

    //TODO: build up endpoint data for each interface as well as other data


    Status = UsbCoreDeviceRequestSetConfiguration(DeviceObject, Config->ConfigurationValue);
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreInitializeConfiguration():Unable To Set Configuration\n");
        UsbCoreFreePower(DeviceObject, Config->MaxPower);
        LouKeFree(DeviceObject->Interfaces); 
        UsbCorePutDeviceConfigurationDescriptor(ConfigDesc);
        return STATUS_UNSUCCESSFUL;
    }

    PUSB_DEVICE_UCD_PRIVATE_DATA WriteData;
    WriteData = (PUSB_DEVICE_UCD_PRIVATE_DATA)LouKeSrcuWriteObjectAcquire((PSRCU_OBJECT)DeviceObject->UcdPrivateData);
    WriteData->ConfigDescriptor = (UINT8*)ConfigDesc;
    WriteData->ConfigDescriptorSize = ConfigSize;
    LouKeSrcuWriteObjectRelease((PSRCU_OBJECT)DeviceObject->UcdPrivateData);

    LouPrint("UsbCoreInitializeConfiguration():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}

void
UsbCoreDeInitializeConfiguration(
    PUSB_DEVICE_OBJECT  DeviceObject
){
    PUSB_DEVICE_UCD_PRIVATE_DATA    WriteData;
    PUSB_CONFIGURATION_DESCRIPTOR   Config;
    SIZE                            ConfigSize;
    PUSB_DEVICE_DESCRIPTOR_HEADER   TmpHeader;
    PVOID                           CondifData;
    WriteData = (PUSB_DEVICE_UCD_PRIVATE_DATA)LouKeSrcuWriteObjectAcquire((PSRCU_OBJECT)DeviceObject->UcdPrivateData);
    CondifData = (PUSB_CONFIGURATION_DESCRIPTOR)WriteData->ConfigDescriptor;     
    ConfigSize = WriteData->ConfigDescriptorSize;
    WriteData->ConfigDescriptor = 0x00;
    WriteData->ConfigDescriptorSize = 0x00;
    LouKeSrcuWriteObjectRelease((PSRCU_OBJECT)DeviceObject->UcdPrivateData);
    //for sanity just search it
    UsbCoreGetConfigurationBlockItem(
        (PVOID)(UINT8*)CondifData,
        ConfigSize,
        &TmpHeader, 
        USB_CONFIGURATION_TYPE_CONFIG,
        0
    );

    Config = CONTAINER_OF(TmpHeader, USB_CONFIGURATION_DESCRIPTOR, Header);

    UsbCoreFreePower(DeviceObject, Config->MaxPower);
    
    for(SIZE i = 0; i < DeviceObject->InterfaceCount; i++){
        if(DeviceObject->Interfaces[i].DeviceRegistryEntry){
            LouKeFree(DeviceObject->Interfaces[i].DeviceRegistryEntry);
        }
        if(DeviceObject->Interfaces[i].DevManagerRegHandle){
            LouKeCloseRegistryHandle(DeviceObject->Interfaces[i].DevManagerRegHandle);
        }
    }
    LouKeFree(DeviceObject->Interfaces); 
    UsbCorePutDeviceConfigurationDescriptor(CondifData);
}

LOUSTATUS 
UsbCoreInitializeUsbDeviceDriver(
    PUSB_DEVICE_OBJECT  DeviceObject
){
    for(SIZE i = 0; i < DeviceObject->InterfaceCount; i++){
        if(DeviceObject->Interfaces[i].DevManagerRegHandle){
            HANDLE Key = LouKeOpenRegistryHandle(L"InternalItem", DeviceObject->Interfaces[i].DevManagerRegHandle);
            LOUSTATUS Status;
            WORD InternalItem;
            if(Key){
                LouKeReadRegistryWordValue(Key, &InternalItem);
                LouKeCloseRegistryHandle(Key);
                switch(InternalItem){
                    case 0x00:{
                        DeviceObject->Interfaces[i].InterfaceFlags |= USB_INTERFACE_FLAG_HAS_INTERNAL_DRIVER; 
                        DeviceObject->Interfaces[i].InternalItem = InternalItem;
                        //Status = 
                        UsbCoreMassStorageAddDevice(&DeviceObject->Interfaces[i]);
                        //if(Status != STATUS_SUCCESS){

                        //}
                        break;
                    }
                    default:
                        break;
                }
                //TODO: Change Connection Status
            }

        }
    }
    
    return STATUS_SUCCESS;
}

LOUSTATUS
UsbCoreDeInitializeUsbDeviceDriver(
    PUSB_DEVICE_OBJECT  DeviceObject
){



    return STATUS_SUCCESS;
}

LOUSTATUS
UsbCoreInitializeUsbDevice(
    PUSB_DEVICE_OBJECT DeviceObject
){
    LouPrint("UsbCoreInitializeUsbDevice()\n");
    PSRCU_OBJECT NewPrivateData;
    LOUSTATUS Status = LouKeCreateSrcuObjectFromType(&NewPrivateData, USB_DEVICE_UCD_PRIVATE_DATA, KERNEL_GENERIC_MEMORY);
    UINT8  DevDescLength = 0;
    UINT64 FirstDeviceBurst = 0x00;
    UINT8* FirstPacket = (UINT8*)&FirstDeviceBurst;
    SIZE   PacketSize;
    PUSB_DEVICE_DESCRIPTOR NewDeviceDescriptor;
    PUSB_DEVICE_UCD_PRIVATE_DATA WriteData;
    SIZE   Size;
    UINT8* Data;
    PVOID ConfigDesc;
    SIZE ConfigSize;

    if(!NewPrivateData){
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    DeviceObject->UcdPrivateData = (PVOID)NewPrivateData;
    Status = UsbCoreDeviceRequestGetDescriptor(
        DeviceObject,
        0x01,
        0,
        0,
        8,
        &FirstDeviceBurst
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreInitializeUsbDevice():Unable To Read Device Descriptor\n");
        goto _NDD_ERROR_OUT;
    }

    DevDescLength = FirstPacket[0];
    PacketSize = DecodeEndpoint0MaxPacketSize(FirstPacket);
    if((!PacketSize) || (!DevDescLength)){
        if(PacketSize){
            LouPrint("UsbCoreInitializeUsbDevice():Packet Size Null\n");
        }
        if(!DevDescLength){
            LouPrint("UsbCoreInitializeUsbDevice():Dev Descriptor Length Null\n");
        }
        Status = STATUS_IO_DEVICE_ERROR;
        goto _NDD_ERROR_OUT;
    }
    //LouPrint("Descriptor Length:%h\n", DevDescLength);
    //LouPrint("MaxPacket  Length:%d\n", PacketSize);

    Status = UsbCoreChangeDevicesControlEndpointPacketSize(DeviceObject, PacketSize);
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreInitializeUsbDevice():Unable To Set New Packet Size\n");
        goto _NDD_ERROR_OUT;
    }

    Size = DevDescLength;
    Data = (UINT8*)LouKeMallocEx(DevDescLength, 8, KERNEL_GENERIC_MEMORY);
    Status = UsbCoreDeviceRequestGetDescriptor(
        DeviceObject,
        0x01,
        0,
        0,
        DevDescLength,
        Data
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("UsbCoreInitializeUsbDevice():Unable To Read Full Device Descriptor\n");
        goto _NFD_ERROR_OUT;
    }

    NewDeviceDescriptor = (PUSB_DEVICE_DESCRIPTOR)Data;
    /*LouPrint("\n");
    LouPrint("Descriptor Length             :%d\n", NewDeviceDescriptor->Length);
    LouPrint("Descriptor Type               :%d\n", NewDeviceDescriptor->DescriptorType);
    LouPrint("Descriptor Bcd Usb            :%h\n", NewDeviceDescriptor->BcdUsb);
    LouPrint("Descriptor Device Class       :%h\n", NewDeviceDescriptor->DeviceClass);
    LouPrint("Descriptor Device Sub Class   :%h\n", NewDeviceDescriptor->DeviceSubClass);
    LouPrint("Descriptor Device Protocol    :%h\n", NewDeviceDescriptor->DeviceProtocol);
    LouPrint("Descriptor Max Packet Size    :%d\n", NewDeviceDescriptor->MaxPacketSize);
    LouPrint("Descriptor Vendor ID          :%h\n", NewDeviceDescriptor->VendorID);
    LouPrint("Descriptor Product ID         :%h\n", NewDeviceDescriptor->ProductID);
    LouPrint("Descriptor Bcd Device         :%h\n", NewDeviceDescriptor->BcdDevice);
    LouPrint("Descriptor Vendor Index       :%d\n", NewDeviceDescriptor->VendorIndex);
    LouPrint("Descriptor Product Index      :%d\n", NewDeviceDescriptor->ProductIndex);
    LouPrint("Descriptor Serial Number Index:%d\n", NewDeviceDescriptor->SerialNumberIndex);
    LouPrint("Descriptor Config Count       :%d\n", NewDeviceDescriptor->ConfigCount);
    LouPrint("\n");*/

    DeviceObject->VendorID = NewDeviceDescriptor->VendorID;
    DeviceObject->DeviceID = NewDeviceDescriptor->ProductID;

    WriteData = (PUSB_DEVICE_UCD_PRIVATE_DATA)LouKeSrcuWriteObjectAcquire(NewPrivateData);

    WriteData->ConnectionStatus = USB_DEVICE_OBJECT_STATUS_CONNECTED_WAITING_FOR_DRIVER;

    WriteData->DeviceDescriptor = Data;
    WriteData->DeviceDescriptorSize = Size;

    LouKeSrcuWriteObjectRelease(NewPrivateData);

    Status = UsbCoreInitializeConfiguration(DeviceObject, 0);
    if(Status != STATUS_SUCCESS){
        goto _INIT_FAILED;
    }

    UsbCoreInitializeUsbDeviceDriver(DeviceObject);

    if(UsbCoreIsRuntimeEnabled()){
        LouPrint("UsbCoreInitializeUsbDevice():UsbCoreRuntimeEnabled\n");
        while(1);
    }

    LouPrint("UsbCoreInitializeUsbDevice():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;

_INIT_FAILED:
    WriteData = (PUSB_DEVICE_UCD_PRIVATE_DATA)LouKeSrcuWriteObjectAcquire(NewPrivateData);
    WriteData->ConnectionStatus = USB_DEVICE_OBJECT_STATUS_DISCONNECTED_FINALIZING_DISCONNECT;
    LouKeSrcuWriteObjectRelease(NewPrivateData);
_NFD_ERROR_OUT:
    LouKeFree(Data);
_NDD_ERROR_OUT:
    LouKeDestroySrcuObject(NewPrivateData);
    return Status;    
}

LOUSTATUS
UsbCoreDeInitializeUsbDevice(
    PUSB_DEVICE_OBJECT DeviceObject
){
    LouPrint("UsbCoreDeInitializeUsbDevice()\n");
    PSRCU_OBJECT NewPrivateData = (PSRCU_OBJECT)DeviceObject->UcdPrivateData;
    PUSB_DEVICE_UCD_PRIVATE_DATA WriteData;

    UsbCoreDeInitializeUsbDeviceDriver(DeviceObject);

    UsbCoreDeInitializeConfiguration(DeviceObject);

    WriteData = (PUSB_DEVICE_UCD_PRIVATE_DATA)LouKeSrcuWriteObjectAcquire(NewPrivateData);

    WriteData->ConnectionStatus = USB_DEVICE_OBJECT_STATUS_DISCONNECTED_FINALIZING_DISCONNECT;
    UINT8* DevDesc = WriteData->DeviceDescriptor; 

    LouKeSrcuWriteObjectRelease(NewPrivateData);
    LouKeDestroySrcuObject(NewPrivateData);
    
    LouKeFree(DevDesc);

    LouPrint("UsbCoreDeInitializeUsbDevice():STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}