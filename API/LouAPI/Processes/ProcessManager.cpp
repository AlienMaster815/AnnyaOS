//Copyright GPL-2 Tyler Grenier (2025 - 2026)
#include <LouDDK.h>
#include "ProcessPrivate.h"

#define USER_THREAD_STUB "AnnyaUserThreadStub"

static spinlock_t ProcLock = {0};
static BOOLEAN SchedDebugOn = false;

void HaltAndCatchFile();

void LouKeSchedDbgPrint(char* format, ...){
    if(SchedDebugOn){
        va_list args;
        va_start(args, format);
        LouPrintEx(format, args);
        va_end(args);
    }
}

LOUAPI PGDT_RECORD LouKeGetGdtRecord(UINT32 ProcessorID);

static atomic_t ProcRef = {0};

void LouKeLockProcManager(LouKIRQL* Irql){
    LouKeAcquireInterruptLock(&ProcLock, Irql);
    while(LouKeGetAtomic(&ProcRef));
}

void LouKeUnlockProcManager(LouKIRQL* Irql){
    LouKeReleaseInterruptLock(&ProcLock, Irql);
}

LOUAPI
uint64_t LouKeLinkerGetAddress(
    string ModuleName,
    string FunctionName
);

LOUAPI
LOUSTATUS SetupGDT(UINT32 ProcessorID);

LOUAPI
void HandleApProccessorInitialization();

LOUAPI
LOUSTATUS 
InitializeStartupInterruptHandleing();

LOUAPI
LOUSTATUS SetUpTimers();

LOUAPI
void LouKeInitializeCurrentApApic();

LOUAPI
LOUSTATUS UpdateIDT();

LOUAPI VOID LouKeDestroyThread(PVOID ThreadHandle);

LOUAPI PGENERIC_THREAD_DATA LouKeThreadIdToThreadData(UINT32 ThreadID);

static ATOMIC_LOCK CoreIrqReadyLock = {0};
static LOUSINE_PROCESS_MANAGER_BLOCK     ProcessBlock = {0};
static ULONG                             InitializationProcessor = 0; 

LOUAPI void SetCr3(UINT64);
LOUAPI UINT64 GetCr3();
LOUAPI void SetLKPCB(UINT64 KernelProcBlock);

//static LouKeManagerProcessSwap();
void PsmProcessScedualManagerObject::PsmSetProcessTransitionState(){
    SetCr3(this->CurrentProcess->PMLTree - KSpaceBase);
    SetPEB((UINT64)&this->CurrentProcess->Peb);
}

LOUSTATUS PsmProcessScedualManagerObject::PsmInitializeSchedualerObject(
    UINT64 ProcessorID, 
    UINT64 DistibutionLimitor,
    UINT64 DistributerIncrementation
){
    LouKeSchedDbgPrint("PsmInitializeSchedualerObject()\n");   
    if((!DistibutionLimitor) || (!DistributerIncrementation)){
        return STATUS_INVALID_PARAMETER;
    }
    LOUSTATUS Status;
    this->ProcessorID = ProcessorID;

    Status = CreateShecdualerObject(
        &this->LoadDistributer,
        DistibutionLimitor,
        DistributerIncrementation
    );

    if(Status != STATUS_SUCCESS){
        LouPrint("PSM ERROR:Unable To Initialize Schedualer Object\n");
        while(1);
    }

    LouKeSchedDbgPrint("PsmInitializeSchedualerObject() STATUS_SUCCESS\n");
    return STATUS_SUCCESS;
}

typedef struct PACKED _TSS{
    uint32_t RESVD;
    uint64_t RSP0;
    uint64_t RSP1;
    uint64_t RSP2;
    uint64_t RSV2;
    uint64_t IST1;
    uint64_t IST2;
    uint64_t IST3;
    uint64_t IST4;
    uint64_t IST5;
    uint64_t IST6;
    uint64_t IST7;
    uint64_t RSV3;
    uint32_t RSV4;
}TSS, * PTSS;

void PsmProcessScedualManagerObject::PsmSetThreadSystemState(
    PGDT_RECORD             GdtRecord, 
    PGENERIC_THREAD_DATA    Thread
){
    PTSS Tss = (PTSS)(UINTPTR)GdtRecord->TssBase;
    Tss->RSP0 = Thread->SystemStackTop;
}

