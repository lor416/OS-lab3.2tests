// OS-lab3.2tests.cpp
#include <windows.h>
#include <iostream>
#include <vector>
#include "MarkerThread.h"

DWORD WINAPI MarkerThread(LPVOID param) {
    MarkerData* data = (MarkerData*)param;
    WaitForSingleObject(data->startEvent, INFINITE);

    srand(data->threadNumber);
    int markedCount = 0;
    while (true) {
        int randomIndex = rand() % data->arraySize;
        EnterCriticalSection(data->csArray);
        if (data->globalArray[randomIndex] == 0) {
            Sleep(5);
            data->globalArray[randomIndex] = data->threadNumber;
            markedCount++;
            Sleep(5);
            LeaveCriticalSection(data->csArray);
        }
        else {
            LeaveCriticalSection(data->csArray);
            EnterCriticalSection(data->csConsole);
            std::cout << "Thread " << data->threadNumber << " marked " << markedCount << " elements, blocked at index " << randomIndex << std::endl;
            LeaveCriticalSection(data->csConsole);
            SetEvent(data->cannotContinueEvent);
            // команда от main - завершение или продолжение
            HANDLE handles[2] = { data->terminateEvent, data->continueEvent };
            DWORD result = WaitForMultipleObjects(2, handles, FALSE, INFINITE);
            if (result == WAIT_OBJECT_0) {
                EnterCriticalSection(data->csArray);
                for (int i = 0; i < data->arraySize; i++) {
                    if (data->globalArray[i] == data->threadNumber) {
                        data->globalArray[i] = 0;
                    }
                }
                LeaveCriticalSection(data->csArray);
                break;
            }
            else {
                markedCount = 0;
                ResetEvent(data->cannotContinueEvent);
            }
        }
    }
    delete data;
    return 0;
}

void Working(int arraySize, int markerThreadsCount) {
    int* globalArray = new int[arraySize]();

    CRITICAL_SECTION csArray;
    CRITICAL_SECTION csConsole;
    InitializeCriticalSection(&csArray);
    InitializeCriticalSection(&csConsole);

    HANDLE* hCannotContinueEvents = new HANDLE[markerThreadsCount];
    HANDLE* hTerminateEvents = new HANDLE[markerThreadsCount];
    HANDLE* hContinueEvents = new HANDLE[markerThreadsCount];
    HANDLE hStartAllEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    for (int i = 0; i < markerThreadsCount; i++) {
        hCannotContinueEvents[i] = CreateEvent(NULL, TRUE, FALSE, NULL); // Ручной сброс
        hTerminateEvents[i] = CreateEvent(NULL, FALSE, FALSE, NULL); // Автоматический сброс
        hContinueEvents[i] = CreateEvent(NULL, FALSE, FALSE, NULL); // Автоматический сброс
    }

    std::vector<HANDLE> markerThreads;
    for (int i = 0; i < markerThreadsCount; i++) {
        MarkerData* data = new MarkerData{
            i + 1, arraySize, globalArray, &csArray, &csConsole,
            hStartAllEvent, hCannotContinueEvents[i], hTerminateEvents[i], hContinueEvents[i]
        };
        HANDLE thread = CreateThread(NULL, 0, MarkerThread, data, 0, NULL);
        if (thread) markerThreads.push_back(thread);
    }
    // всем потокам начать работу
    SetEvent(hStartAllEvent);
    int activeThreads = markerThreadsCount;
    int count = 0;
    while (activeThreads > 0) {
        // Ждем пока все потоки сообщат о блокировке
        WaitForMultipleObjects(activeThreads, hCannotContinueEvents, TRUE, INFINITE);
        std::cout << "\nCurrent array state: ";
        for (int i = 0; i < arraySize; i++) {
            std::cout << globalArray[i] << " ";
        }
        std::cout << std::endl;
        int threadToTerminate;
        std::cout << "Enter thread number to terminate (1-" << activeThreads << "): ";
        std::cin >> threadToTerminate;
        if (threadToTerminate < 1 || threadToTerminate > activeThreads) {
            std::cout << "Invalid thread number!" << std::endl;
            continue;
        }
        SetEvent(hTerminateEvents[threadToTerminate - 1]);
        WaitForSingleObject(markerThreads[threadToTerminate - 1], INFINITE);
        CloseHandle(markerThreads[threadToTerminate - 1]);
        CloseHandle(hCannotContinueEvents[threadToTerminate - 1]);
        CloseHandle(hTerminateEvents[threadToTerminate - 1]);
        CloseHandle(hContinueEvents[threadToTerminate - 1]);

        std::cout << "Array after thread " << threadToTerminate << " cleanup: ";
        for (int i = 0; i < arraySize; i++) {
            std::cout << globalArray[i] << " ";
        }
        std::cout << std::endl;
        markerThreads.erase(markerThreads.begin() + threadToTerminate - 1);
        for (int i = threadToTerminate - 1; i < activeThreads - 1; i++) {
            hCannotContinueEvents[i] = hCannotContinueEvents[i + 1];
            hTerminateEvents[i] = hTerminateEvents[i + 1];
            hContinueEvents[i] = hContinueEvents[i + 1];
        }
        activeThreads--;
        if (activeThreads > 0) {
            for (int i = 0; i < activeThreads; i++) {
                ResetEvent(hCannotContinueEvents[i]);
            }
            for (int i = 0; i < activeThreads; i++) {
                SetEvent(hContinueEvents[i]);
            }
        }
    }
    delete[] globalArray;
    DeleteCriticalSection(&csArray);
    DeleteCriticalSection(&csConsole);
    delete[] hCannotContinueEvents;
    delete[] hTerminateEvents;
    delete[] hContinueEvents;
    CloseHandle(hStartAllEvent);
    std::cout << "All threads completed. Program finished." << std::endl;
}

#ifndef RUN_TESTS
int main() {
    int arraySize, markerThreadsCount;
    std::cout << "Enter array size: ";
    std::cin >> arraySize;
    std::cout << "Enter number of marker threads: ";
    std::cin >> markerThreadsCount;

    Working(arraySize, markerThreadsCount);

    return 0;
}
#endif