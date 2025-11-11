// test.cpp
#include "pch.h"
#include <gtest/gtest.h>
#include <windows.h>
#include <iostream>
#include <vector>
#include "../OS-lab3.2tests/MarkerThread.h"

// Вспомогательные функции
class MarkerTest : public ::testing::Test {
protected:
    void SetUp() override {}
    void TearDown() override {}

    bool IsArrayFilledWith(const int* array, int size, int expectedValue) {
        for (int i = 0; i < size; i++) {
            if (array[i] != expectedValue) return false;
        }
        return true;
    }

    bool IsArrayValid(const int* array, int size, int maxThreadNumber) {
        for (int i = 0; i < size; i++) {
            if (array[i] != 0 && (array[i] < 1 || array[i] > maxThreadNumber)) {
                return false;
            }
        }
        return true;
    }

    int CountMarkedElements(const int* array, int size) {
        int count = 0;
        for (int i = 0; i < size; i++) {
            if (array[i] != 0) count++;
        }
        return count;
    }
};

// ===== ТЕСТ 1.1: Корректная маркировка одним потоком =====
TEST_F(MarkerTest, Test1_1_SingleThreadMarking) {
    const int arraySize = 10;
    int* globalArray = new int[arraySize]();

    CRITICAL_SECTION csArray, csConsole;
    InitializeCriticalSection(&csArray);
    InitializeCriticalSection(&csConsole);

    HANDLE startEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    HANDLE cannotContinueEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    HANDLE terminateEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    HANDLE continueEvent = CreateEvent(NULL, FALSE, FALSE, NULL);

    MarkerData* data = new MarkerData();
    data->threadNumber = 1;
    data->arraySize = arraySize;
    data->globalArray = globalArray;
    data->csArray = &csArray;
    data->csConsole = &csConsole;
    data->startEvent = startEvent;
    data->cannotContinueEvent = cannotContinueEvent;
    data->terminateEvent = terminateEvent;
    data->continueEvent = continueEvent;

    HANDLE thread = CreateThread(NULL, 0, MarkerThread, data, 0, NULL);
    ASSERT_NE(thread, nullptr);

    // Запускаем поток
    SetEvent(startEvent);

    // Дожидаемся, когда поток сообщит о невозможности работы
    DWORD waitResult = WaitForSingleObject(cannotContinueEvent, 10000);
    EXPECT_EQ(waitResult, WAIT_OBJECT_0);

    // ПРОВЕРКА: Все 10 элементов массива помечены числом 1
    EXPECT_TRUE(IsArrayFilledWith(globalArray, arraySize, 1))
        << "Not all 10 elements were marked with number 1";

    // Завершаем поток
    SetEvent(terminateEvent);
    WaitForSingleObject(thread, 1000);

    // Очистка
    CloseHandle(thread);
    CloseHandle(startEvent);
    CloseHandle(cannotContinueEvent);
    CloseHandle(terminateEvent);
    CloseHandle(continueEvent);
    DeleteCriticalSection(&csArray);
    DeleteCriticalSection(&csConsole);
    delete[] globalArray;
}

// ===== ТЕСТ 1.2: Корректная очистка при завершении =====
TEST_F(MarkerTest, Test1_2_CleanupAfterTermination) {
    const int arraySize = 10;
    int* globalArray = new int[arraySize]();

    CRITICAL_SECTION csArray, csConsole;
    InitializeCriticalSection(&csArray);
    InitializeCriticalSection(&csConsole);

    HANDLE startEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    HANDLE cannotContinueEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    HANDLE terminateEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    HANDLE continueEvent = CreateEvent(NULL, FALSE, FALSE, NULL);

    MarkerData* data = new MarkerData();
    data->threadNumber = 1;
    data->arraySize = arraySize;
    data->globalArray = globalArray;
    data->csArray = &csArray;
    data->csConsole = &csConsole;
    data->startEvent = startEvent;
    data->cannotContinueEvent = cannotContinueEvent;
    data->terminateEvent = terminateEvent;
    data->continueEvent = continueEvent;

    HANDLE thread = CreateThread(NULL, 0, MarkerThread, data, 0, NULL);
    ASSERT_NE(thread, nullptr);

    // Запускаем поток
    SetEvent(startEvent);

    // Дожидаемся блокировки
    WaitForSingleObject(cannotContinueEvent, 10000);

    // Подаем сигнал на завершение
    SetEvent(terminateEvent);
    WaitForSingleObject(thread, 1000);

    // ПРОВЕРКА: После завершения потока все элементы массива снова равны нулю
    EXPECT_TRUE(IsArrayFilledWith(globalArray, arraySize, 0))
        << "Array was not properly cleaned up after thread termination";

    // Очистка
    CloseHandle(thread);
    CloseHandle(startEvent);
    CloseHandle(cannotContinueEvent);
    CloseHandle(terminateEvent);
    CloseHandle(continueEvent);
    DeleteCriticalSection(&csArray);
    DeleteCriticalSection(&csConsole);
    delete[] globalArray;
}