//winapi compatible IRQL
LOUAPI void SetWinIRQL(UINT8 Irql);
LOUAPI LouKIRQL GetWinIRQL();

UINT64 PsmProcessScedualManagerObject::PsmSchedual(UINT64 IrqState){
    ApicHalSignalCoreLeftQuiescentState();
    while(AtomicLockLocked(&ProcLock.Lock));
    LouKeAtomicIncrement(&ProcRef);

    this->PsmHandleProcessWorkQueueData();

    ULONG                   ProcessorNumber = LouKeGetCurrentProcessorNumber();    
    PGENERIC_THREAD_DATA    CurrentThread = this->CurrentThread;
    PGENERIC_PROCESS_DATA   CurrentProcess = this->CurrentProcess;
    PGENERIC_PROCESS_DATA   NextProcess = PsmGetNextFreeProcess(); 
    PGENERIC_THREAD_DATA    NextThread = NextProcess->ThreadObjects[ProcessorNumber].TsmSchedual();
    while(
        (NextProcess->ThreadObjects[ProcessorNumber].IdleTask == NextThread) &&
        (NextProcess != this->SystemProcess)
    ){
        NextProcess = PsmGetNextFreeProcess(); 
        NextThread = NextProcess->ThreadObjects[ProcessorNumber].TsmSchedual();
    }
    BOOL                    ProcessSwitch = (CurrentProcess != NextProcess);
    BOOL                    ThreadSwitch = (CurrentThread != NextThread);

    CurrentThread->ThreadIrql = GetWinIRQL();

    if(ProcessSwitch){
        this->CurrentProcess = NextProcess;
        PsmSetProcessTransitionState();
    }
    if(ThreadSwitch){

        PsmSetThreadSystemState(this->ProcessorGdtData, NextThread);
        IrqState = LouKeSwitchToTask(
            IrqState,
            CurrentThread,
            NextThread
        );
        if(ThreadSwitch){
            AtomicUnlock(&CurrentThread->LockOutTagOut);
        }
        SetWinIRQL(NextThread->ThreadIrql);
        this->CurrentThread = NextThread;

    }

    LouKeAtomicDecrement(&ProcRef);
    return IrqState;
}


static PPROCESS_RING LouKePsmCreateProcessRing(PGENERIC_PROCESS_DATA ProcessHandle){
    PPROCESS_RING NewProcessRing = LouKeMallocType(PROCESS_RING, KERNEL_GENERIC_MEMORY);
    NewProcessRing->ProcessData = ProcessHandle;
    return NewProcessRing;
}

UNUSED static void LouKePsmDestroyProcessRing(PPROCESS_RING ProcessRing){
    LouKeFree(ProcessRing);
}

PGENERIC_PROCESS_DATA PsmProcessScedualManagerObject::PsmGetNextFreeProcess(){
    UINT64 CurrentRing = this->LoadDistributer.CurrentIndexor;
    UINT64 NextRing = EulerCurveIndexor(&this->LoadDistributer); 
    while(1){
        PPROCESS_RING TmpRing = this->Processes[NextRing];
        PPROCESS_RING TmpRingAnchor = TmpRing;
        UNUSED PPROCESS_RING ForwardRing;
        while(TmpRing){
            PGENERIC_PROCESS_DATA Process = TmpRing->ProcessData;
            ForwardRing = (PPROCESS_RING)TmpRing->Peers.NextHeader;
            if(AtomicLockOrFalse(&Process->LockOutTagOut)){
                if(Process->ProcessState == PROCESS_TERMINATED){
                    if(AtomicLockOrFalse(&this->ProcessWorkDeQueueLock.Lock)){
                        this->Processes[NextRing] = 0x00;
                        LouKeListDeleteItem(&TmpRing->Peers);
                        LouKeListAddTail(&TmpRing->Peers, &this->ProcessWorkDeQueue.Peers);
                        AtomicUnlock(&this->ProcessWorkDeQueueLock.Lock);                        
                        AtomicUnlock(&Process->LockOutTagOut);
                        if(TmpRing != ForwardRing){
                            if(TmpRing == TmpRingAnchor){
                                TmpRingAnchor = ForwardRing; 
                            }
                            this->Processes[NextRing] = ForwardRing;
                            TmpRing = ForwardRing;
                            goto _SKIP_NEXT_RING_IMPLEMENTATION;
                        }
                        goto _COMPILER_NESTED_LOOP_BREAK_BUG_FIX;
                    }
                }
                if(Process->ProcessState == PROCESS_BLOCKED){
                    if(
                        (!LouKeIsTimeoutNull(&Process->BlockTimeout)) &&
                        (LouKeDidTimeoutExpire(&Process->BlockTimeout))
                    ){
                        Process->ProcessState = PROCESS_RUNNING;
                    }
                }
                if(Process->ProcessState == PROCESS_RUNNING){
                    this->Processes[NextRing] = (PPROCESS_RING)TmpRing->Peers.NextHeader;
                    //dont unlock we will do this before ending 
                    //the schedal but not before schedualing
                    //the thread inside the process
                    AtomicUnlock(&Process->LockOutTagOut);
                    return Process;
                }
                AtomicUnlock(&Process->LockOutTagOut);
            }
            TmpRing = (PPROCESS_RING)TmpRing->Peers.NextHeader;
_SKIP_NEXT_RING_IMPLEMENTATION:
            if(TmpRingAnchor == TmpRing){
                goto _COMPILER_NESTED_LOOP_BREAK_BUG_FIX;
            }
        }
_COMPILER_NESTED_LOOP_BREAK_BUG_FIX:
        if(CurrentRing == NextRing){
            return this->SystemProcess;
        }
        NextRing = EulerCurveIndexor(&this->LoadDistributer); 
    }
}
        
