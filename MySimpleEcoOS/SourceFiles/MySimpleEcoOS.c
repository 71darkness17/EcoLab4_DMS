/*
 * <кодировка символов>
 *   Cyrillic (UTF-8 with signature) - Codepage 65001
 * </кодировка символов>
 *
 * <сводка>
 *   EcoVFB1
 * </сводка>
 *
 * <описание>
 *   Данный исходный файл является точкой входа
 * </описание>
 *
 * <автор>
 *   Copyright (c) 2018 Vladimir Bashev. All rights reserved.
 * </автор>
 *
 */


/* Eco OS */
#include "IEcoSystem1.h"
#include "IdEcoMemoryManager1.h"
#include "IdEcoMemoryManager1Lab.h"
#include "IEcoVirtualMemory1.h"
#include "IEcoTaskScheduler1.h"
#include "IdEcoTaskScheduler1Lab.h"
#include "IdEcoTimer1.h"
#include "IEcoSystemTimer1.h"
#include "IdEcoInterfaceBus1.h"
#include "IdEcoFileSystemManagement1.h"
#include "IEcoInterfaceBus1MemExt.h"
#include "IdEcoIPCCMailbox1.h"
#include "IdEcoVFB1.h"
#include "IEcoVBIOS1Video.h"
#include "IdEcoMutex1Lab.h"
#include "IdEcoSemaphore1Lab.h"
#include "DefEcoIPCCMailbox1BCM283x.h"
#include "IEcoTaskPriority1.h"

#define TASK1_PERIOD_MS     3000
#define TASK1_DEADLINE_MS   1000
#define TASK1_WORK_MS       900

#define TASK2_PERIOD_MS     7000
#define TASK2_DEADLINE_MS   4500
#define TASK2_WORK_MS       2500

#define TASK3_PERIOD_MS     12000
#define TASK3_DEADLINE_MS   11500
#define TASK3_WORK_MS       2800

#define ECO_STRINGIFY_INNER(value) #value
#define ECO_STRINGIFY(value) ECO_STRINGIFY_INNER(value)
#define TASK1_RUN_LABEL "Task 1 (T=" ECO_STRINGIFY(TASK1_PERIOD_MS) ", D=" ECO_STRINGIFY(TASK1_DEADLINE_MS) ") : RUN "
#define TASK1_WAIT_LABEL "Task 1 (T=" ECO_STRINGIFY(TASK1_PERIOD_MS) ", D=" ECO_STRINGIFY(TASK1_DEADLINE_MS) ") : WAIT"
#define TASK2_RUN_LABEL "Task 2 (T=" ECO_STRINGIFY(TASK2_PERIOD_MS) ", D=" ECO_STRINGIFY(TASK2_DEADLINE_MS) ") : RUN "
#define TASK2_WAIT_LABEL "Task 2 (T=" ECO_STRINGIFY(TASK2_PERIOD_MS) ", D=" ECO_STRINGIFY(TASK2_DEADLINE_MS) ") : WAIT"
#define TASK3_RUN_LABEL "Task 3 (T=" ECO_STRINGIFY(TASK3_PERIOD_MS) ", D=" ECO_STRINGIFY(TASK3_DEADLINE_MS) ") : RUN "
#define TASK3_WAIT_LABEL "Task 3 (T=" ECO_STRINGIFY(TASK3_PERIOD_MS) ", D=" ECO_STRINGIFY(TASK3_DEADLINE_MS) ") : WAIT"

static char_t g_dmsLegend[] = "DMS: lower D = higher priority; graph: 100ms/cell, color=task; stops at edge";

/* Начало свободного участка памяти */
extern char_t __heap_start__;

/* Указатель на интерфейс для работы c мьютекс */
IEcoMutex1* g_pIMutex = 0;
/* Указатель на интерфейс для работы c семафор */
IEcoSemaphore1* g_pISemaphore = 0;

/* Указатель на интерфейсы */
IEcoVBIOS1Video* g_pIVideo = 0;
IEcoSystemTimer1* g_pISysTimer = 0;
IEcoIPCCMailbox1* g_pIMailbox = 0;

