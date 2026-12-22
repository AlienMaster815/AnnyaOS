#ifndef _LOUQS_H
#define _LOUQS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <cstdint.h>
#include <cstdlib.h>
#include <kernel/loustatus.h>
#include <Time.h>
#include <kernel/threads.h>
#include <string.h>

struct _LOUQ_WORK;

typedef struct _DELAYED_FUNCTION{
    LOUSTATUS         (*DelayedFunction)(void* Data);
    void*               WorkData;
}DELAYED_FUNCTION, * PDELAYED_FUNCTION;

typedef struct  _LOUQ{
    ListHeader                  Peers;
    spinlock_t                  LOUQLock;
    mutex_t                     LouQtex;
    LOUSTATUS                   Status;
    ATOMIC_BOOLEAN              InQueue;
    ATOMIC_BOOLEAN              FinishedQueue;
    struct _LOUQ_COMPLETION*    Completion;
}LOUQ, * PLOUQ;

typedef struct _LOUQ_WORK{
    LOUQ                QueueObject;
    BOOLEAN             Free;
    PVOID               Data;//TODO change to ATOMIC64
    DELAYED_FUNCTION    Work;
}LOUQ_WORK, * PLOUQ_WORK;


typedef struct _LOUQ_WORK_QUEUE{
    ListHeader          Peers;
    spinlock_t          AddLock;
    string              QueueName;
    ListHeader          QueuedWork;
    UINT8               QueuePriority;
    PTHREAD             QueueThread;
    ATOMIC_BOOLEAN      QueueRunning;
}LOUQ_WORK_QUEUE, * PLOUQ_WORK_QUEUE;

typedef struct _LOUQ_WAIT_QUEUE{
    ListHeader          Peers;

}LOUQ_WAIT_QUEUE, * PLOUQ_WAIT_QUEUE;

typedef struct _LOUQ_DELAYED_WORK{
    ListHeader          Peers;
    
}LOUQ_DELAYED_WORK, * PLOUQ_DELAYED_WORK;

typedef struct _LOUQ_COMPLETION{
    ListHeader          Peers;
    ATOMIC_BOOLEAN      Completed;
    PLOUQ               QueueObject;
}LOUQ_COMPLETION, * PLOUQ_COMPLETION;

static inline void LouKeLouQInitializeWork(PLOUQ_WORK Work, LOUSTATUS(*Function)(void*), PVOID Data){
    Work->Work.DelayedFunction = Function;
    Work->Work.WorkData = Data;
    LouKeMemoryBarrier();
}

#ifndef _USER_MODE_CODE_

KERNEL_EXPORT LOUSTATUS LouKeQueueWork(PLOUQ_WORK WorkItem);
KERNEL_EXPORT LOUSTATUS LouKeQueueDelayedWork(string QueueName, PLOUQ_WORK WorkItem, PTIME_T Delay);
KERNEL_EXPORT LOUSTATUS LouKeQueueTimedWork(string QueueName, PLOUQ_WORK WorkItem, PTIME_T Delay);

KERNEL_EXPORT LOUSTATUS LouKeWaitForCompletionTimeout(PLOUQ_COMPLETION Completion, SIZE Hz);

KERNEL_EXPORT 
LOUSTATUS 
LouKeQueueInterruptWork(
    DELAYED_FUNCTION    Work
);

KERNEL_EXPORT
LOUSTATUS LouKeCreateWorkQueue(
    PLOUQ_WORK_QUEUE*   OutQueue,
    UINT8               QueuePriority,
    string              QueueName
);

KERNEL_EXPORT
void 
LouKeFlushWork(
    PLOUQ_WORK  WorkItem
);

KERNEL_EXPORT
LOUSTATUS 
LouKeWqQueueWork(
    PLOUQ_WORK_QUEUE    WorkQueue,
    PLOUQ_WORK          WorkItem
);

KERNEL_EXPORT
LOUSTATUS 
LouKeWaitForWorkQueue(
    PLOUQ_WORK_QUEUE WorkQueue
);

#endif
#ifdef __cplusplus
}
#endif
#endif 