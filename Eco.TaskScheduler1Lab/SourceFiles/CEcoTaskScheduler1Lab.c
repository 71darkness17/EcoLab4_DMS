/*
 * <кодировка символов>
 *   Cyrillic (UTF-8 with signature) - Codepage 65001
 * </кодировка символов>
 *
 * <сводка>
 *   CEcoTaskScheduler1Lab_C761620F
 * </сводка>
 *
 * <описание>
 *   Данный исходный код описывает реализацию интерфейсов CEcoTaskScheduler1Lab_C761620F
 * </описание>
 *
 * <автор>
 *   Copyright (c) 2018 Vladimir Bashev. All rights reserved.
 * </автор>
 *
 */

#include "IEcoSystem1.h"
#include "IEcoInterfaceBus1.h"
#include "IEcoInterfaceBus1MemExt.h"
#include "CEcoTaskScheduler1Lab.h"
#include "CEcoTask1Lab.h"

extern IEcoTask1VTbl g_x81A466F4C27540B1B33D0661E5470F1BVTbl_C761620F;
extern IEcoTaskPriority1VTbl g_xE1A32355BC4C428FAF1776CFCAE2C36EVTbl_C761620F;

/* Выделяем память под один экземпляр */
CEcoTaskScheduler1Lab_C761620F g_xCEcoTaskScheduler1Lab_C761620F = {0};

/* Резервируем область под статические задачи */
#define MAX_USER_TASK_COUNT     3
#define IDLE_TASK_INDEX         3
#define TOTAL_TASK_COUNT        4
#define TASK_STACK_WORDS        4096

CEcoTask1Lab_C761620F g_xCEcoTask1List_C761620F[TOTAL_TASK_COUNT] = {0};

/* Резервируем область под стеки статических задач */
#define MAX_TOTAL_STACK_TASK_COUNT   TASK_STACK_WORDS * TOTAL_TASK_COUNT
uint64_t g_xCEcoStackTask1List_C761620F[MAX_TOTAL_STACK_TASK_COUNT] __attribute__((aligned(16))) = {0};

typedef struct CEcoTaskExceptionContext_C761620F {
    uint64_t elr;
    uint64_t spsr;
    uint8_t valid;
} CEcoTaskExceptionContext_C761620F;

static CEcoTaskExceptionContext_C761620F g_xTaskExceptionContext_C761620F[TOTAL_TASK_COUNT] = {0};

/* Контекст */
CEcoTask1Lab_C761620F * volatile g_pxCurrentTCB_C761620F = 0;
static uint64_t* g_pxBootstrapSp_C761620F = 0;

volatile uint64_t g_ulSystemTimeMs_C761620F = 0;

#define DMS_TICK_MS             10
uint64_t g_indx = 0;

extern void* setTimerIrqAddress(void (*ARMaddress)(void));

static void CEcoTaskScheduler1Lab_EnablePhysicalTimerIrq(void) {
    volatile uint32_t* pTimerControl = (volatile uint32_t*)(uint64_t)0x40000040;

    /* Route the non-secure physical timer IRQ to core 0. */
    *pTimerControl |= (1U << 1);
    __asm volatile ("DSB SY" ::: "memory");
}

static void CEcoTaskScheduler1Lab_ReloadTimer(void) {
    uint64_t freq = 0;
    uint64_t ticks = 0;

    __asm volatile ("MRS %0, CNTFRQ_EL0" : "=r"(freq));
    ticks = (freq / 1000ULL) * DMS_TICK_MS;
    __asm volatile ("MSR CNTP_TVAL_EL0, %0" :: "r"(ticks));
    __asm volatile ("MSR CNTP_CTL_EL0, %0" :: "r"(1ULL));
    __asm volatile ("ISB" ::: "memory");
}

static void CEcoTaskScheduler1Lab_IdleTask(void) {
    while (1) {
        __asm volatile ("WFI\n\t" ::: "memory");
    }
}