BOOLEAN PsmProcessScedualManagerObject::PsmDeAsginProcessRingItem(
    PPROCESS_RING*  QueueItem, 
    PPROCESS_RING   ProcessRing
){
    if(!AtomicLockOrFalse(&this->ProcessWorkDeQueueLock.Lock)){
        return false;
    }
    PGENERIC_PROCESS_DATA Process = ProcessRing->ProcessData;    
    if(ProcessRing == (PPROCESS_RING)ProcessRing->Peers.NextHeader){
        *QueueItem = 0;
    }else if(ProcessRing == *QueueItem){
        *QueueItem =  (PPROCESS_RING)ProcessRing->Peers.NextHeader;
    }
    LouKeListDeleteItem(&ProcessRing->Peers);
    LouKeListAddTail(&ProcessRing->Peers, &this->ProcessWorkDeQueue.Peers);
    LouKeReleaseReference(&Process->Reference);
    AtomicUnlock(&this->ProcessWorkDeQueueLock.Lock);
    return true;
}

void PsmProcessScedualManagerObject::PsmHandleProcessWorkQueueData(){
    if(!LouKeGetAtomicBoolean(&this->ProcessWorkQueueNeedsWork)){
        return;
    }
    if(!AtomicLockOrFalse(&this->ProcessWorkQueueLock.Lock)){
        return;
    }
    for(SIZE CurrentPriority = 0; CurrentPriority < PROCESS_PRIORITY_RINGS; CurrentPriority++){
        PPROCESS_RING TmpPriorityRing = this->ProcessWorkQueue[CurrentPriority];
        if(!TmpPriorityRing){
            continue;
        }
        PPROCESS_RING ProcessRingChainStart = TmpPriorityRing;
        PPROCESS_RING ProcessRingChainEnd = (PPROCESS_RING)TmpPriorityRing->Peers.LastHeader;
        PPROCESS_RING ProcessRingCurrent = this->Processes[CurrentPriority];
        PPROCESS_RING LastProcessRing;
        if(!ProcessRingCurrent){
            this->Processes[CurrentPriority] = ProcessRingChainStart;
            this->ProcessWorkQueue[CurrentPriority] = 0;
            continue;
        }

        LastProcessRing = (PPROCESS_RING)ProcessRingCurrent->Peers.LastHeader;

        LastProcessRing->Peers.NextHeader       = (PListHeader)ProcessRingChainStart;
        ProcessRingChainStart->Peers.LastHeader = (PListHeader)LastProcessRing;
        ProcessRingChainEnd->Peers.NextHeader   = (PListHeader)ProcessRingCurrent;
        ProcessRingCurrent->Peers.LastHeader   = (PListHeader)ProcessRingChainEnd;
        this->ProcessWorkQueue[CurrentPriority] = 0;
    }
    LouKeSetAtomicBoolean(&this->ProcessWorkQueueNeedsWork, 0);
    AtomicUnlock(&this->ProcessWorkQueueLock.Lock);
}