// ===== ТЕСТ 2.1: Отсутствие гонки за ресурс =====
TEST_F(MarkerTest, Test2_1_NoRaceCondition) {
    const int arraySize = 20;
    const int threadCount = 10;

    int* globalArray = new int[arraySize]();

    CRITICAL_SECTION csArray, csConsole;
    InitializeCriticalSection(&csArray);
    InitializeCriticalSection(&csConsole);

    HANDLE startEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    std::vector<HANDLE> cannotContinueEvents(threadCount);
    std::vector<HANDLE> terminateEvents(threadCount);
    std::vector<HANDLE> continueEvents(threadCount);
    std::vector<HANDLE> threads(threadCount);

    for (int i = 0; i < threadCount; i++) {
        cannotContinueEvents[i] = CreateEvent(NULL, TRUE, FALSE, NULL);
        terminateEvents[i] = CreateEvent(NULL, FALSE, FALSE, NULL);
        continueEvents[i] = CreateEvent(NULL, FALSE, FALSE, NULL);
    }

    // Создаем 10 потоков marker
    for (int i = 0; i < threadCount; i++) {
        MarkerData* data = new MarkerData();
        data->threadNumber = i + 1;
        data->arraySize = arraySize;
        data->globalArray = globalArray;
        data->csArray = &csArray;
        data->csConsole = &csConsole;
        data->startEvent = startEvent;
        data->cannotContinueEvent = cannotContinueEvents[i];
        data->terminateEvent = terminateEvents[i];
        data->continueEvent = continueEvents[i];

        threads[i] = CreateThread(NULL, 0, MarkerThread, data, 0, NULL);
        ASSERT_NE(threads[i], nullptr);
    }

    // Запускаем все потоки
    SetEvent(startEvent);

    // Даем им поработать до полной блокировки
    WaitForMultipleObjects(threadCount, cannotContinueEvents.data(), TRUE, 15000);

    // ПРОВЕРКА 1: Каждый элемент должен быть либо 0, либо одним из номеров потока (1..10)
    EXPECT_TRUE(IsArrayValid(globalArray, arraySize, threadCount))
        << "Array contains invalid values (race condition detected)";

    // ПРОВЕРКА 2: Общее количество помеченных ячеек равно размеру массива
    int markedCount = CountMarkedElements(globalArray, arraySize);
    EXPECT_EQ(markedCount, arraySize)
        << "Not all array elements are marked. Marked: " << markedCount << ", Expected: " << arraySize;

    // Завершаем все потоки
    for (int i = 0; i < threadCount; i++) {
        SetEvent(terminateEvents[i]);
    }
    WaitForMultipleObjects(threadCount, threads.data(), TRUE, 5000);

    // Очистка
    for (int i = 0; i < threadCount; i++) {
        CloseHandle(threads[i]);
        CloseHandle(cannotContinueEvents[i]);
        CloseHandle(terminateEvents[i]);
        CloseHandle(continueEvents[i]);
    }
    CloseHandle(startEvent);
    DeleteCriticalSection(&csArray);
    DeleteCriticalSection(&csConsole);
    delete[] globalArray;
}

