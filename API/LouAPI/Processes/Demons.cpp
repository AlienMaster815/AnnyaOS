//Copyright GPL-2 Tyler Grenier (2025 - 2026)
#include "ProcessPrivate.h"

void KernelThreadStub(DWORD(*Work)(PVOID), PVOID Param, PGENERIC_THREAD_DATA Thread);

void LouKeLockProcManager(LouKIRQL* Irql);
void LouKeUnlockProcManager(LouKIRQL* Irql);

void LouKeTsmDestroyThreadHandle(
    PGENERIC_THREAD_DATA Thread
);

UNUSED static ListHeader WaitingForDeletion;
UNUSED static PTHREAD ThreadManagerThread = 0x00;

LOUAPI void LouKeUnblockThreadNs(PTHREAD Thread);

LOUAPI VOID LouKeDestroyThreadSyscall(PVOID ThreadHandle){
    LouKIRQL Irql;
    PGENERIC_THREAD_DATA ThreadData = (PGENERIC_THREAD_DATA)ThreadHandle;
    
    LouKeLockProcManager(&Irql);
    ThreadData->State = THREAD_TERMINATED;
    LouKeListAddTail(&ThreadData->WaitingForDeletion, &WaitingForDeletion);
    if(ThreadManagerThread){
        LouKeUnblockThreadNs(ThreadManagerThread);
    }
    LouKeUnlockProcManager(&Irql);
}

LOUAPI VOID LouKeDestroyThread(PVOID ThreadHandle){
    PGENERIC_THREAD_DATA ThreadData = (PGENERIC_THREAD_DATA)ThreadHandle;

    LouKeDestroyThreadSyscall(ThreadHandle);

    if(ThreadData->ThreadID == LouKeGetThreadIdentification()){
        while(1){
            asm("hlt");
        }
    }

}

LOUAPI void LouKeBlockThreadNoYieldNs(PTHREAD Thread);

LOUAPI DWORD LouKeThreadManagerDemon(PVOID Params){
    UNUSED INTEGER Processors = GetNPROC();
    ThreadManagerThread = LouKeGetCurrentThreadHandle();
    UNUSED LouKIRQL Irql;
    while(1){
        PGENERIC_THREAD_DATA TmpThreadHandle = 0;
        LouKeLockProcManager(&Irql);
        ForEachListEntry(TmpThreadHandle, &WaitingForDeletion, WaitingForDeletion){
            LouKeListDeleteItem(&TmpThreadHandle->WaitingForDeletion);
            break;
        }
        LouKeUnlockProcManager(&Irql);
        if(!TmpThreadHandle){
            LouKeBlockThread(ThreadManagerThread);
            continue;
        }

        PGENERIC_PROCESS_DATA ProcessData = TmpThreadHandle->Process;
        while(LouKeGetReferenceCount(&TmpThreadHandle->Reference)){
            for(INTEGER i = 0 ; i < Processors; i++){
                if(IS_PROCESSOR_AFFILIATED(TmpThreadHandle->AfinityBitmap, i)){
                    ProcessData->ThreadObjects[i].TsmHandleDeasignmentQueue();
                }
            }
        }
        LouKeSchedDbgPrint("Thread:%d Has Retired\n", TmpThreadHandle->ThreadID);
        LouKeTsmDestroyThreadHandle(TmpThreadHandle);
    }
    return -1;
}

LOUSTATUS CreateDemonThreadHandle(
    PTHREAD*    ThreadOut, 
    PVOID       WorkEntry, 
    PVOID       WorkParam, 
    SIZE        StackSize,
    UINT8       Prioirty,
    PVOID       AfinityBitmap,
    PVOID       UnblockTime
){
    PGENERIC_PROCESS_DATA ProcessData = 0x00;
    LouKePsmGetProcessData(KERNEL_PROCESS_NAME, (PHANDLE)&ProcessData);    
    
    LOUSTATUS Status = LouKeTsmCreateThreadHandle(
        (PGENERIC_THREAD_DATA*)ThreadOut,
        ProcessData,
        (PVOID)KernelThreadStub,
        WorkEntry,
        WorkParam,
        Prioirty,
        StackSize,
        30,
        0x08,
        0x10,
        LONG_MODE,
        (PTIME_T)UnblockTime,
        (UINT8*)AfinityBitmap
    );

    if(Status != STATUS_SUCCESS){
        LouPrint("CreateDemonThreadHandle() ERROR:Unable To Create Thread Handle\n");
    }

    return Status;
}


LOUAPI
PTHREAD
LouKeCreateDeferedDemonEx(
    PVOID   Function,
    PVOID   Params,
    SIZE    StackSize,
    UINT8   Priority,
    BOOL    ProcessorSpcific,
    INTEGER Processor,
    PVOID   UnblockTime
){
    UINT8* AfinityMask = 0x00;
    if(Priority > 31){
        LouPrint("Unable To Create Thread: INVALID_PRIORITY\n");
        return 0x00;
    }
    LouKeSchedDbgPrint("Creating Demon\n");
    if(ProcessorSpcific){
        AfinityMask = LouKeMallocArray(UINT8, PROCESSOR_BITMAP_LENGTH, KERNEL_GENERIC_MEMORY);
        MARK_PROCESSOR_AFFILIATED(AfinityMask, Processor);
    }

    LOUSTATUS Status;
    PGENERIC_THREAD_DATA NewThread; 
    Status = CreateDemonThreadHandle(
        (PTHREAD*)&NewThread,
        Function,
        Params,
        StackSize,
        Priority,
        AfinityMask,
        UnblockTime
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("LouKeCreateDeferedDemonEx() Unable To Create Thread\n");
        return 0x00;
    }

    PGENERIC_PROCESS_DATA ProcessData = 0x00;
    Status = LouKePsmGetProcessData(KERNEL_PROCESS_NAME, (PHANDLE)&ProcessData);
    if(Status != STATUS_SUCCESS){
        LouPrint("LouKeCreateDeferedDemonEx() Unable To Get Kernel Process Handle\n");
        return 0x00;
    }

    INTEGER Processors = GetNPROC();
    for(INTEGER i = 0 ; i < Processors; i++){
        if(IS_PROCESSOR_AFFILIATED(NewThread->AfinityBitmap, i)){
            ProcessData->ThreadObjects[i].TsmAssignThreadWorkQueueData(LouKeTsmCreateThreadRing(NewThread));
        }
    }
    return NewThread;
}

LOUAPI
PTHREAD
LouKeCreateDemonEx(
    PVOID   Function,
    PVOID   Params,
    SIZE    StackSize,
    UINT8   Prioirty,
    BOOL    ProcessorSpcific,
    INTEGER Processor
){
    TIME_T CurrentTime = {0}; 
    LouKeGetTime(&CurrentTime);
    return LouKeCreateDeferedDemonEx(
        Function,
        Params,
        StackSize,
        Prioirty,
        ProcessorSpcific,
        Processor,
        (PVOID)&CurrentTime
    );
}

KERNEL_EXPORT 
PTHREAD 
LouKeCreateDemon(
    PVOID   Function,
    PVOID   Params,
    SIZE    StackSize,
    UINT8   Prioirty
){
    return LouKeCreateDemonEx(
        Function,
        Params,
        StackSize,
        Prioirty,
        false,
        0
    );
};