static void CEcoTaskScheduler1Lab_TaskExitStub(void) {
    if (g_pxCurrentTCB_C761620F != 0) {
        g_pxCurrentTCB_C761620F->m_State = ECO_TASK_STATE_UNUSED;
    }
    while (1) {
        __asm volatile ("WFI\n\t" ::: "memory");
    }
}

static CEcoTask1Lab_C761620F* CEcoTaskScheduler1Lab_SelectNextTaskDMS(void) {
    uint32_t i = 0;
    CEcoTask1Lab_C761620F* pBestTask = 0;
    uint32_t minDeadline = 0xFFFFFFFF;

    for (i = 0; i < MAX_USER_TASK_COUNT; i++) {
        CEcoTask1Lab_C761620F* pTask = &g_xCEcoTask1List_C761620F[i];
        if (pTask->m_State == ECO_TASK_STATE_READY || pTask->m_State == ECO_TASK_STATE_RUNNING) {
            if (pBestTask == 0 || pTask->m_DeadlineMs < minDeadline) {
                minDeadline = pTask->m_DeadlineMs;
                pBestTask = pTask;
            }
        }
    }

    if (pBestTask == 0) {
        pBestTask = &g_xCEcoTask1List_C761620F[IDLE_TASK_INDEX];
    }

    return pBestTask;
}

static void CEcoTaskScheduler1Lab_SwitchContextAsm(uint64_t** ppOldSp, uint64_t* pNewSp);

__asm__(
    ".text\n"
    ".align 2\n"
    ".local CEcoTaskScheduler1Lab_SwitchContextAsm\n"
    ".type CEcoTaskScheduler1Lab_SwitchContextAsm, %function\n"
    "CEcoTaskScheduler1Lab_SwitchContextAsm:\n"
    "STP X19, X20, [SP, #-16]!\n"
    "STP X21, X22, [SP, #-16]!\n"
    "STP X23, X24, [SP, #-16]!\n"
    "STP X25, X26, [SP, #-16]!\n"
    "STP X27, X28, [SP, #-16]!\n"
    "STP X29, X30, [SP, #-16]!\n"
    "MOV X2, SP\n"
    "STR X2, [X0]\n"
    "MOV SP, X1\n"
    "LDP X29, X30, [SP], #16\n"
    "LDP X27, X28, [SP], #16\n"
    "LDP X25, X26, [SP], #16\n"
    "LDP X23, X24, [SP], #16\n"
    "LDP X21, X22, [SP], #16\n"
    "LDP X19, X20, [SP], #16\n"
    "RET\n"
    ".size CEcoTaskScheduler1Lab_SwitchContextAsm, .-CEcoTaskScheduler1Lab_SwitchContextAsm\n"
);

static void CEcoTaskScheduler1Lab_TaskEntry(void) {
    CEcoTask1Lab_C761620F* pTask = g_pxCurrentTCB_C761620F;

    __asm volatile ("MSR DAIFClr, #2" ::: "memory");
    if (pTask != 0 && pTask->pfunc != 0) {
        pTask->pfunc();
    }
    CEcoTaskScheduler1Lab_TaskExitStub();
}

/*
 *
 * <сводка>
 *   Функция TaskSwitchContext
 * </сводка>
 *
 * <описание>
 *   Функция 
 * </описание>
 *
 */