// ===== ТЕСТ 2.2: Корректное поочередное завершение =====
TEST_F(MarkerTest, Test2_2_SequentialTermination) {
    const int arraySize = 30;
    const int initialThreadCount = 5;

    int* globalArray = new int[arraySize]();

    CRITICAL_SECTION csArray, csConsole;
    InitializeCriticalSection(&csArray);
    InitializeCriticalSection(&csConsole);

    HANDLE startEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    std::vector<HANDLE> cannotContinueEvents(initialThreadCount);
    std::vector<HANDLE> terminateEvents(initialThreadCount);
    std::vector<HANDLE> continueEvents(initialThreadCount);
    std::vector<HANDLE> threads(initialThreadCount);

    for (int i = 0; i < initialThreadCount; i++) {
        cannotContinueEvents[i] = CreateEvent(NULL, TRUE, FALSE, NULL);
        terminateEvents[i] = CreateEvent(NULL, FALSE, FALSE, NULL);
        continueEvents[i] = CreateEvent(NULL, FALSE, FALSE, NULL);
    }

    // Создаем 5 потоков
    for (int i = 0; i < initialThreadCount; i++) {
        MarkerData* data = new MarkerData();
        data->threadNumber = i + 1;
        data->arraySize = arraySize;
        data->globalArray = globalArray;
        data->csArray = &csArray;
        data->csConsole = &csConsole;
        data->startEvent = startEvent;
        data->cannotContinueEvent = cannotContinueEvents[i];
        data->terminateEvent = terminateEvents[i];
        data->continueEvent = continueEvents[i];

        threads[i] = CreateThread(NULL, 0, MarkerThread, data, 0, NULL);
        ASSERT_NE(threads[i], nullptr);
    }

    // Запускаем все потоки
    SetEvent(startEvent);

    int activeThreads = initialThreadCount;

    // В цикле 5 раз:
    for (int step = 0; step < initialThreadCount; step++) {
        // Дожидаемся их блокировки
        WaitForMultipleObjects(activeThreads, cannotContinueEvents.data(), TRUE, 10000);

        // Подаем сигнал на завершение последнему активному потоку
        int threadToTerminate = activeThreads - 1;
        SetEvent(terminateEvents[threadToTerminate]);
        WaitForSingleObject(threads[threadToTerminate], 1000);

        // ПРОМЕЖУТОЧНАЯ ПРОВЕРКА: Убедиться, что из массива исчезли только отметки завершенного потока
        for (int i = 0; i < arraySize; i++) {
            EXPECT_NE(globalArray[i], threadToTerminate + 1)
                << "Markers from terminated thread " << (threadToTerminate + 1) << " were not cleaned up";
        }

        activeThreads--;

        // Подать остальным сигнал на продолжение (если остались активные)
        if (activeThreads > 0) {
            for (int i = 0; i < activeThreads; i++) {
                ResetEvent(cannotContinueEvents[i]);
                SetEvent(continueEvents[i]);
            }
        }
    }

    // ФИНАЛЬНАЯ ПРОВЕРКА: В конце теста массив должен быть полностью пустым (все нули)
    EXPECT_TRUE(IsArrayFilledWith(globalArray, arraySize, 0))
        << "Array is not empty after all threads terminated";

    // Очистка
    for (int i = 0; i < initialThreadCount; i++) {
        CloseHandle(threads[i]);
        CloseHandle(cannotContinueEvents[i]);
        CloseHandle(terminateEvents[i]);
        CloseHandle(continueEvents[i]);
    }
    CloseHandle(startEvent);
    DeleteCriticalSection(&csArray);
    DeleteCriticalSection(&csConsole);
    delete[] globalArray;
}

// Существующие базовые тесты остаются
TEST(BasicTest, SimpleAssertion) {
    EXPECT_EQ(1, 1);
    EXPECT_TRUE(true);
}

TEST(BasicTest, ArrayOperations) {
    const int size = 5;
    int* array = new int[size]();
    for (int i = 0; i < size; i++) {
        EXPECT_EQ(array[i], 0);
    }
    for (int i = 0; i < size; i++) {
        array[i] = i + 1;
    }
    for (int i = 0; i < size; i++) {
        EXPECT_EQ(array[i], i + 1);
    }
    delete[] array;
}

TEST(CriticalSectionTest, CreateAndDelete) {
    CRITICAL_SECTION cs;
    InitializeCriticalSection(&cs);
    EnterCriticalSection(&cs);
    LeaveCriticalSection(&cs);
    DeleteCriticalSection(&cs);
    EXPECT_TRUE(true);
}

TEST(EventTest, CreateEvents) {
    HANDLE event1 = CreateEvent(NULL, TRUE, FALSE, NULL);
    HANDLE event2 = CreateEvent(NULL, FALSE, FALSE, NULL);
    EXPECT_NE(event1, nullptr);
    EXPECT_NE(event2, nullptr);
    CloseHandle(event1);
    CloseHandle(event2);
}

// Главная функция для запуска тестов
int main(int argc, char** argv) {
    std::cout << "Starting Google Tests..." << std::endl;
    ::testing::InitGoogleTest(&argc, argv);
    int result = RUN_ALL_TESTS();
    std::cout << "Tests completed with result: " << result << std::endl;
    std::cout << "Press Enter to continue...";
    std::cin.get();
    return result;
}