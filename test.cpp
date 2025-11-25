#include "pch.h"
#include <windows.h>
#include <vector>
#include <iostream>
#include <string>
#include <sstream>
#include <gtest/gtest.h>
using namespace std;

struct MarkerData
{
    int threadNumber;
    int arraySize;
    vector<int>* pArray;
    CRITICAL_SECTION* pCS;
    CRITICAL_SECTION* pConsoleCS;
    HANDLE startEvent;
    HANDLE stopEvent;
    HANDLE terminateEvent;
    HANDLE continueEvent;
};

class MarkerSimulation
{
public:
    MarkerSimulation() : arraySize(0), numMarkers(0), hStartEvent(NULL), hContinueEvent(NULL)
    {
        InitializeCriticalSection(&cs);
        InitializeCriticalSection(&consoleCS);
    }

    ~MarkerSimulation()
    {
        cleanup();
        DeleteCriticalSection(&cs);
        DeleteCriticalSection(&consoleCS);
    }

    bool Start(int arrSize, int threadsCount)
    {
        if (arrSize <= 0 || threadsCount <= 0) return false;

        arraySize = arrSize;
        numMarkers = threadsCount;
        sharedArray.assign(arraySize, 0);

        hStartEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
        hContinueEvent = CreateEvent(NULL, TRUE, FALSE, NULL);

        stopEvents.resize(numMarkers);
        terminateEvents.resize(numMarkers);
        threadHandles.resize(numMarkers);
        active.assign(numMarkers, true);

        for (int i = 0; i < numMarkers; ++i)
        {
            stopEvents[i] = CreateEvent(NULL, TRUE, FALSE, NULL);
            terminateEvents[i] = CreateEvent(NULL, FALSE, FALSE, NULL);

            MarkerData* data = new MarkerData();
            data->threadNumber = i + 1;
            data->arraySize = arraySize;
            data->pArray = &sharedArray;
            data->pCS = &cs;
            data->pConsoleCS = &consoleCS;
            data->startEvent = hStartEvent;
            data->stopEvent = stopEvents[i];
            data->terminateEvent = terminateEvents[i];
            data->continueEvent = hContinueEvent;

            HANDLE thread = CreateThread(NULL, 0, MarkerThreadStatic, data, 0, NULL);
            if (thread == NULL)
            {
                cerr << "CreateThread failed for marker " << (i + 1) << endl;
                delete data;
                return false;
            }
            threadHandles[i] = thread;
        }

        SetEvent(hStartEvent);
        return true;
    }

    void WaitAllBlocked()
    {
        vector<HANDLE> activeEvents;
        for (int i = 0; i < numMarkers; ++i)
        {
            if (active[i])
                activeEvents.push_back(stopEvents[i]);
        }
        if (activeEvents.empty()) return;
        WaitForMultipleObjects((DWORD)activeEvents.size(), activeEvents.data(), TRUE, INFINITE);
    }

    void TerminateMarker(int markerNumber)
    {
        if (markerNumber < 1 || markerNumber > numMarkers) return;
        int idx = markerNumber - 1;
        if (!active[idx]) return;

        SetEvent(terminateEvents[idx]);
        WaitForSingleObject(threadHandles[idx], INFINITE);

        CloseHandle(threadHandles[idx]);
        threadHandles[idx] = NULL;
        active[idx] = false;
    }

    void ContinueAll()
    {
        for (int i = 0; i < numMarkers; ++i)
        {
            if (active[i])
                ResetEvent(stopEvents[i]);
        }
        SetEvent(hContinueEvent);
        Sleep(10); // Даем время потокам продолжить работу
        ResetEvent(hContinueEvent);
    }

    vector<int> GetArraySnapshot()
    {
        vector<int> copy;
        EnterCriticalSection(&cs);
        copy = sharedArray;
        LeaveCriticalSection(&cs);
        return copy;
    }

    int GetNumMarkers() const { return numMarkers; }
    int GetArraySize() const { return arraySize; }

private:
    int arraySize;
    int numMarkers;
    vector<int> sharedArray;
    CRITICAL_SECTION cs;
    CRITICAL_SECTION consoleCS;
    HANDLE hStartEvent;
    HANDLE hContinueEvent;
    vector<HANDLE> stopEvents;
    vector<HANDLE> terminateEvents;
    vector<HANDLE> threadHandles;
    vector<bool> active;

    void cleanup()
    {
        if (hStartEvent) { CloseHandle(hStartEvent); hStartEvent = NULL; }
        if (hContinueEvent) { CloseHandle(hContinueEvent); hContinueEvent = NULL; }
        for (auto& h : stopEvents) if (h) { CloseHandle(h); h = NULL; }
        for (auto& h : terminateEvents) if (h) { CloseHandle(h); h = NULL; }
        for (auto& h : threadHandles) if (h) { CloseHandle(h); h = NULL; }
    }

