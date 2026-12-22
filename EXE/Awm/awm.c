#include "awm.h"

LOUSTATUS AnnyaAwmProcessStartup(HANDLE Peb){
    while(1){
        LouYeildExecution();
    }
    return STATUS_SUCCESS;
}