/*__attribute__((naked))*/ void CEcoTaskScheduler1Lab_C761620F_TaskSwitchContext( void ) {

    uint32_t i = 0;
    CEcoTask1Lab_C761620F* pOldTask = g_pxCurrentTCB_C761620F;
    CEcoTask1Lab_C761620F* pNextTask = 0;

    g_ulSystemTimeMs_C761620F += DMS_TICK_MS;

    for (i = 0; i < MAX_USER_TASK_COUNT; i++) {
        CEcoTask1Lab_C761620F* pTask = &g_xCEcoTask1List_C761620F[i];

        if (pTask->m_State == ECO_TASK_STATE_UNUSED || pTask->m_State == ECO_TASK_STATE_SUSPENDED) {
            continue;
        }

        if ((pTask->m_State == ECO_TASK_STATE_READY || pTask->m_State == ECO_TASK_STATE_RUNNING) &&
            pTask->m_DeadlineMs != 0xFFFFFFFF &&
            g_ulSystemTimeMs_C761620F > pTask->m_AbsDeadlineMs) {
            pTask->m_DeadlineMissed = 1;
        }

        if (pTask->m_State == ECO_TASK_STATE_WAITING && g_ulSystemTimeMs_C761620F >= pTask->m_WakeTimeMs) {
            pTask->m_State = ECO_TASK_STATE_READY;
            pTask->m_DeadlineMissed = 0;

            if (pTask->m_PeriodMs > 0) {
                pTask->m_AbsDeadlineMs = g_ulSystemTimeMs_C761620F + (uint64_t)pTask->m_DeadlineMs;
                while (pTask->m_NextReleaseMs <= g_ulSystemTimeMs_C761620F) {
                    pTask->m_NextReleaseMs += (uint64_t)pTask->m_PeriodMs;
                }
            }
        }
    }

    pNextTask = CEcoTaskScheduler1Lab_SelectNextTaskDMS();

    if (pNextTask != 0 && pNextTask != pOldTask) {
        if (pOldTask != 0 && pOldTask->m_TaskId < TOTAL_TASK_COUNT) {
            CEcoTaskExceptionContext_C761620F* pOldContext =
                &g_xTaskExceptionContext_C761620F[pOldTask->m_TaskId];
            __asm volatile (
                "MRS %0, ELR_EL1\n\t"
                "MRS %1, SPSR_EL1"
                : "=r"(pOldContext->elr), "=r"(pOldContext->spsr)
                :
                : "memory"
            );
            pOldContext->valid = 1;
        }

        if (pOldTask != 0 && pOldTask->m_State == ECO_TASK_STATE_RUNNING) {
            pOldTask->m_State = ECO_TASK_STATE_READY;
        }
        pNextTask->m_State = ECO_TASK_STATE_RUNNING;
        g_pxCurrentTCB_C761620F = pNextTask;

        if (pNextTask->m_TaskId < TOTAL_TASK_COUNT) {
            CEcoTaskExceptionContext_C761620F* pNextContext =
                &g_xTaskExceptionContext_C761620F[pNextTask->m_TaskId];
            if (pNextContext->valid != 0) {
                __asm volatile (
                    "MSR ELR_EL1, %0\n\t"
                    "MSR SPSR_EL1, %1\n\t"
                    "ISB"
                    :
                    : "r"(pNextContext->elr), "r"(pNextContext->spsr)
                    : "memory"
                );
                pNextContext->valid = 0;
            }
        }

        CEcoTaskScheduler1Lab_SwitchContextAsm((uint64_t**)&pOldTask->m_sp, (uint64_t*)pNextTask->m_sp);
    }
}

/*
 *
 * <сводка>
 *   Функция TimerHandler
 * </сводка>
 *
 * <описание>
 *   Функция 
 * </описание>
 *
 */
void CEcoTaskScheduler1Lab_C761620F_TimerHandler(void) {
    CEcoTaskScheduler1Lab_ReloadTimer();
    CEcoTaskScheduler1Lab_C761620F_TaskSwitchContext();
}


