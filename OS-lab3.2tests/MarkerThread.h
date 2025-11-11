// MarkerThread.h
#ifndef MARKERTHREAD_H
#define MARKERTHREAD_H

#include <windows.h>

struct MarkerData {
    int threadNumber;
    int arraySize;
    int* globalArray;
    CRITICAL_SECTION* csArray;
    CRITICAL_SECTION* csConsole;
    HANDLE startEvent;
    HANDLE cannotContinueEvent;
    HANDLE terminateEvent;
    HANDLE continueEvent;
};

// Объявления функций
#ifdef __cplusplus
extern "C" {
#endif

    __declspec(dllexport) DWORD WINAPI MarkerThread(LPVOID param);
    __declspec(dllexport) void Working(int arraySize, int markerThreadsCount);

#ifdef __cplusplus
}
#endif

#endif // MARKERTHREAD_H