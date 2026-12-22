#ifndef _LIST_MANAGEMENT_H
#define _LIST_MANAGEMENT_H

#define CONTAINER_OF(ptr, type, field_name) ((type *)(((char *)ptr) - offsetof(type, field_name)))
#define OFFSET_OF(Type, Field) offsetof(Type, Field)

#include <stdbool.h>
#include <kernel/threads.h>

#ifdef __cplusplus
extern "C" { 
#endif

typedef struct _LIST_LINK{
    struct _LIST_LINK*  FLink;
    struct _LIST_LINK*  BLink;
}LIST_LINK, * PLIST_LINK;

typedef struct _LIST_OBJECT{
    mutex_t     Lock;
    LIST_LINK   Head;
    bool        Initialized;
}LIST_OBJECT, * PLIST_OBJECT;

typedef bool (*LIST_SEARCH_FUNC)(PLIST_LINK Link, void* Params); 

#define ListMemberIsNotNull(Item, Member) ((Item) != NULL)
#define ListMemberIsNull(Item, Member)    ((Item) == NULL)

#define ListItemToType(Header, Type, Member) \
    ((Type*)(UINTPTR)(CONTAINER_OF((Header), Type, Member)))

#define LListItemToType(Header, Type, Member) \
    ListItemToType((Header), Type, Member)

#define ListItemToTypeOrNull(Header, Type, Member) \
    ((Type*)(UINTPTR)((Header) ? CONTAINER_OF((Header), Type, Member) : 0x00))

#define LListItemToTypeOrNull(Header, Type, Member) \
    ListItemToTypeOrNull(((Header)->Member.NextHeader), Type, Member)

#define LListCurrentItemToTypeOrNull(Header, Type, Member) \
    ListItemToTypeOrNull((&(Header)->Member), Type, Member)


#define ForEachListItem(Position, Node) \
    for((Position) = (Node); (Position); (Position) = (PListHeader)LouKeGetAtomic64FromUint64((atomic64_t*)&(Position)->NextHeader))

#define ForEachLListItem(Position, Node) \
    for((Position) = (Node); (Position); (Position) = (Position)->NextHeader)

#define ForEachListEntry(Position, Node, Member) \
    for((Position) = ListItemToTypeOrNull(((Node)->NextHeader), typeof(*(Position)), Member); \
        ListMemberIsNotNull((Position), Member); \
        (Position) = ListItemToTypeOrNull((Position)->Member.NextHeader, typeof(*(Position)), Member))

#define ForEachListEntryBackwards(Position, Node, Member) \
    for((Position) = ListItemToTypeOrNull(((Node)->NextHeader), typeof(*(Position)), Member); \
        ListMemberIsNotNull((Position), Member); \
        (Position) = ListItemToTypeOrNull((Position)->Member.NextHeader, typeof(*(Position)), Member)){} \
    for((Position) = ListItemToTypeOrNull(((Node)->LastHeader), typeof(*(Position)), Member); \
        ListMemberIsNotNull((Position), Member); \
        (Position) = ListItemToTypeOrNull((Position)->Member.LastHeader, typeof(*(Position)), Member))


#define ForEachListEntrySafe(Position, N, Node, Member) \
    for((Position) = ListItemToTypeOrNull(((Node)->NextHeader), typeof(*(Position)), Member); \
        ListMemberIsNotNull((Position), Member) && ((N) = ListItemToTypeOrNull((Position)->Member.NextHeader, typeof(*(N)), Member), true); \
        (Position) = (N))

#define ForEachLListEntry(Position, Node, Member) \
    for((Position) = ListItemToTypeOrNull((PVOID)LouKeGetAtomic64FromUint64((atomic64_t*)&(Node)->NextHeader), typeof(*(Position)), Member); \
        ListMemberIsNotNull((Position), Member); \
        (Position) = ListItemToTypeOrNull((PVOID)LouKeGetAtomic64FromUint64((atomic64_t*)&(Position)->Member.NextHeader), typeof(*(Position)), Member))

#define ForEachLListEntrySafe(Position, N, Node, Member) \
    for((Position) = ListItemToTypeOrNull((PVOID)LouKeGetAtomic64FromUint64((atomic64_t*)&(Node)->NextHeader), typeof(*(Position)), Member); \
        ListMemberIsNotNull((Position), Member) && ((N) = ListItemToTypeOrNull((PVOID)LouKeGetAtomic64FromUint64((atomic64_t*)&(Position)->Member.NextHeader), typeof(*(N)), Member), true); \
        (Position) = (N))

static inline void LouKeListAddTail(PListHeader Tail, PListHeader Header){
    while(Header->NextHeader){
        Header = Header->NextHeader;
    }
    Header->NextHeader = Tail;
    Tail->LastHeader = Header;
}

static inline void LouKeLListAddTail(PListHeader Tail, PListHeader Header){
    #ifdef __x86_64__
    while(LouKeGetAtomic64FromUint64((atomic64_t*)&Header->NextHeader)){
        Header = (PListHeader)LouKeGetAtomic64FromUint64((atomic64_t*)&Header->NextHeader);
    }

    LouKeSetAtomic64FromUint64((atomic64_t*)&Header->NextHeader, (UINT64)(UINTPTR)Tail);
    LouKeSetAtomic64FromUint64((atomic64_t*)&Tail->LastHeader, (UINT64)(UINTPTR)Header);

    #else 
    while(LouKeGetAtomic32FromUint32((atomic_t*)&Header->NextHeader)){
        Header = (PListHeader)LouKeGetAtomic32FromUint32((atomic_t*)&Header->NextHeader);
    }
    
    LouKeSetAtomic32FromUint32((atomic_t*)&Header->NextHeader, (UINT32)(UINTPTR)Tail);
    LouKeSetAtomic32FromUint32((atomic_t*)&Tail->LastHeader, (UINT32)(UINTPTR)Header);
    #endif

}


static inline BOOLEAN LouKeListIsHead(PListHeader List, PListHeader Head){
    return List == Head;
}

#define LouKeListEntryIsHead(Position, Head, Member) \
    LouKeListIsHead(&Position->Member, (Head))

#define LouKeListNextEntry(Position, Member)

#define ForEachListEntryFrom(Position, Head, Member) \
    for(;!LouKeListEntryIsHead(Position, Head, Member); Position = ListItemToType((Position)->Member.NextHeader, typeof(*(Position)), Member)) \

static inline void LouKeLListDeleteItem(PListHeader Item){

    #ifdef __x86_64__

    PListHeader LastHeader = (PListHeader)(UINT64)LouKeGetAtomic64FromUint64((atomic64_t*)&Item->LastHeader);
    PListHeader NextHeader = (PListHeader)(UINT64)LouKeGetAtomic64FromUint64((atomic64_t*)&Item->NextHeader);
    if(LastHeader){
        LouKeSetAtomic64FromUint64((atomic64_t*)&LastHeader->NextHeader, (int64_t)(UINT64)(UINTPTR)NextHeader);
    }
    if(NextHeader){
        LouKeSetAtomic64FromUint64((atomic64_t*)&NextHeader->LastHeader, (int64_t)(UINT64)(UINTPTR)LastHeader);
    }

    LouKeSetAtomic64FromUint64((atomic64_t*)&Item->LastHeader, 0x00);
    LouKeSetAtomic64FromUint64((atomic64_t*)&Item->NextHeader, 0x00);

    #else 

    PListHeader LastHeader = (PListHeader)(UINT32)LouKeGetAtomic32FromUint32((atomic_t*)&Item->LastHeader);
    PListHeader NextHeader = (PListHeader)(UINT32)LouKeGetAtomic32FromUint32((atomic_t*)&Item->NextHeader);
    if(LastHeader){
        LouKeSetAtomic32FromUint32((atomic_t*)&LastHeader->NextHeader, (int32_t)(UINT32)(UINTPTR)NextHeader);
    }
    if(NextHeader){
        LouKeSetAtomic32FromUint32((atomic_t*)&NextHeader->LastHeader, (int32_t)(UINT32)(UINTPTR)LastHeader);
    }

    LouKeSetAtomic32FromUint32((atomic64_t*)&Item->LastHeader, 0x00);
    LouKeSetAtomic32FromUint32((atomic64_t*)&Item->NextHeader, 0x00);

    #endif
}

static inline void LouKeLListDeleteAll(PListHeader Head){
    #ifdef __x86_64__
    LouKeSetAtomic64FromUint64((atomic64_t*)&Head->NextHeader, (int64_t)(UINT64)(UINTPTR)0);
    LouKeSetAtomic64FromUint64((atomic64_t*)&Head->LastHeader, (int64_t)(UINT64)(UINTPTR)0);
    #else
    LouKeSetAtomic32FromUint32((atomic_t*)&Head->NextHeader, (int32_t)(UINT32)(UINTPTR)0);
    LouKeSetAtomic32FromUint32((atomic_t*)&Head->LastHeader, (int32_t)(UINT32)(UINTPTR)0);
    #endif
}


static inline void LouKeListDeleteItem(PListHeader Item){
    PListHeader LastHeader = Item->LastHeader;
    PListHeader NextHeader = Item->NextHeader;
    if(LastHeader){
        LastHeader->NextHeader = NextHeader;
    }
    if(NextHeader){
        NextHeader->LastHeader = LastHeader;
    }
    Item->NextHeader = 0x00;
    Item->LastHeader = 0x00;
}

static inline void LouKeListDeleteAll(PListHeader Head){
    Head->NextHeader = 0;
    Head->LastHeader = 0;
}

static inline void LouKeListInsertInFront(
    PListHeader Item, 
    PListHeader LastItem
){
    PListHeader NextItem = 0;
    if(LastItem){
        NextItem = LastItem->NextHeader;
    }
    Item->NextHeader = NextItem;
    if(NextItem){
        NextItem->LastHeader = Item;
    }
    Item->LastHeader = LastItem;
}

static inline void LouKeListMoveToTail(PListHeader Item, PListHeader Head){
    LouKeListDeleteItem(Item);
    LouKeListAddTail(Item, Head);
}

static inline bool LouKeListItemInList(PListHeader Item){
    return (Item->NextHeader || Item->LastHeader);
}

void  LouKeLinkObjectToListHead(PLIST_OBJECT ListObject, PLIST_LINK Link);
void  LouKeLinkObjectToListTail(PLIST_OBJECT ListObject, PLIST_LINK Link);
void  LouKeUnlinkObjectFromList(PLIST_OBJECT ListObject, PLIST_LINK Link);
void* LouKeLinkGetMemberWithFunction(PLIST_OBJECT ListObject, LIST_SEARCH_FUNC Func, void* Param);

#define LouKeListIsEmpty(Node) ((Node)->NextHeader == 0x00)

static inline void INITIALIZE_LIST_HEADER(PListHeader Head){
    Head->NextHeader = 0x00; 
    Head->LastHeader = 0x00;
}

static inline void LouKeListDeleteInitialize(
    PListHeader Item
){
    LouKeListDeleteItem(Item);
    INITIALIZE_LIST_HEADER(Item);
}

static inline void LouKeListAddEx(
    PListHeader     New,
    PListHeader     Previous,
    PListHeader     Next
){
    Next->LastHeader = Previous;
    New->NextHeader = Next;
    New->LastHeader = Previous;
    Previous->NextHeader = Next;
}

static inline void LouKeListAdd(
    PListHeader New, 
    PListHeader Head
){
    LouKeListAddEx(New, Head, Head->NextHeader);
}

#define ForEachIf(Condition) if(!(Condition)){} else

#ifdef __cplusplus
}
#endif
#endif