/*
 *
 * <сводка>
 *   Функция QueryInterface
 * </сводка>
 *
 * <описание>
 *   Функция QueryInterface для интерфейса IEcoTaskScheduler1Lab
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_QueryInterface(/* in */ IEcoTaskScheduler1Ptr_t me, /* in */ const UGUID* riid, /* out */ void** ppv) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;

    /* Проверка указателей */
    if (me == 0 || ppv == 0) {
        return ERR_ECO_POINTER;
    }

    /* Проверка и получение запрошенного интерфейса */
    if ( IsEqualUGUID(riid, &IID_IEcoTaskScheduler1) ) {
        *ppv = &pCMe->m_pVTblIScheduler;
        pCMe->m_pVTblIScheduler->AddRef((IEcoTaskScheduler1*)pCMe);
    }
    else if ( IsEqualUGUID(riid, &IID_IEcoUnknown) ) {
        *ppv = &pCMe->m_pVTblIScheduler;
        pCMe->m_pVTblIScheduler->AddRef((IEcoTaskScheduler1*)pCMe);
    }
    else {
        *ppv = 0;
        return ERR_ECO_NOINTERFACE;
    }
    return ERR_ECO_SUCCESS;
}

/*
 *
 * <сводка>
 *   Функция AddRef
 * </сводка>
 *
 * <описание>
 *   Функция AddRef для интерфейса IEcoTaskScheduler1Lab
 * </описание>
 *
 */
static uint32_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_AddRef(/* in */ IEcoTaskScheduler1Ptr_t me) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;

    /* Проверка указателя */
    if (me == 0 ) {
        return -1;
    }

    return atomicincrement_int32_t(&pCMe->m_cRef);
}

/*
 *
 * <сводка>
 *   Функция Release
 * </сводка>
 *
 * <описание>
 *   Функция Release для интерфейса IEcoTaskScheduler1Lab
 * </описание>
 *
 */
static uint32_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_Release(/* in */ IEcoTaskScheduler1Ptr_t me) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;

    /* Проверка указателя */
    if (me == 0 ) {
        return -1;
    }

    /* Уменьшение счетчика ссылок на компонент */
    atomicdecrement_int32_t(&pCMe->m_cRef);

    /* В случае обнуления счетчика, освобождение данных экземпляра */
    if ( pCMe->m_cRef == 0 ) {
        deleteCEcoTaskScheduler1Lab_C761620F((IEcoTaskScheduler1*)pCMe);
        return 0;
    }
    return pCMe->m_cRef;
}

/*
 *
 * <сводка>
 *   Функция Init
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_Init(/*in*/IEcoTaskScheduler1Ptr_t me, /*in*/ IEcoInterfaceBus1Ptr_t pIBus) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 || pIBus == 0) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция InitWith
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_InitWith(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ IEcoInterfaceBus1Ptr_t pIBus, /*in*/ voidptr_t heapStartAddress, /*in*/ uint32_t size) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;

    /* Проверка указателей */
    if (me == 0 || pIBus == 0) {
        return -1;
    }

    /* Инициализация данных */
    pCMe->m_pTaskList = g_xCEcoTask1List_C761620F;
    pCMe->m_pIBus = pIBus;

    return 0;
}

static void CEcoTaskScheduler1Lab_InitTaskStack(uint32_t indx) {
    CEcoTask1Lab_C761620F* pTask = &g_xCEcoTask1List_C761620F[indx];
    uint64_t* pxTopOfStack = &g_xCEcoStackTask1List_C761620F[(indx + 1) * TASK_STACK_WORDS];

    g_xTaskExceptionContext_C761620F[indx].valid = 0;
    pxTopOfStack = (uint64_t*)((uint64_t)pxTopOfStack & ~0xFULL);

    *(--pxTopOfStack) = 0; /* X20 */
    *(--pxTopOfStack) = 0; /* X19 */
    *(--pxTopOfStack) = 0; /* X22 */
    *(--pxTopOfStack) = 0; /* X21 */
    *(--pxTopOfStack) = 0; /* X24 */
    *(--pxTopOfStack) = 0; /* X23 */
    *(--pxTopOfStack) = 0; /* X26 */
    *(--pxTopOfStack) = 0; /* X25 */
    *(--pxTopOfStack) = 0; /* X28 */
    *(--pxTopOfStack) = 0; /* X27 */
    *(--pxTopOfStack) = (uint64_t)CEcoTaskScheduler1Lab_TaskEntry; /* X30 */
    *(--pxTopOfStack) = 0; /* X29 */

    pTask->m_sp = (volatile byte_t*)pxTopOfStack;
}