char_t g_strTask[2] = {0};

IEcoTask1* g_pITask1 = 0;
IEcoTask1* g_pITask2 = 0;
IEcoTask1* g_pITask3 = 0;

volatile uint16_t g_timelineX = 0;

void DoCpuWork(uint32_t workMs, char_t taskChar, uint16_t rowY, byte_t color) {
    uint64_t accumulatedUs = 0;
    uint64_t targetUs = (uint64_t)workMs * 1000ULL;
    uint64_t lastTime = g_pISysTimer->pVTbl->get_SingleTimerCounter(g_pISysTimer);
    uint64_t stepUs = 0;
    char_t buf[2] = { taskChar, 0 };

    while (accumulatedUs < targetUs) {
        uint64_t now = g_pISysTimer->pVTbl->get_SingleTimerCounter(g_pISysTimer);
        uint64_t delta = now - lastTime;
        lastTime = now;

        /* Если дельта < 5 мс, значит задача не была вытеснена — засчитываем работу */
        if (delta < 5000ULL) {
            accumulatedUs += delta;
            stepUs += delta;
        }

        /* Каждые 100 мс чистого времени рисуем символ на временной шкале */
        if (stepUs >= 100000ULL) {
            stepUs = 0;
            if (g_timelineX < 78) {
                g_pIVideo->pVTbl->WriteString(g_pIVideo, 0, 0, g_timelineX, rowY, color, buf, 1);
                g_pIVideo->pVTbl->WriteString(g_pIVideo, 0, 0, g_timelineX, 11, color, buf, 1);
                g_timelineX++;
            }
        }
    }
}

void TimerHandler(void) {
    g_pIMutex->pVTbl->Lock(g_pIMutex);
    //g_pISemaphore->pVTbl->Wait(g_pISemaphore, 0);
    if (g_strTask[0] == '\\') {
        g_strTask[0] = '|';
    }
    else if (g_strTask[0] == '|') {
        g_strTask[0] = '/';
    }
    else if (g_strTask[0] == '/') {
        g_strTask[0] = '-';
    }
    else  {
        g_strTask[0] = '\\';
    }
    g_pIMutex->pVTbl->UnLock(g_pIMutex);
    //g_pISemaphore->pVTbl->Post(g_pISemaphore);
}

void printProgress() {
    if (g_strTask[0] == '\\') {
        g_strTask[0] = '|';
    }
    else if (g_strTask[0] == '|') {
        g_strTask[0] = '/';
    }
    else if (g_strTask[0] == '/') {
        g_strTask[0] = '-';
    }
    else  {
        g_strTask[0] = '\\';
    }
    g_pIVideo->pVTbl->WriteString(g_pIVideo, 0, 0, 1, 0, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, g_strTask, 1);
}

void Task1() {
    while (1) {
        uint64_t startUs = g_pISysTimer->pVTbl->get_SingleTimerCounter(g_pISysTimer);
        g_pIVideo->pVTbl->WriteString(g_pIVideo, 0, 0, 0, 14, CHARACTER_ATTRIBUTE_FORE_COLOR_LIGHT_RED, TASK1_RUN_LABEL, (uint16_t)(sizeof(TASK1_RUN_LABEL) - 1U));

        DoCpuWork(TASK1_WORK_MS, '1', 7, CHARACTER_ATTRIBUTE_FORE_COLOR_LIGHT_RED);

        g_pIVideo->pVTbl->WriteString(g_pIVideo, 0, 0, 0, 14, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, TASK1_WAIT_LABEL, (uint16_t)(sizeof(TASK1_WAIT_LABEL) - 1U));

        uint64_t elapsedMs = (g_pISysTimer->pVTbl->get_SingleTimerCounter(g_pISysTimer) - startUs) / 1000ULL;
        if (elapsedMs < TASK1_PERIOD_MS) {
            g_pITask1->pVTbl->Delay(g_pITask1, (double_t)(TASK1_PERIOD_MS - elapsedMs));
        }
    }
}

