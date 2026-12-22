#ifndef _EVENTS_H
#define _EVENTS_H

#ifdef __cplusplus
extern "C"{
#endif

#include <kernel/LouQs.h>

typedef struct _LOUSINE_EVENT_OBJECT{
    mutex_t             EventFenceLock;
    mutex_t             AntiToctouLock;
    SIZE                Wait;
    PTHREAD             Waitor;
    PLOUQ_WORK_QUEUE    OptionalWakeQueue;
    LOUQ_WORK           WakeupWork;
    ATOMIC_BOOLEAN      IgnoreEvent;
    ATOMIC_BOOLEAN      EventDone;
}LOUSINE_EVENT_OBJECT, * PLOUSINE_EVENT_OBJECT;

#ifndef _USER_MODE_CODE_

KERNEL_EXPORT 
LOUSTATUS 
LouKeInitializeEventObject(
    PLOUSINE_EVENT_OBJECT   EventObject,
    SIZE                    Wait,
    PLOUQ_WORK_QUEUE        OptionalWakeQueue
);

KERNEL_EXPORT
LOUSTATUS
LouKeFenceEventObject(
    PLOUSINE_EVENT_OBJECT   EventObject
);

KERNEL_EXPORT
LOUSTATUS
LouKeSignalEventObject(
    PLOUSINE_EVENT_OBJECT   EventObject
);

KERNEL_EXPORT 
LOUSTATUS
LouKeDeInitializeEventObject(
    PLOUSINE_EVENT_OBJECT   EventObject
);

#else


#endif
#ifdef __cplusplus
}
#endif
#endif