/*
 *
 * <сводка>
 *   Функция NewTask
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_NewTask(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ voidptr_t address, /*in*/ voidptr_t data, /*in*/ uint32_t stackSize, /* out */ IEcoTask1** ppITask) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/
    int32_t indx = 0;
    int32_t reg = 30;
    uint64_t* pxTopOfStack = 0;

    /* Проверка указателей */
    if (me == 0 || address == 0 || ppITask == 0) {
        return -1;
    }

    /* Проверяем указатель пула статических задач */
    for (indx = 0; indx < MAX_USER_TASK_COUNT; indx++) {
        if (g_xCEcoTask1List_C761620F[indx].m_State == ECO_TASK_STATE_UNUSED) {
            CEcoTask1Lab_C761620F* pTask = &g_xCEcoTask1List_C761620F[indx];

            pTask->m_pVTblITask = &g_x81A466F4C27540B1B33D0661E5470F1BVTbl_C761620F;
            pTask->m_pVTblITaskPriority = &g_xE1A32355BC4C428FAF1776CFCAE2C36EVTbl_C761620F;
            pTask->m_cRef = 1;
            pTask->pfunc = (void (*)(void))address;
            pTask->m_pData = data;
            pTask->m_DeadlineMs = 0xFFFFFFFF;
            pTask->m_PeriodMs = 0;
            pTask->m_NextReleaseMs = 0;
            pTask->m_AbsDeadlineMs = 0xFFFFFFFF;
            pTask->m_WakeTimeMs = 0;
            pTask->m_TaskId = (uint16_t)indx;
            pTask->m_DeadlineMissed = 0;
            pTask->m_State = ECO_TASK_STATE_READY;

            CEcoTaskScheduler1Lab_InitTaskStack(indx);

            *ppITask = (IEcoTask1*)&pTask->m_pVTblITask;
            return 0;
        }
    }
    return -1;
}

/*
 *
 * <сводка>
 *   Функция DeleteTask
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_DeleteTask(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ uint16_t taskId) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция SuspendTask
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_SuspendTask(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ uint16_t taskId) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция ResumeTask
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_ResumeTask(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ uint16_t taskId) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция RegisterInterrupt
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_RegisterInterrupt(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ uint16_t number, /*in*/ voidptr_t handlerAddress, /*in*/ int32_t flag) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция UnRegisterInterrupt
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_UnRegisterInterrupt(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ uint16_t number) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция Start
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_Start(/*in*/ IEcoTaskScheduler1Ptr_t me) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;
    CEcoTask1Lab_C761620F* pIdle = &g_xCEcoTask1List_C761620F[IDLE_TASK_INDEX];
    CEcoTask1Lab_C761620F* pFirstTask = 0;


    /* Проверка указателей */
    if (me == 0) {
        return -1;
    }

    pIdle->m_pVTblITask = &g_x81A466F4C27540B1B33D0661E5470F1BVTbl_C761620F;
    pIdle->m_pVTblITaskPriority = &g_xE1A32355BC4C428FAF1776CFCAE2C36EVTbl_C761620F;
    pIdle->m_cRef = 1;
    pIdle->pfunc = CEcoTaskScheduler1Lab_IdleTask;
    pIdle->m_DeadlineMs = 0xFFFFFFFF;
    pIdle->m_State = ECO_TASK_STATE_READY;
    pIdle->m_TaskId = IDLE_TASK_INDEX;
    CEcoTaskScheduler1Lab_InitTaskStack(IDLE_TASK_INDEX);

    g_ulSystemTimeMs_C761620F = 0;
    pFirstTask = CEcoTaskScheduler1Lab_SelectNextTaskDMS();
    pFirstTask->m_State = ECO_TASK_STATE_RUNNING;
    g_pxCurrentTCB_C761620F = pFirstTask;

    __asm volatile ("MSR DAIFSet, #2" ::: "memory");
    setTimerIrqAddress(CEcoTaskScheduler1Lab_C761620F_TimerHandler);
    CEcoTaskScheduler1Lab_EnablePhysicalTimerIrq();
    CEcoTaskScheduler1Lab_ReloadTimer();

    CEcoTaskScheduler1Lab_SwitchContextAsm(&g_pxBootstrapSp_C761620F, (uint64_t*)pFirstTask->m_sp);

    return 0;
}

