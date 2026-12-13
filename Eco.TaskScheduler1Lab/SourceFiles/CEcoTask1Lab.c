/*
 * <кодировка символов>
 *   Cyrillic (Windows) - Codepage 1251
 * </кодировка символов>
 *
 * <сводка>
 *   CEcoTask1Lab
 * </сводка>
 *
 * <описание>
 *   Данный исходный код описывает реализацию интерфейсов CEcoTask1Lab
 * </описание>
 *
 * <автор>
 *   Copyright (c) 2018 Vladimir Bashev. All rights reserved.
 * </автор>
 *
 */

#include "IEcoSystem1.h"
#include "CEcoTask1Lab.h"

extern volatile uint64_t g_ulSystemTimeMs_C761620F;

#define TASK_FROM_ITASK(me) \
    ((CEcoTask1Lab_C761620F*)((byte_t*)(me) - __builtin_offsetof(CEcoTask1Lab_C761620F, m_pVTblITask)))

#define TASK_FROM_IPRIORITY(me) \
    ((CEcoTask1Lab_C761620F*)((byte_t*)(me) - __builtin_offsetof(CEcoTask1Lab_C761620F, m_pVTblITaskPriority)))

/*
 *
 * <сводка>
 *   Функция QueryInterface
 * </сводка>
 *
 * <описание>
 *   Функция QueryInterface для интерфейса IEcoTask1Lab
 * </описание>
 *
 */
int16_t ECOCALLMETHOD CEcoTask1Lab_C761620F_QueryInterface(/* in */ IEcoTask1Ptr_t me, /* in */ const UGUID* riid, /* out */ voidptr_t* ppv) {
    CEcoTask1Lab_C761620F* pCMe = 0;

    /* Проверка указателей */
    if (me == 0 || riid == 0 || ppv == 0) {
        return -1;
    }
    pCMe = TASK_FROM_ITASK(me);

    /* Проверка и получение запрошенного интерфейса */
    if ( IsEqualUGUID(riid, &IID_IEcoTask1) ) {
        *ppv = &pCMe->m_pVTblITask;
        pCMe->m_pVTblITask->AddRef((IEcoTask1*)&pCMe->m_pVTblITask);
    }
    else if ( IsEqualUGUID(riid, &IID_IEcoUnknown) ) {
        *ppv = &pCMe->m_pVTblITask;
        pCMe->m_pVTblITask->AddRef((IEcoTask1*)&pCMe->m_pVTblITask);
    }
    else if (IsEqualUGUID(riid, &IID_IEcoTaskPriority1)) {
        *ppv = &pCMe->m_pVTblITaskPriority;
        pCMe->m_pVTblITaskPriority->AddRef((IEcoTaskPriority1*)&pCMe->m_pVTblITaskPriority);
    }
    else {
        *ppv = 0;
        return -1;
    }
    return 0;
}

/*
 *
 * <сводка>
 *   Функция AddRef
 * </сводка>
 *
 * <описание>
 *   Функция AddRef для интерфейса IEcoTask1Lab
 * </описание>
 *
 */
uint32_t ECOCALLMETHOD CEcoTask1Lab_C761620F_AddRef(/* in */ IEcoTask1Ptr_t me) {
    CEcoTask1Lab_C761620F* pCMe = 0;

    /* Проверка указателя */
    if (me == 0 ) {
        return -1;
    }
    pCMe = TASK_FROM_ITASK(me);

    return ++pCMe->m_cRef;
}

/*
 *
 * <сводка>
 *   Функция Release
 * </сводка>
 *
 * <описание>
 *   Функция Release для интерфейса IEcoTask1Lab
 * </описание>
 *
 */
uint32_t ECOCALLMETHOD CEcoTask1Lab_C761620F_Release(/* in */ IEcoTask1Ptr_t me) {
    CEcoTask1Lab_C761620F* pCMe = 0;

    /* Проверка указателя */
    if (me == 0 ) {
        return -1;
    }
    pCMe = TASK_FROM_ITASK(me);

    /* Уменьшение счетчика ссылок на компонент */
    --pCMe->m_cRef;

    /* В случае обнуления счетчика, освобождение данных экземпляра */
    if ( pCMe->m_cRef == 0 ) {
        return 0;
    }
    return pCMe->m_cRef;
}

/*
 *
 * <сводка>
 *   Функция Delay
 * </сводка>
 *
 * <описание>
 *   Функция Sleep для интерфейса IEcoTask1Lab
 * </описание>
 *
 */