    static DWORD WINAPI MarkerThreadStatic(LPVOID lpParam)
    {
        MarkerData* data = static_cast<MarkerData*>(lpParam);
        if (!data) return 0;
        DWORD res = MarkerThread(data);
        delete data;
        return res;
    }

    static DWORD MarkerThread(MarkerData* data)
    {
        WaitForSingleObject(data->startEvent, INFINITE);
        srand(GetTickCount() + data->threadNumber);

        int markedCount = 0;

        while (true)
        {
            // Проверка сигнала завершения
            if (WaitForSingleObject(data->terminateEvent, 0) == WAIT_OBJECT_0)
            {
                EnterCriticalSection(data->pCS);
                for (int i = 0; i < data->arraySize; ++i)
                    if ((*data->pArray)[i] == data->threadNumber)
                        (*data->pArray)[i] = 0;
                LeaveCriticalSection(data->pCS);
                return 0;
            }

            int idx = rand() % data->arraySize;

            EnterCriticalSection(data->pCS);
            if ((*data->pArray)[idx] == 0)
            {
                // Двойная проверка после сна
                LeaveCriticalSection(data->pCS);
                Sleep(5);
                EnterCriticalSection(data->pCS);
                if ((*data->pArray)[idx] == 0)
                {
                    (*data->pArray)[idx] = data->threadNumber;
                    markedCount++;
                    LeaveCriticalSection(data->pCS);
                    Sleep(5);
                    continue;
                }
                LeaveCriticalSection(data->pCS);
            }
            else
            {
                LeaveCriticalSection(data->pCS);
            }

            // Если ячейка занята - сигнализируем о блокировке
            EnterCriticalSection(data->pConsoleCS);
            cout << "Thread " << data->threadNumber << " marked " << markedCount
                << " elements, cannot mark index " << idx << endl;
            LeaveCriticalSection(data->pConsoleCS);

            SetEvent(data->stopEvent);

            // Ждём команды от main
            HANDLE waitHandles[2] = { data->continueEvent, data->terminateEvent };
            DWORD waitResult = WaitForMultipleObjects(2, waitHandles, FALSE, INFINITE);

            if (waitResult == WAIT_OBJECT_0 + 1) // terminate
            {
                EnterCriticalSection(data->pCS);
                for (int i = 0; i < data->arraySize; ++i)
                    if ((*data->pArray)[i] == data->threadNumber)
                        (*data->pArray)[i] = 0;
                LeaveCriticalSection(data->pCS);
                return 0;
            }
            else // continue
            {
                markedCount = 0;
                ResetEvent(data->stopEvent);
            }
        }
        return 0;
    }
};

// -------------------------
//        ТЕСТЫ
// -------------------------
TEST(MarkerBasic, Test1_1_SingleThreadCorrectMarking)
{
    MarkerSimulation sim;
    ASSERT_TRUE(sim.Start(10, 1));
    sim.WaitAllBlocked();
    auto v = sim.GetArraySnapshot();

    int count = 0;
    for (int x : v) if (x == 1) count++;
    EXPECT_GT(count, 0);
    EXPECT_EQ(count, 10); // Все элементы должны быть помечены
}

TEST(MarkerBasic, Test1_2_TerminateWorks)
{
    MarkerSimulation sim;
    ASSERT_TRUE(sim.Start(10, 1));
    sim.WaitAllBlocked();

    // Проверяем что есть пометки перед завершением
    auto before = sim.GetArraySnapshot();
    int countBefore = 0;
    for (int x : before) if (x == 1) countBefore++;
    EXPECT_GT(countBefore, 0);

    sim.TerminateMarker(1);
    auto after = sim.GetArraySnapshot();

    for (int x : after)
        EXPECT_NE(x, 1);
}

TEST(MarkerConcurrency, Test2_1_NoRaceCondition)
{
    MarkerSimulation sim;
    int arraySize = 20;
    int numMarkers = 10;
    ASSERT_TRUE(sim.Start(arraySize, numMarkers));

    sim.WaitAllBlocked();
    auto arr = sim.GetArraySnapshot();

    int markedCount = 0;
    for (int val : arr)
    {
        EXPECT_TRUE(val == 0 || (val >= 1 && val <= numMarkers));
        if (val != 0) markedCount++;
    }

    EXPECT_LE(markedCount, arraySize);
    EXPECT_GT(markedCount, 0);
}

TEST(MarkerConcurrency, Test2_2_TerminateSequentially)
{
    MarkerSimulation sim;
    int arraySize = 30;
    int numMarkers = 5;
    ASSERT_TRUE(sim.Start(arraySize, numMarkers));

    for (int i = numMarkers; i >= 1; --i)
    {
        sim.WaitAllBlocked();
        sim.TerminateMarker(i);

        auto arr = sim.GetArraySnapshot();
        for (int val : arr)
            EXPECT_NE(val, i);

        if (i > 1) {
            sim.ContinueAll();
        }
    }

    auto finalArr = sim.GetArraySnapshot();
    for (int val : finalArr)
        EXPECT_EQ(val, 0);
}

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}