/*
 *
 * <сводка>
 *   Функция Stop
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_Stop(/*in*/ struct IEcoTaskScheduler1* me) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция Init
 * </сводка>
 *
 * <описание>
 *   Функция инициализации экземпляра
 * </описание>
 *
 */
int16_t ECOCALLMETHOD initCEcoTaskScheduler1Lab_C761620F(/*in*/ IEcoTaskScheduler1Ptr_t me, /* in */ struct IEcoUnknown *pIUnkSystem) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/* Create Virtual Table IEcoTaskScheduler1Lab */
IEcoTaskScheduler1VTbl g_x155C975395654F85B9AA27D5F377A79EVTbl_C761620F = {
    CEcoTaskScheduler1Lab_C761620F_QueryInterface,
    CEcoTaskScheduler1Lab_C761620F_AddRef,
    CEcoTaskScheduler1Lab_C761620F_Release,
    CEcoTaskScheduler1Lab_C761620F_Init,
    CEcoTaskScheduler1Lab_C761620F_InitWith,
    CEcoTaskScheduler1Lab_C761620F_NewTask,
    CEcoTaskScheduler1Lab_C761620F_DeleteTask,
    CEcoTaskScheduler1Lab_C761620F_SuspendTask,
    CEcoTaskScheduler1Lab_C761620F_ResumeTask,
    CEcoTaskScheduler1Lab_C761620F_RegisterInterrupt,
    CEcoTaskScheduler1Lab_C761620F_UnRegisterInterrupt,
    CEcoTaskScheduler1Lab_C761620F_Start,
    CEcoTaskScheduler1Lab_C761620F_Stop
};

/*
 *
 * <сводка>
 *   Функция Create
 * </сводка>
 *
 * <описание>
 *   Функция создания экземпляра
 * </описание>
 *
 */
int16_t ECOCALLMETHOD createCEcoTaskScheduler1Lab_C761620F(/* in */ IEcoUnknown* pIUnkSystem, /* in */ IEcoUnknown* pIUnkOuter, /* out */ IEcoTaskScheduler1Ptr_t* ppITaskScheduler) {
    int16_t result = -1;
    CEcoTaskScheduler1Lab_C761620F* pCMe = 0;

    /* Проверка указателей */
    if (ppITaskScheduler == 0) {
        return result;
    }

    /* Получение указателя на структуру компонента расположенной в области инициализированных данных */
    pCMe = &g_xCEcoTaskScheduler1Lab_C761620F;

    if (pCMe->m_cRef == 0) {
        /* Установка счетчика ссылок на компонент */
        pCMe->m_cRef = 1;

        /* Создание таблицы функций интерфейса IEcoTaskScheduler1 */
        pCMe->m_pVTblIScheduler = &g_x155C975395654F85B9AA27D5F377A79EVTbl_C761620F;

        result = 0;
    }

    /* Возврат указателя на интерфейс */
    *ppITaskScheduler = (IEcoTaskScheduler1*)pCMe;

    return result;
}

/*
 *
 * <сводка>
 *   Функция Delete
 * </сводка>
 *
 * <описание>
 *   Функция освобождения экземпляра
 * </описание>
 *
 */
void ECOCALLMETHOD deleteCEcoTaskScheduler1Lab_C761620F(/* in */ IEcoTaskScheduler1Ptr_t pITaskScheduler) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)pITaskScheduler;*/

}
