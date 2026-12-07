//Copyright GPL-2 Tyler Grenier (2025 - 2026)

#include "OHCI.h"

static UINT8 OhciGetTdBufferRounding(POHCI_TRANSFER_DESCRIPTOR Td){
    return (UINT8)((Td->Dword0 >> OHCI_TD_R_SHIFT) & OHCI_TD_R_MASK);
}

static void OhciSetTdBufferRounding(POHCI_TRANSFER_DESCRIPTOR Td, UINT8 Value){
    Td->Dword0 &= ~(OHCI_TD_R_MASK << OHCI_TD_R_SHIFT);
    Td->Dword0 |= ((Value & OHCI_TD_R_MASK) << OHCI_TD_R_SHIFT);
}

static UINT8 OhciGetTdDirectionAndPid(POHCI_TRANSFER_DESCRIPTOR Td){
    return  (UINT8)((Td->Dword0 >> OHCI_TD_DP_SHIFT) & OHCI_TD_DP_MASK);
}

static void OhciSetTdDirectionAndPid(POHCI_TRANSFER_DESCRIPTOR Td, UINT8 Value){
    Td->Dword0 &= ~(OHCI_TD_DP_MASK << OHCI_TD_DP_SHIFT);
    Td->Dword0 |= ((Value & OHCI_TD_DP_MASK) << OHCI_TD_DP_SHIFT);
}

static UINT8 OhciGetTdDelayInterrupt(POHCI_TRANSFER_DESCRIPTOR Td){
    return (UINT8)((Td->Dword0 >> OHCI_TD_DI_SHIFT) & OHCI_TD_DI_MASK);
}

static void OhciSetTdDelayInterrupt(POHCI_TRANSFER_DESCRIPTOR Td, UINT8 Value){
    Td->Dword0 &= ~(OHCI_TD_DI_MASK << OHCI_TD_DI_SHIFT);
    Td->Dword0 |= ((Value & OHCI_TD_DI_MASK) << OHCI_TD_DI_SHIFT);
}

static UINT8 OhciGetTdDataToggle(POHCI_TRANSFER_DESCRIPTOR Td){
    return (UINT8)((Td->Dword0 >> OHCI_TD_T_SHIFT) & OHCI_TD_T_MASK);
}

static void OhciSetTdDataToggle(POHCI_TRANSFER_DESCRIPTOR Td, UINT8 Value){
    Td->Dword0 &= ~(OHCI_TD_T_MASK << OHCI_TD_T_SHIFT);
    Td->Dword0 |= ((Value & OHCI_TD_T_MASK) << OHCI_TD_T_SHIFT);
}

static UINT8 OhciGetTdErrorCount(POHCI_TRANSFER_DESCRIPTOR Td){
    return (UINT8)((Td->Dword0 >> OHCI_TD_EC_SHIFT) & OHCI_TD_EC_MASK);
}

static void OhciSetTdErrorCount(POHCI_TRANSFER_DESCRIPTOR Td, UINT8 Value){
    Td->Dword0 &= ~(OHCI_TD_EC_MASK << OHCI_TD_EC_SHIFT);
    Td->Dword0 |= ((Value & OHCI_TD_EC_MASK) << OHCI_TD_EC_SHIFT);
}

static UINT8 OhciGetTdConditionCode(POHCI_TRANSFER_DESCRIPTOR Td){
    return (UINT8)((Td->Dword0 >> OHCI_TD_CC_SHIFT) & OHCI_TD_CC_MASK); 
}

static void OhciSetTdConditionCode(POHCI_TRANSFER_DESCRIPTOR Td, UINT8 Value){
    Td->Dword0 &= ~(OHCI_TD_CC_MASK << OHCI_TD_CC_SHIFT);
    Td->Dword0 |= ((Value & OHCI_TD_CC_MASK) << OHCI_TD_CC_SHIFT);
}

static UINT32 OhciGetTdCurrentBufferPointer(POHCI_TRANSFER_DESCRIPTOR Td){
    return Td->Dword1;
}

static void OhciSetTdCurrentBufferPointer(POHCI_TRANSFER_DESCRIPTOR Td, UINT32 Address){
    Td->Dword1 = Address;
}

static UINT32 OhciGetTdNextTd(POHCI_TRANSFER_DESCRIPTOR Td){
    return Td->Dword2 & 0xFFFFFFF0;
}

static void OhciSetTdNextTd(POHCI_TRANSFER_DESCRIPTOR Td, UINT32 Address){
    Td->Dword2 = Address & 0xFFFFFFF0;
}

static UINT32 OhciGetTdBufferEnd(POHCI_TRANSFER_DESCRIPTOR Td){
    return Td->Dword3;
}

static void OhciSetTdBufferEnd(POHCI_TRANSFER_DESCRIPTOR Td, UINT32 Address){
    Td->Dword3 = Address;
}


