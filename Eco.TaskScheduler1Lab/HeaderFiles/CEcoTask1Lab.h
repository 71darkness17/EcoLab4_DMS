/*
 * <кодировка символов>
 *   Cyrillic (UTF-8 with signature) - Codepage 65001
 * </кодировка символов>
 *
 * <сводка>
 *   CEcoTask1Lab
 * </сводка>
 *
 * <описание>
 *   Данный заголовок описывает реализацию компонента CEcoTask1Lab
 * </описание>
 *
 * <автор>
 *   Copyright (c) 2018 Vladimir Bashev. All rights reserved.
 * </автор>
 *
 */

#ifndef __C_ECO_TASK_1_LAB_H__
#define __C_ECO_TASK_1_LAB_H__

#include "IEcoTaskScheduler1.h"
#include "IEcoTaskPriority1.h"
#include "IEcoSystem1.h"

typedef enum EcoTaskState_C761620F {
    ECO_TASK_STATE_UNUSED = 0,
    ECO_TASK_STATE_READY = 1,
    ECO_TASK_STATE_RUNNING = 2,
    ECO_TASK_STATE_WAITING = 3,
    ECO_TASK_STATE_SUSPENDED = 4
} EcoTaskState_C761620F;

/* Определение структуры задачи */
typedef struct CEcoTask1Lab_C761620F {

    volatile byte_t* m_sp;

    /* Таблица функций интерфейса IEcoTask1 */
    IEcoTask1VTbl* m_pVTblITask;
    IEcoTaskPriority1VTbl* m_pVTblITaskPriority;

    /* Счетчик ссылок */
    uint32_t m_cRef;

    /* Данные экземпляра */
    void (*pfunc) (void);
    voidptr_t m_pData;

    uint32_t m_DeadlineMs;
    uint32_t m_PeriodMs;
    uint64_t m_NextReleaseMs;
    uint64_t m_AbsDeadlineMs;
    uint64_t m_WakeTimeMs;

    EcoTaskState_C761620F m_State;
    uint16_t m_TaskId;
    uint8_t m_DeadlineMissed;

} CEcoTask1Lab_C761620F, *CEcoTask1Lab_C761620F_Ptr;

#endif /* __C_ECO_TASK_1_LAB_H__ */
