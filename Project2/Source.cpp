#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <windows.h>

// Глобальні змінні
CRITICAL_SECTION cs;
HANDLE hSemaphore;
HANDLE hEventPos;
HANDLE hMapShared; // Для спільної пам'яті між потоками
int* sharedMem;
int indexMem = 0;

// Прототипи
void PrintPositive();
void PrintNegative();
void MapDataToTextFile(const char* filename);
void GoThreads(int mode);

DWORD WINAPI ThreadNoSync(PVOID);
DWORD WINAPI ThreadCS(PVOID);
DWORD WINAPI ThreadEvent(PVOID);

int main()
{
    hMapShared = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(int) * 4000, L"LocalMem");
    sharedMem = (int*)MapViewOfFile(hMapShared, FILE_MAP_ALL_ACCESS, 0, 0, 0);

    hSemaphore = CreateSemaphore(NULL, 2, 2, NULL);

    printf("TASK 1: No Sync\n");
    indexMem = 0;
    GoThreads(0);
    MapDataToTextFile("task1_nosync.txt");
    system("pause");

    // Critical Section
    printf("\nTASK 2: Critical Section\n");
    indexMem = 0;
    InitializeCriticalSection(&cs);
    GoThreads(1);
    DeleteCriticalSection(&cs);
    MapDataToTextFile("task2_cs.txt");
    system("pause");

    // Events
    printf("\nTASK 3: Events\n");
    indexMem = 0;
    hEventPos = CreateEvent(NULL, FALSE, FALSE, NULL);
    GoThreads(2);
    MapDataToTextFile("task3_event.txt");

    // Очищення
    CloseHandle(hEventPos);
    UnmapViewOfFile(sharedMem);
    CloseHandle(hMapShared);
    CloseHandle(hSemaphore);

    printf("\nUpload file.\n");
    return 0;
}

//  Запис тексту через проекцію файлу
void MapDataToTextFile(const char* filename)
{
    char* textBuffer = (char*)malloc(30000 * sizeof(char));
    if (!textBuffer) return;

    int offset = 0;
    for (int i = 0; i < indexMem; i++) {
        // Записую число  як текст
        offset += sprintf(textBuffer + offset, "%d ", sharedMem[i]);
        if ((i + 1) % 20 == 0) offset += sprintf(textBuffer + offset, "\r\n");
    }

    HANDLE hFile = CreateFileA(filename, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) { free(textBuffer); return; }

    DWORD fileSize = (DWORD)strlen(textBuffer);

    HANDLE hMapping = CreateFileMapping(hFile, NULL, PAGE_READWRITE, 0, fileSize, NULL);
    if (hMapping) {
        void* pFileView = MapViewOfFile(hMapping, FILE_MAP_ALL_ACCESS, 0, 0, fileSize);
        if (pFileView) {
            // запис у файл через механізм проекції.
            memcpy(pFileView, textBuffer, fileSize);

           
            FlushViewOfFile(pFileView, fileSize);
            UnmapViewOfFile(pFileView);
        }
        CloseHandle(hMapping);
    }
    CloseHandle(hFile);
    free(textBuffer);
    printf("\n[OK] File '%s' written  MapViewOfFile.\n", filename);
}

DWORD WINAPI ThreadNoSync(PVOID param) {
    int x = *(int*)param;
    WaitForSingleObject(hSemaphore, INFINITE);
    if (x > 0) PrintPositive(); else PrintNegative();
    ReleaseSemaphore(hSemaphore, 1, NULL);
    return 0;
}

DWORD WINAPI ThreadCS(PVOID param) {
    int x = *(int*)param;
    WaitForSingleObject(hSemaphore, INFINITE);
    EnterCriticalSection(&cs);
    if (x > 0) PrintPositive(); else PrintNegative();
    LeaveCriticalSection(&cs);
    ReleaseSemaphore(hSemaphore, 1, NULL);
    return 0;
}

DWORD WINAPI ThreadEvent(PVOID param) {
    int x = *(int*)param;
    WaitForSingleObject(hSemaphore, INFINITE);
    if (x < 0) {
        PrintNegative();
        SetEvent(hEventPos);
    }
    else {
        WaitForSingleObject(hEventPos, INFINITE);
        PrintPositive();
    }
    ReleaseSemaphore(hSemaphore, 1, NULL);
    return 0;
}

void PrintPositive() {
    for (int i = 1; i <= 500; i++) {
        printf("%d ", i);
        sharedMem[indexMem++] = i;
        Sleep(1);
    }
}

void PrintNegative() {
    for (int i = -1; i >= -500; i--) {
        printf("%d ", i);
        sharedMem[indexMem++] = i;
        Sleep(1);
    }
}

void GoThreads(int mode) {
    DWORD id[2]; HANDLE threads[2]; int params[2] = { 1, -1 };
    for (int i = 0; i < 2; i++) {
        if (mode == 1) threads[i] = CreateThread(NULL, 0, ThreadCS, &params[i], CREATE_SUSPENDED, &id[i]);
        else if (mode == 2) threads[i] = CreateThread(NULL, 0, ThreadEvent, &params[i], CREATE_SUSPENDED, &id[i]);
        else threads[i] = CreateThread(NULL, 0, ThreadNoSync, &params[i], CREATE_SUSPENDED, &id[i]);
    }
    SetThreadPriority(threads[0], THREAD_PRIORITY_ABOVE_NORMAL);
    SetThreadPriority(threads[1], THREAD_PRIORITY_BELOW_NORMAL);
    ResumeThread(threads[0]); ResumeThread(threads[1]);
    WaitForMultipleObjects(2, threads, TRUE, INFINITE);
    for (int i = 0; i < 2; i++) CloseHandle(threads[i]);
}