LOUSTATUS OhciInitializeTransferDescriptor(
    POHCI_TRANSFER_DESCRIPTOR   Td,
    POHCI_TD_INITIALIZOR        Initializor
){
    //LouPrint("OHCI.SYS:OhciInitializeTransferDescriptor()\n");
    if((!Td) || (!Initializor)){
        LouPrint("OHCI.SYS:Invalid Parameter\n");
        return STATUS_INVALID_PARAMETER;
    }

    memset(Td, 0, sizeof(OHCI_TRANSFER_DESCRIPTOR));

    OhciSetTdBufferRounding(Td, Initializor->BufferRounding);
    OhciSetTdDirectionAndPid(Td, Initializor->DirectionPID);
    OhciSetTdDelayInterrupt(Td, Initializor->DelayInterrupt);
    OhciSetTdDataToggle(Td, Initializor->DataToggle);
    OhciSetTdErrorCount(Td, Initializor->ErrorCount);
    OhciSetTdConditionCode(Td, Initializor->ConditionCode);
    OhciSetTdCurrentBufferPointer(Td, Initializor->CurrentBufferPointer);
    OhciSetTdNextTd(Td, Initializor->NextTD);
    OhciSetTdBufferEnd(Td, Initializor->BufferEnd);

    //LouPrint("OHCI.SYS:OhciInitializeTransferDescriptor() STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}

void TraverseAndAddTd(
    POHCI_TRANSFER_DESCRIPTOR   Td,
    POHCI_TD_LIST               TdList,
    POHCI_TD_LIST*              TdOut
){
    while(TdList->Peers.NextHeader){
        TdList = (POHCI_TD_LIST)TdList->Peers.NextHeader;
    }
    TdList->Peers.NextHeader = (PListHeader)LouKeMallocType(OHCI_TD_LIST, KERNEL_GENERIC_MEMORY);
    ((POHCI_TD_LIST)TdList->Peers.NextHeader)->Peers.LastHeader = (PListHeader)TdList;
    UINT32 DmaAddress = OhciGetDmaAddress(Td);
    POHCI_TRANSFER_DESCRIPTOR LastTd = (POHCI_TRANSFER_DESCRIPTOR)TdList->Td;

    if(LastTd){
        OhciSetTdNextTd(LastTd, DmaAddress);
    }

    TdList = (POHCI_TD_LIST)TdList->Peers.NextHeader;
    TdList->Td = (PVOID)Td;
    if(TdOut){
        *TdOut = TdList;
    }
}


LOUSTATUS OhciCreateTD(
    PUSB_HCD_OBJECT             HcdObject,
    POHCI_TRANSFER_DESCRIPTOR*  TransferDescriptor,
    POHCI_TD_INITIALIZOR        Initializor
){
    //LouPrint("OHCI.SYS:OhciCreateTD()\n");
    if((!TransferDescriptor) || (!Initializor)){
        LouPrint("OHCI.SYS:Invalid Parameter\n");
        return STATUS_INVALID_PARAMETER;
    }

    LOUSTATUS Status;
    POHCI_TRANSFER_DESCRIPTOR Td;
    PVOID Out;

    Status = OhciAllocateDma(
        HcdObject,
        sizeof(OHCI_TRANSFER_DESCRIPTOR), 
        16, 
        &Out
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("OHCI.SYS:Could Not Allocate TD\n");
        return Status;
    }

    Td = (POHCI_TRANSFER_DESCRIPTOR)Out;

    Status = OhciInitializeTransferDescriptor(
        Td,
        Initializor
    );
    if(Status != STATUS_SUCCESS){
        OhciFreeDma(HcdObject, Out);
        LouPrint("OHCI.SYS:Could Not Initialize Descriptor\n");
        return Status;
    }

    *TransferDescriptor = Td;

    //LouPrint("OHCI.SYS:OhciCreateTD() STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}


LOUSTATUS
OhciCreateDummyTD(
    PUSB_HCD_OBJECT     HcdObject,
    POHCI_TD_LIST       TdList,
    POHCI_TD_LIST*      TdOut
){
    OHCI_TD_INITIALIZOR         Initializor;
    POHCI_TRANSFER_DESCRIPTOR   Td;
    POHCI_TD_LIST               TdItem;

    Initializor.BufferRounding = 0;
    Initializor.DirectionPID  = 0;
    Initializor.DelayInterrupt = 0;
    Initializor.DataToggle = 0;
    Initializor.ErrorCount = 0;
    Initializor.ConditionCode = 0xF;
    Initializor.CurrentBufferPointer = 0;
    Initializor.NextTD = 0;
    Initializor.BufferEnd = 0;

    LOUSTATUS Status = OhciCreateTD(HcdObject, &Td, &Initializor);
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    TraverseAndAddTd(
        Td,
        TdList,
        &TdItem
    );
    TdItem->DmaVAddress = 0x00;
    TdItem->DmaSize = 0x00;
    if(TdOut){
        *TdOut = TdItem;
    }
    return STATUS_SUCCESS;
}

LOUSTATUS
OhciCreateDummyTDForED(
    PUSB_HCD_OBJECT     HcdObject,
    POHCI_ED_LIST       EdItem
){
    POHCI_ENDPOINT_DESCRIPTOR   Ed;
    POHCI_TD_LIST               TdItem;
    UINT32                      TdDmaAddress;
    LOUSTATUS Status = OhciCreateDummyTD(
        HcdObject,
        &EdItem->Tds,
        &TdItem
    );
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    Ed = (POHCI_ENDPOINT_DESCRIPTOR)EdItem->Ed;
    TdDmaAddress = OhciGetDmaAddress(TdItem->Td);

    Ed->Dword1 = (TdDmaAddress & OHCI_ED_TAILP_MASK);

    if(EdItem->TdCount == 0){
        Ed->Dword2 = (Ed->Dword2 & ~OHCI_ED_HEADP_MASK) | (TdDmaAddress & OHCI_ED_HEADP_MASK);
    }

    EdItem->TdCount++;

    return STATUS_SUCCESS;
}

LOUSTATUS OhciCreateSetupTD(
    PUSB_HCD_OBJECT HcdObject,
    UINT32          PhyAddress,
    POHCI_TD_LIST   TdHandle
){
    POHCI_TRANSFER_DESCRIPTOR Td;

    OHCI_TD_INITIALIZOR SetupTdInitializor = {
        .BufferRounding = 0,
        .DirectionPID  = 0,
        .DelayInterrupt = 7,
        .DataToggle = 2,
        .ErrorCount = 0,
        .ConditionCode = 0x0F,
        .CurrentBufferPointer = PhyAddress,
        .NextTD = 0,
        .BufferEnd = PhyAddress + 7,
    };

    LOUSTATUS Status = OhciCreateTD(HcdObject, &Td, (POHCI_TD_INITIALIZOR)&SetupTdInitializor);
    if(Status != STATUS_SUCCESS){
        return Status;
    }

    TdHandle->Td = Td;

    return STATUS_SUCCESS;
}

LOUSTATUS
OhciCreateStatusTD(
    PUSB_HCD_OBJECT HcdObject,
    POHCI_TD_LIST   SetupHandle,
    UINT8           Direction,
    POHCI_TD_LIST*  OutHandle
){
    LOUSTATUS Status;
    OHCI_TD_INITIALIZOR StatusTdInitializor = {
        .BufferRounding = 0,
        .DirectionPID = Direction,
        .DelayInterrupt = 0,
        .DataToggle = 3,
        .ErrorCount = 0,
        .ConditionCode = 0x0F,
        .CurrentBufferPointer = 0,
        .NextTD = 0,
        .BufferEnd = 0,
    };
    POHCI_TRANSFER_DESCRIPTOR Td;
    Status = OhciCreateTD(HcdObject, &Td, (POHCI_TD_INITIALIZOR)&StatusTdInitializor);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    TraverseAndAddTd(
        Td,
        SetupHandle,
        OutHandle
    );

    Status = OhciCreateDummyTD(
        HcdObject,
        SetupHandle,
        0x00  
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("OhciCreateStatusTD():HERE\n");
        while(1);
    }

    return STATUS_SUCCESS;
}

LOUSTATUS
OhciCreateDataTD(
    PUSB_HCD_OBJECT HcdObject,
    POHCI_TD_LIST   SetupHandle,
    UINT8           Direction,
    UINT32          PhyAddress,
    UINT32          Length,
    BOOLEAN         BufferRounding,
    BOOLEAN         ForceData1,
    POHCI_TD_LIST*  OutHandle
){
    if((!HcdObject) || (!SetupHandle) || (!Length)){
        return STATUS_INVALID_PARAMETER;
    }
    OHCI_TD_INITIALIZOR DataTdInitializor = {
        .BufferRounding = (UINT8)(BufferRounding ? 1 : 0),
        .DirectionPID = Direction,
        .DelayInterrupt = 7,
        .DataToggle = (UINT8)(ForceData1 ? 3 : 0),
        .ErrorCount = 0,
        .ConditionCode = 0x0F,
        .CurrentBufferPointer = PhyAddress,
        .NextTD = 0,
        .BufferEnd = PhyAddress + Length - 1,
    };
    POHCI_TRANSFER_DESCRIPTOR Td;
    LOUSTATUS Status = OhciCreateTD(HcdObject, &Td, &DataTdInitializor);
    if(Status != STATUS_SUCCESS){
        return Status;
    }
    TraverseAndAddTd(
        Td,
        SetupHandle,
        OutHandle
    );
    return STATUS_SUCCESS;
}