int16_t ECOCALLMETHOD CEcoTask1Lab_C761620F_Delay(/*in*/ IEcoTask1Ptr_t me, /*in*/ double_t milliseconds) {
    /* Проверка указателя */
    if (me == 0 ) {
        return -1;
    }

    CEcoTask1Lab_C761620F* pCMe = TASK_FROM_ITASK(me);

    if (milliseconds > 0) {
        pCMe->m_WakeTimeMs = g_ulSystemTimeMs_C761620F + (uint64_t)milliseconds;
        pCMe->m_State = ECO_TASK_STATE_WAITING;

        /* Ждём прерывания таймера, которое заберёт процессор у спящей задачи */
        while (pCMe->m_State == ECO_TASK_STATE_WAITING) {
            __asm volatile ("WFI\n\t" ::: "memory");
        }
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция Yield
 * </сводка>
 *
 * <описание>
 *   Функция Sleep для интерфейса IEcoTask1Lab
 * </описание>
 *
 */
int16_t ECOCALLMETHOD CEcoTask1Lab_C761620F_Yield(/*in*/ IEcoTask1Ptr_t me) {
    /* Проверка указателя */
    if (me == 0 ) {
        return -1;
    }

    CEcoTask1Lab_C761620F* pCMe = TASK_FROM_ITASK(me);

    if (pCMe->m_State == ECO_TASK_STATE_RUNNING) {
        pCMe->m_State = ECO_TASK_STATE_READY;
    }
    __asm volatile ("WFI\n\t" ::: "memory");

    return 0;
}


/* Create Virtual Table IEcoTask1 */
IEcoTask1VTbl g_x81A466F4C27540B1B33D0661E5470F1BVTbl_C761620F = {
    CEcoTask1Lab_C761620F_QueryInterface,
    CEcoTask1Lab_C761620F_AddRef,
    CEcoTask1Lab_C761620F_Release,
    CEcoTask1Lab_C761620F_Delay,
    CEcoTask1Lab_C761620F_Yield
};

static int16_t ECOCALLMETHOD CEcoTask1Lab_Priority_QueryInterface(/* in */ IEcoTaskPriority1Ptr_t me, /* in */ const UGUID* riid, /* out */ voidptr_t* ppv) {
    CEcoTask1Lab_C761620F* pCMe = 0;

    if (me == 0 || ppv == 0) {
        return ERR_ECO_POINTER;
    }

    pCMe = TASK_FROM_IPRIORITY(me);
    return CEcoTask1Lab_C761620F_QueryInterface((IEcoTask1Ptr_t)&pCMe->m_pVTblITask, riid, ppv);
}

static uint32_t ECOCALLMETHOD CEcoTask1Lab_Priority_AddRef(/* in */ IEcoTaskPriority1Ptr_t me) {
    CEcoTask1Lab_C761620F* pCMe = 0;

    if (me == 0) {
        return -1;
    }

    pCMe = TASK_FROM_IPRIORITY(me);
    return ++pCMe->m_cRef;
}

static uint32_t ECOCALLMETHOD CEcoTask1Lab_Priority_Release(/* in */ IEcoTaskPriority1Ptr_t me) {
    CEcoTask1Lab_C761620F* pCMe = 0;

    if (me == 0) {
        return -1;
    }

    pCMe = TASK_FROM_IPRIORITY(me);
    --pCMe->m_cRef;

    if (pCMe->m_cRef == 0) {
        return 0;
    }
    return pCMe->m_cRef;
}

static int16_t ECOCALLMETHOD CEcoTask1Lab_Priority_SetDeadline(/* in */ IEcoTaskPriority1Ptr_t me, /* in */ uint32_t deadlineMs) {
    CEcoTask1Lab_C761620F* pCMe = 0;

    if (me == 0) {
        return -1;
    }

    pCMe = TASK_FROM_IPRIORITY(me);
    pCMe->m_DeadlineMs = deadlineMs;
    pCMe->m_AbsDeadlineMs = g_ulSystemTimeMs_C761620F + (uint64_t)deadlineMs;

    return 0;
}

static int16_t ECOCALLMETHOD CEcoTask1Lab_Priority_GetDeadline(/* in */ IEcoTaskPriority1Ptr_t me, /* out */ uint32_t* pDeadlineMs) {
    CEcoTask1Lab_C761620F* pCMe = 0;

    if (me == 0 || pDeadlineMs == 0) {
        return -1;
    }

    pCMe = TASK_FROM_IPRIORITY(me);
    *pDeadlineMs = pCMe->m_DeadlineMs;

    return 0;
}

static int16_t ECOCALLMETHOD CEcoTask1Lab_Priority_SetPeriod(/* in */ IEcoTaskPriority1Ptr_t me, /* in */ uint32_t periodMs) {
    CEcoTask1Lab_C761620F* pCMe = 0;

    if (me == 0) {
        return -1;
    }

    pCMe = TASK_FROM_IPRIORITY(me);
    pCMe->m_PeriodMs = periodMs;
    pCMe->m_NextReleaseMs = g_ulSystemTimeMs_C761620F + (uint64_t)periodMs;

    return 0;
}

static int16_t ECOCALLMETHOD CEcoTask1Lab_Priority_GetPeriod(/* in */ IEcoTaskPriority1Ptr_t me, /* out */ uint32_t* pPeriodMs) {
    CEcoTask1Lab_C761620F* pCMe = 0;

    if (me == 0 || pPeriodMs == 0) {
        return -1;
    }

    pCMe = TASK_FROM_IPRIORITY(me);
    *pPeriodMs = pCMe->m_PeriodMs;

    return 0;
}

IEcoTaskPriority1VTbl g_xE1A32355BC4C428FAF1776CFCAE2C36EVTbl_C761620F = {
    CEcoTask1Lab_Priority_QueryInterface,
    CEcoTask1Lab_Priority_AddRef,
    CEcoTask1Lab_Priority_Release,
    CEcoTask1Lab_Priority_SetDeadline,
    CEcoTask1Lab_Priority_GetDeadline,
    CEcoTask1Lab_Priority_SetPeriod,
    CEcoTask1Lab_Priority_GetPeriod
};