void PsmProcessScedualManagerObject::PsmAssignProcessWorkQueueData(PPROCESS_RING NewProcessRing){
    LouKIRQL Irql;
    LouKeAcquireInterruptLock(&this->ProcessWorkQueueLock, &Irql);
    PGENERIC_PROCESS_DATA Process = NewProcessRing->ProcessData;
    LouKeAcquireReference(&Process->Reference);
    PPROCESS_RING CurrentProcessRing = this->ProcessWorkQueue[Process->ProcessPriority];
    PPROCESS_RING RequiredRing;
    
    if(!CurrentProcessRing){
        NewProcessRing->Peers.NextHeader = (PListHeader)NewProcessRing;
        NewProcessRing->Peers.LastHeader = (PListHeader)NewProcessRing;
        this->ProcessWorkQueue[Process->ProcessPriority] = NewProcessRing;
        goto _PROCESS_ASSIGNMENT_DONE;
    }

    RequiredRing = (PPROCESS_RING)CurrentProcessRing->Peers.LastHeader;

    CurrentProcessRing->Peers.LastHeader    = (PListHeader)NewProcessRing;
    NewProcessRing->Peers.NextHeader        = (PListHeader)CurrentProcessRing;
    NewProcessRing->Peers.LastHeader        = (PListHeader)RequiredRing;
    RequiredRing->Peers.NextHeader          = (PListHeader)NewProcessRing;

    _PROCESS_ASSIGNMENT_DONE:
    LouKeSetAtomicBoolean(&this->ProcessWorkQueueNeedsWork, 1);
    LouKeReleaseInterruptLock(&this->ProcessWorkQueueLock, &Irql);
}


void PsmProcessScedualManagerObject::PsmDeasignProcessFromSchedual(PGENERIC_PROCESS_DATA Process, bool SelfIdentifiing){

    LouPrint("PsmDeasignProcessFromSchedual()\n");
    while(1);
}

UINT64 PsmProcessScedualManagerObject::PsmGetCurrentProcessID(){
    return this->CurrentProcess->ProcessID;
}

UINT64 PsmProcessScedualManagerObject::PsmGetCurrentSubsystem(){
    return this->CurrentProcess->Subsystem;
}

void PsmProcessScedualManagerObject::PsmSetSystemProcess(HANDLE ProcessHandle){
    if(this->SystemProcess){
        PsmSetProcessTransitionState();
        return;
    }
    this->SystemProcess = (PGENERIC_PROCESS_DATA)ProcessHandle;
    this->CurrentProcess = (PGENERIC_PROCESS_DATA)ProcessHandle;
    PsmSetProcessTransitionState();
}

void PsmProcessScedualManagerObject::PsmSetCurrentThread(PGENERIC_THREAD_DATA Thread){
    this->CurrentThread = Thread;
}

LOUAPI HANDLE LouKePsmGetCurrentProcessAccessToken(){
    INTEGER ProcessorID = LouKeGetCurrentProcessorNumber();
    return  (HANDLE)ProcessBlock.ProcStateBlock[ProcessorID].Schedualer.CurrentProcess->ProcessAccessToken;
}

LOUAPI HANDLE LouKePsmGetCurrentThreadAccessToken(){
    INTEGER ProcessorID = LouKeGetCurrentProcessorNumber();
    return  (HANDLE)ProcessBlock.ProcStateBlock[ProcessorID].Schedualer.CurrentThread->ThreadAccessToken;
}

LOUAPI void LouKeSetIrqlNoFlagUpdate(
    LouKIRQL  NewIrql,
    LouKIRQL* OldIrql
);

//static SIZE Foo = 0;

LOUAPI UINT64 UpdateProcessManager(uint64_t CpuCurrentState){
    PSCHEDUAL_MANAGER Schedualer = (PSCHEDUAL_MANAGER)((PLKPCB)GetLKPCB())->Schedualer;
    CpuCurrentState = Schedualer->PsmSchedual(CpuCurrentState);
    ApicHalConfigureNextApicTimerEvent(Schedualer->CurrentThread->TotalMsSlice);
    return CpuCurrentState;
}


LOUAPI void SignalProcessorsInitialized();
LOUAPI void SignalProcessorsInitPending();

static ATOMIC_LOCK ApProcessorInitLock = {0};

LOUAPI void LouKeInitializeApProcessorInitLock(){
    AtomicLock(&ApProcessorInitLock);
}