void Task2() {
    while (1) {
        uint64_t startUs = g_pISysTimer->pVTbl->get_SingleTimerCounter(g_pISysTimer);
        g_pIVideo->pVTbl->WriteString(g_pIVideo, 0, 0, 0, 15, CHARACTER_ATTRIBUTE_FORE_COLOR_LIGHT_GREEN, TASK2_RUN_LABEL, (uint16_t)(sizeof(TASK2_RUN_LABEL) - 1U));

        DoCpuWork(TASK2_WORK_MS, '2', 8, CHARACTER_ATTRIBUTE_FORE_COLOR_LIGHT_GREEN);

        g_pIVideo->pVTbl->WriteString(g_pIVideo, 0, 0, 0, 15, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, TASK2_WAIT_LABEL, (uint16_t)(sizeof(TASK2_WAIT_LABEL) - 1U));

        uint64_t elapsedMs = (g_pISysTimer->pVTbl->get_SingleTimerCounter(g_pISysTimer) - startUs) / 1000ULL;
        if (elapsedMs < TASK2_PERIOD_MS) {
            g_pITask2->pVTbl->Delay(g_pITask2, (double_t)(TASK2_PERIOD_MS - elapsedMs));
        }
    }
}

void Task3() {
    while (1) {
        uint64_t startUs = g_pISysTimer->pVTbl->get_SingleTimerCounter(g_pISysTimer);
        g_pIVideo->pVTbl->WriteString(g_pIVideo, 0, 0, 0, 16, CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW, TASK3_RUN_LABEL, (uint16_t)(sizeof(TASK3_RUN_LABEL) - 1U));

        DoCpuWork(TASK3_WORK_MS, '3', 9, CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW);

        g_pIVideo->pVTbl->WriteString(g_pIVideo, 0, 0, 0, 16, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, TASK3_WAIT_LABEL, (uint16_t)(sizeof(TASK3_WAIT_LABEL) - 1U));

        uint64_t elapsedMs = (g_pISysTimer->pVTbl->get_SingleTimerCounter(g_pISysTimer) - startUs) / 1000ULL;
        if (elapsedMs < TASK3_PERIOD_MS) {
            g_pITask3->pVTbl->Delay(g_pITask3, (double_t)(TASK3_PERIOD_MS - elapsedMs));
        }
    }
}

/*
 *
 * <сводка>
 *   Функция SetScreenResolution
 * </сводка>
 *
 * <описание>
 *   Функция изменяет разрешение экрана через интерфейс почтового ящика
 *   прошивки (IEcoIPCCMailbox1).
 * </описание>
 *
 */
void SetScreenResolution(uint32_t width, uint32_t height) {
    uint32_t buffer[5] = { 0 };
    if (g_pIMailbox == 0) {
        return;
    }
    /* Установка физического разрешения экрана */
    g_pIMailbox->pVTbl->ProcessingByArgs(g_pIMailbox, ECO_MB_CHANNEL_PROPERTY_ARM, &buffer[0], 5, ECO_MB_CHANNEL_PROPERTY_SET_PHYSICAL_WIDTH_HEIGHT, 8, 8, width, height);
    /* Установка виртуального разрешения экрана */
    g_pIMailbox->pVTbl->ProcessingByArgs(g_pIMailbox, ECO_MB_CHANNEL_PROPERTY_ARM, &buffer[0], 5, ECO_MB_CHANNEL_PROPERTY_SET_VIRTUAL_WIDTH_HEIGHT, 8, 8, width, height);
}

/*
 *
 * <сводка>
 *   Функция EcoMain
 * </сводка>
 *
 * <описание>
 *   Функция EcoMain - точка входа
 * </описание>
 *
 */