static KERNEL_REFERENCE ApsWaitingForInterruptEnabling = {0};

static ATOMIC_LOCK InitLock = {0};

LOUAPI UINT8 GetWinIRQL();

LOUAPI
void ApInitializeProcessManager(ULONG ProcessorID){
    AtomicSynchronize(&ApProcessorInitLock);
    AtomicLock(&InitLock);
    LouKeSchedDbgPrint("Now Initializing Ap Schedualler Data\n");

    PLKPCB KernelProcBlock = (PLKPCB)GetLKPCB();
    KernelProcBlock->Schedualer = (UINT64)&ProcessBlock.ProcStateBlock[ProcessorID].Schedualer;
    AtomicUnlock(&InitLock);

    LouKeAcquireReference(&ApsWaitingForInterruptEnabling);    
    AtomicSynchronize(&CoreIrqReadyLock);
    AtomicLock(&InitLock);

    LouKeSchedDbgPrint("Ap Now Enabling Interrupts\n"); 
    LouKeSetIrql(PASSIVE_LEVEL, 0x00);
    LouKeSchedDbgPrint("AP Interrupts Enabled\n");
    LouKeReleaseReference(&ApsWaitingForInterruptEnabling);
    AtomicUnlock(&InitLock);
    LouKeDestroyThread(LouKeThreadIdToThreadData(LouKeGetThreadIdentification()));
    while(1){
        asm("hlt");
    }
}

LOUAPI
void LouKeUnmaskSmpInterrupts(){
    AtomicUnlock(&CoreIrqReadyLock);
}

LOUAPI
void LouKeWaitForApInitializationCompletion(){
    while(LouKeGetReferenceCount(&ApsWaitingForInterruptEnabling)){
        LouKeMemoryBarrier();
    }
}

LOUAPI void SetNewBootStack(UINT64 Base, UINT64 Pointer);
LOUSTATUS LouKeTsmInitializeIdleThreads();

LOUAPI void InitializeProcessManager(){
    HANDLE SchedDebugKey = LouKeOpenRegistryHandle(L"KERNEL_DEFAULT_CONFIG\\DEBUG\\SCHED_DEBUG", 0x00);
    BYTE DbgValue = 0;
    LouKeReadRegistryByteValue(SchedDebugKey, &DbgValue);
    SchedDebugOn = DbgValue ? true : false;

    LouKeCloseRegistryHandle(SchedDebugKey);

    LouKeSchedDbgPrint("Initializing Process Manager\n");
    
    ProcessBlock.ProcessorCount = GetNPROC();
    ProcessBlock.ProcStateBlock = LouKeMallocArray(PROCESSOR_STATE_BLOCK, ProcessBlock.ProcessorCount, KERNEL_GENERIC_MEMORY);

    InitializationProcessor = LouKeGetCurrentProcessorNumber();
    
    PLKPCB KernelProcBlock = (PLKPCB)GetLKPCB();
    KernelProcBlock->ProcID = InitializationProcessor;
    KernelProcBlock->Schedualer = (UINT64)&ProcessBlock.ProcStateBlock[InitializationProcessor].Schedualer;

    AtomicLock(&ProcessBlock.ProcStateBlock[InitializationProcessor].LockOutTagOut);
    AtomicLock(&CoreIrqReadyLock);
    
    LouKeTsmInitializeIdleThreads();

    PLOUSINE_ACCESS_TOKEN AccessToken = 0x00;
    
    LOUSTATUS Status = LouKeZwCreateAccessToken(
        &AccessToken,
        true,
        0x00,
        0x00
    );

    if(Status != STATUS_SUCCESS){
        LouPrint("PANIC:Unable To Create System Token\n");
        while(1);
    }

    LouKeSchedDbgPrint("Access Token:%h\n", AccessToken);

    Status = LouKeZwRegisterAccessTokenToObjectManager(
        AccessToken,
        0
    );
    if(Status != STATUS_SUCCESS){
        LouPrint("PANIC:Unable To Register System Token\n");
        while(1);
    }

    HANDLE AccessTokenHandle;
    
    Status = LouKeZwAcquireHandleForObjectEx(
        &AccessTokenHandle, 
        (PVOID)AccessToken
    );

    if(Status != STATUS_SUCCESS){
        LouPrint("PANIC:Unable To Get System Token Handle\n");
        while(1);
    }

    LouKePmCreateProcessEx(
        0x00,
        KERNEL_PROCESS_NAME,
        "C:\\ANNYA\\SYSTEM64\\LOUOSKRNL.EXE",
        0x00, 
        PROCESS_PRIORITY_HIGH,
        0x00,
        AccessTokenHandle,
        0x00
    );
    
    HANDLE KernelProcess = 0x00;
    LouKePsmGetProcessData(KERNEL_PROCESS_NAME, &KernelProcess);
    PTHREAD NewThread;
    for(ULONG i = 0 ; i < ProcessBlock.ProcessorCount; i++){
        ProcessBlock.ProcStateBlock[i].Schedualer.ProcessorGdtData = LouKeGetGdtRecord(i);
        ProcessBlock.ProcStateBlock[i].Schedualer.PsmSetSystemProcess(KernelProcess);
        ProcessBlock.ProcStateBlock[i].Schedualer.PsmInitializeSchedualerObject(
            (UINT64)i, 
            PROCESS_PRIORITY_RINGS, 
            PROCESS_DEFAULT_DISTRIBUTER_INCREMENTER
        );
        NewThread = LouKeCreateDeferedDemonEx(
            (PVOID)0x00,
            0x00,
            4 * KILOBYTE,
            31,
            false,
            i,
            0
        );
        ((PGENERIC_THREAD_DATA)NewThread)->State = THREAD_RUNNING;
        ProcessBlock.ProcStateBlock[i].Schedualer.PsmSetCurrentThread((PGENERIC_THREAD_DATA)NewThread);
    }

    AtomicUnlock(&ApProcessorInitLock);        
    AtomicUnlock(&ProcessBlock.ProcStateBlock[InitializationProcessor].LockOutTagOut);

    while(LouKeGetReferenceCount(&ApsWaitingForInterruptEnabling) < (ProcessBlock.ProcessorCount - 1)){
        LouKeMemoryBarrier();
    }

    LouKeSchedDbgPrint("Finished Initializing Process Manager\n");

}