int16_t EcoMain(IEcoUnknown* pIUnk) {
    int16_t result = -1;
    /* Указатель на системный интерфейс */
    IEcoSystem1* pISys = 0;
    /* Указатель на интерфейс работы с системной интерфейсной шиной */
    IEcoInterfaceBus1* pIBus = 0;
    /* Указатель на интерфейс работы с памятью */
    IEcoMemoryAllocator1* pIMem = 0;
    IEcoMemoryManager1* pIMemMgr = 0;
    IEcoInterfaceBus1MemExt* pIMemExt = 0;
    IEcoVirtualMemory1* pIVrtMem = 0;
    /* Указатель на интерфейс для работы с планировщиком */
    IEcoTaskScheduler1* pIScheduler = 0;
    IEcoTask1* pITask1 = 0;
    IEcoTask1* pITask2 = 0;
    IEcoTask1* pITask3 = 0;
    /* Указатель на интерфейс для работы c буфером кадров видеоустройства */
    IEcoVFB1* pIVFB = 0;
    IEcoVBIOS1Video* pIVideo = 0;
    /* Указатель на интерфейс для работы c системным таймером */
    IEcoSystemTimer1* pISysTimer = 0;
    /* Указатель на интерфейс для работы c таймером */
    IEcoTimer1* pITimer = 0;

    char_t* strHello = "Hello, World!";
    uint16_t offset = 0;
    uint16_t x1 = 0;
    uint16_t y1 = 32;
    uint16_t x2 = 70;
    byte_t color = 170; /* 3-3-2 bit RGB */

    /* Создание экземпляра интерфейсной шины */
    result = GetIEcoComponentFactoryPtr_00000000000000000000000042757331->pVTbl->Alloc(GetIEcoComponentFactoryPtr_00000000000000000000000042757331, 0, 0, &IID_IEcoInterfaceBus1, (void **)&pIBus);
    /* Проверка */
    if (result != 0 && pIBus == 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Регистрация статического компонента для работы с памятью */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoMemoryManager1, (IEcoUnknown*)GetIEcoComponentFactoryPtr_0000000000000000000000004D656D31);
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoMemoryManager1Lab, (IEcoUnknown*)GetIEcoComponentFactoryPtr_81589BFED0B84B1194524BEE623E1838);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Регистрация статического компонента для работы с ящиком прошивки */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoIPCCMailbox1, (IEcoUnknown*)GetIEcoComponentFactoryPtr_F10BC39A4F2143CF8A1E104650A2C302);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Запрос расширения интерфейсной шины */
    result = pIBus->pVTbl->QueryInterface(pIBus, &IID_IEcoInterfaceBus1MemExt, (void**)&pIMemExt);
    if (result == 0 && pIMemExt != 0) {
        /* Установка расширения менаджера памяти */
        pIMemExt->pVTbl->set_Manager(pIMemExt, &CID_EcoMemoryManager1);
        //pIMemExt->pVTbl->set_Manager(pIMemExt, &CID_EcoMemoryManager1Lab);
        /* Установка разрешения расширения пула */
        pIMemExt->pVTbl->set_ExpandPool(pIMemExt, 1);
    }

    /* Получение интерфейса управления памятью */
    result = pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoMemoryManager1, 0, &IID_IEcoMemoryManager1, (void**) &pIMemMgr);
    //pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoMemoryManager1Lab, 0, &IID_IEcoMemoryManager1, (void**) &pIMemMgr);
    if (result != 0 || pIMemMgr == 0) {
        /* Возврат в случае ошибки */
        goto Release;
    }

    /* Выделение области памяти 512 КБ */
    result = pIMemMgr->pVTbl->Init(pIMemMgr, &__heap_start__, 0x080000);
    if (result != 0) {
        goto Release;
    }

    /* Получение интерфейса для работы с виртуальной памятью */
    result = pIMemMgr->pVTbl->QueryInterface(pIMemMgr, &IID_IEcoVirtualMemory1, (void**)&pIVrtMem);
    if (result == 0 && pIVrtMem != 0) {
        /* Инициализация виртуальной памяти */
        result = pIVrtMem->pVTbl->Init(pIVrtMem);
        /* TO DO */
    }
    /* Регистрация статического компонента для работы с планировщиком */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoTaskScheduler1Lab, (IEcoUnknown*)GetIEcoComponentFactoryPtr_902ABA722D34417BB714322CC761620F);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Регистрация статического компонента для работы с таймером */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoTimer1, (IEcoUnknown*)GetIEcoComponentFactoryPtr_8DB93F3DF5B947D4A67F7C100B569723);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Регистрация статического компонента для работы с VBF */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoVFB1, (IEcoUnknown*)GetIEcoComponentFactoryPtr_939B1DCDB6404F7D9C072291AF252188);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Регистрация статического компонента для работы с мьютекс */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoMutex1Lab, (IEcoUnknown*)GetIEcoComponentFactoryPtr_2F48BBCBE4884CC08ECFC45990017215);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Регистрация статического компонента для работы с семафор */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoSemaphore1Lab, (IEcoUnknown*)GetIEcoComponentFactoryPtr_0741985B8FD0476C867CAE177CD26E7C);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Получение интерфейса для работы с планировщиком */
    result = pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoTaskScheduler1Lab, 0, &IID_IEcoTaskScheduler1, (void**) &pIScheduler);
    /* Проверка */
    if (result != 0 || pIScheduler == 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Инициализация */
    result = pIScheduler->pVTbl->InitWith(pIScheduler, pIBus, &__heap_start__+0x090000, 0x080000);
    if (result != 0) {
        goto Release;
    }

    IEcoTaskPriority1* pIPriority = 0;

    /* Создание статических задач */
    result = pIScheduler->pVTbl->NewTask(pIScheduler, Task1, 0, 0x100, &pITask1);
    if (result != 0 || pITask1 == 0) {
        goto Release;
    }
    result = pIScheduler->pVTbl->NewTask(pIScheduler, Task2, 0, 0x100, &pITask2);
    if (result != 0 || pITask2 == 0) {
        goto Release;
    }
    result = pIScheduler->pVTbl->NewTask(pIScheduler, Task3, 0, 0x100, &pITask3);
    if (result != 0 || pITask3 == 0) {
        goto Release;
    }

    g_pITask1 = pITask1;
    g_pITask2 = pITask2;
    g_pITask3 = pITask3;

    /* Настройка параметров DMS для Task 1 (высший приоритет: D=1000) */
    if (pITask1->pVTbl->QueryInterface(pITask1, &IID_IEcoTaskPriority1, (void**)&pIPriority) == 0 && pIPriority != 0) {
        pIPriority->pVTbl->SetDeadline(pIPriority, TASK1_DEADLINE_MS);
        pIPriority->pVTbl->SetPeriod(pIPriority, TASK1_PERIOD_MS);
        pIPriority->pVTbl->Release(pIPriority);
        pIPriority = 0;
    }

    /* Настройка параметров DMS для Task 2 (средний приоритет: D=4500) */
    if (pITask2->pVTbl->QueryInterface(pITask2, &IID_IEcoTaskPriority1, (void**)&pIPriority) == 0 && pIPriority != 0) {
        pIPriority->pVTbl->SetDeadline(pIPriority, TASK2_DEADLINE_MS);
        pIPriority->pVTbl->SetPeriod(pIPriority, TASK2_PERIOD_MS);
        pIPriority->pVTbl->Release(pIPriority);
        pIPriority = 0;
    }

    /* Настройка параметров DMS для Task 3 (низший приоритет: D=11500) */
    if (pITask3->pVTbl->QueryInterface(pITask3, &IID_IEcoTaskPriority1, (void**)&pIPriority) == 0 && pIPriority != 0) {
        pIPriority->pVTbl->SetDeadline(pIPriority, TASK3_DEADLINE_MS);
        pIPriority->pVTbl->SetPeriod(pIPriority, TASK3_PERIOD_MS);
        pIPriority->pVTbl->Release(pIPriority);
        pIPriority = 0;
    }

    /* Получение интерфейса для работы с мьютекс */
    result = pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoMutex1Lab, 0, &IID_IEcoMutex1, (void**) &g_pIMutex);
    /* Проверка */
    if (result != 0 || g_pIMutex == 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Получение интерфейса для работы с семафор */
    result = pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoSemaphore1Lab, 0, &IID_IEcoSemaphore1, (void**) &g_pISemaphore);
    /* Проверка */
    if (result != 0 || g_pISemaphore == 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Получение интерфейса для работы с системным таймером */
    result = pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoTimer1, 0, &IID_IEcoSystemTimer1, (void**) &pISysTimer);
    /* Проверка */
    if (result != 0 || pISysTimer == 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }
    g_pISysTimer = pISysTimer;

    /* Получение интерфейса для работы с почтовым ящиком прошивки */
    result = pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoIPCCMailbox1, 0, &IID_IEcoIPCCMailbox1, (void**) &g_pIMailbox);
    /* Проверка */
    if (result != 0 || g_pIMailbox == 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Установка обработчика прерывания программируемого таймера */
    result = pISysTimer->pVTbl->QueryInterface(pISysTimer, &IID_IEcoTimer1, (void**)&pITimer);
    /* Проверка */
    if (result != 0 || pITimer == 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    // pITimer->pVTbl->set_Interval(pITimer, 100000);
    // pITimer->pVTbl->set_IrqHandler(pITimer, TimerHandler);
    // pITimer->pVTbl->Start(pITimer);

    /* Получение интерфейса для работы с видео сервисами VBF */
    result = pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoVFB1, 0, &IID_IEcoVFB1, (void**) &pIVFB);
    /* Проверка */
    if (result != 0 || pIVFB == 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Используем базовое разрешение, поддерживаемое QEMU Raspberry Pi */
    SetScreenResolution(640, 480);
    result = pIVFB->pVTbl->Create(pIVFB, 0, 0, 640, 480);
    if (result != 0) {
        goto Release;
    }
    result = pIVFB->pVTbl->QueryInterface(pIVFB, &IID_IEcoVBIOS1Video, (void**) &pIVideo);
    if (result != 0 || pIVideo == 0) {
        goto Release;
    }

    pIVideo->pVTbl->WriteString(pIVideo, 0, 0, 4, 5, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, strHello, 13);

    /* Вывод 1 строки "Эко ОС!!!" - кодовая страница 1251 */
    pIVideo->pVTbl->WriteString(pIVideo, 0, 0, 0, 1, CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW, "\xdd\xea\xee\x20\xce\xd1\x21\x21\x21", 9);

    /* Рисуем линию - подчеркивание */
    for (offset = x1; offset <= x2; offset++) {
        pIVideo->pVTbl->WriteDot(pIVideo, color, 0, offset, y1);
    }

    /* Вывод 4 строки "Привет Мир!" */
    pIVideo->pVTbl->WriteString(pIVideo, 0, 0, 4, 4, CHARACTER_ATTRIBUTE_FORE_COLOR_GREEN, "\xcf\xf0\xe8\xe2\xe5\xf2\x20\xcc\xe8\xf0\x21", 11);
    pIVideo->pVTbl->WriteString(pIVideo, 0, 0, 4, 5, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, strHello, 13);
    pIVideo->pVTbl->WriteString(pIVideo, 0, 0, 0, 12, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, g_dmsLegend, (uint16_t)(sizeof(g_dmsLegend) - 1U));
    g_pIVideo = pIVideo;
    pIScheduler->pVTbl->Start(pIScheduler);

    while(1) {
        asm volatile ("NOP\n\t" ::: "memory");
    }

Release:

    /* Освобождение интерфейса для работы с почтовым ящиком прошивки */
    if (g_pIMailbox != 0) {
        g_pIMailbox->pVTbl->Release(g_pIMailbox);
    }

    /* Освобождение интерфейса для работы с интерфейсной шиной */
    if (pIBus != 0) {
        pIBus->pVTbl->Release(pIBus);
    }

    /* Освобождение интерфейса работы с памятью */
    if (pIMem != 0) {
        pIMem->pVTbl->Release(pIMem);
    }

    /* Освобождение интерфейса VFB */
    if (pIVFB != 0) {
        pIVFB->pVTbl->Release(pIVFB);
    }

    /* Освобождение системного интерфейса */
    if (pISys != 0) {
        pISys->pVTbl->Release(pISys);
    }

    return result;
}