KERNEL_EXPORT
uint64_t LouKeGetThreadIdentification(){    
    INTEGER ProcessorID = LouKeGetCurrentProcessorNumber();
    if(!ProcessBlock.ProcStateBlock){
        return 0;
    }else if(!ProcessBlock.ProcStateBlock[ProcessorID].Schedualer.CurrentThread){
        return 0;
    }
    return ProcessBlock.ProcStateBlock[ProcessorID].Schedualer.CurrentThread->ThreadID;
}

KERNEL_EXPORT
uint64_t
LouKeGetProcessIdentification(){
    UINT32 ProcessorID = LouKeGetCurrentProcessorNumber();
    if(!ProcessBlock.ProcStateBlock){
        return 0;
    }else if(!ProcessBlock.ProcStateBlock[ProcessorID].Schedualer.CurrentProcess){
        return 0;
    }
    return ProcessBlock.ProcStateBlock[ProcessorID].Schedualer.CurrentProcess->ProcessID;
}

LOUAPI
PGENERIC_THREAD_DATA
LouKeGetCurrentThreadData(){
    INTEGER ProcessorID = LouKeGetCurrentProcessorNumber();
    return ProcessBlock.ProcStateBlock[ProcessorID].Schedualer.CurrentThread;
}

KERNEL_EXPORT
PTHREAD 
LouKeGetCurrentThreadHandle(){
    return (PTHREAD)LouKeGetCurrentThreadData();
}

LOUAPI
PGENERIC_PROCESS_DATA
LouKeGetCurrentProcessData(){
    INTEGER ProcessorID = LouKeGetCurrentProcessorNumber();
    return ProcessBlock.ProcStateBlock[ProcessorID].Schedualer.CurrentProcess;
}

LOUAPI
uint64_t GetAdvancedRegisterInterruptsStorage(){
    INTEGER ProcessorID = LouKeGetCurrentProcessorNumber();
    return ProcessBlock.ProcStateBlock[ProcessorID].Schedualer.CurrentThread->InterruptStorage;
}

void LouKeInitProceSchedTail(PGENERIC_PROCESS_DATA Process, size_t Proc){
    ProcessBlock.ProcStateBlock[Proc].Schedualer.PsmAssignProcessWorkQueueData(LouKePsmCreateProcessRing(Process)); 
}
