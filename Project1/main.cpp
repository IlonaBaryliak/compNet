#include <windows.h>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char* argv[]) {
    // 1. Перевірка на унікальність екземпляра  
    // Створюємо іменований м'ютекс.
    HANDLE hSingleInstance = CreateMutexA(NULL, TRUE, "Global\\MyUniqueAppMutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        std::cout << "Another instance is already running. Exiting..." << std::endl;
        if (hSingleInstance) CloseHandle(hSingleInstance);
        return 0;
    }
    //Налаштування спадковості
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;//дозволяє дочірнім процесам успадковувати дескриптори

    // 2. Створення об'єктів синхронізації
    // Анонімний м'ютекс для запобігання перемішуванню тексту від різних процесів у консолі
    HANDLE hAnonMutex = CreateMutexA(&sa, FALSE, NULL);
    // Семафор: встановлює ліміт — одночасно можуть працювати не більше 3-х процесів
    HANDLE hSemaphore = CreateSemaphoreA(&sa, 3, 3, NULL);

    // 3. Запуск 10 дочірніх процесів
    const int numProcesses = 10;
    HANDLE processHandles[numProcesses];

    std::cout << "Parent: Starting 10 child processes..." << std::endl;

    for (int i = 0; i < numProcesses; i++) {
        // Дескриптори передаються як числа через командний рядок
        std::string cmdLine = "child.exe " + std::to_string(i) + " "
            + std::to_string((unsigned long long)hAnonMutex) + " "
            + std::to_string((unsigned long long)hSemaphore);

        STARTUPINFOA si = { sizeof(si) };
        PROCESS_INFORMATION pi;

        // П'ятий параметр (TRUE) вказує системі передати успадковані дескриптори дочірньому процесу
        if (CreateProcessA(NULL, (LPSTR)cmdLine.c_str(), NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
            processHandles[i] = pi.hProcess; // Зберігаємо дескриптор процесу для подальшої перевірки
            CloseHandle(pi.hThread);        // Дескриптор потоку нам не потрібен, закриваємо його
        }
        else {
            std::cerr << "Error creating process " << i << ". Code: " << GetLastError() << std::endl;
            processHandles[i] = NULL;
        }
    }

    // 4. Очікування 5 секунд за допомогою таймера 
    HANDLE hTimer = CreateWaitableTimerA(NULL, TRUE, NULL);
    LARGE_INTEGER liDueTime;
    // Від'ємне значення означає відносний час 
    liDueTime.QuadPart = -50000000LL;// 5 секунд
    SetWaitableTimer(hTimer, &liDueTime, 0, NULL, NULL, 0);

    std::cout << "\nParent: Waiting 5 seconds via Waitable Timer..." << std::endl;
    // Головний процес засинає, поки об'єкт таймера не перейде в сигнальний стан
    WaitForSingleObject(hTimer, INFINITE);

    // 5. Фінальна перевірка стану дочірніх процесів
    std::cout << "\nProcess Status Report (after 5s)" << std::endl;
    for (int i = 0; i < numProcesses; i++) {
        if (processHandles[i] == NULL) continue;

        // Перевіряємо стан процесу
        DWORD res = WaitForSingleObject(processHandles[i], 0);
        if (res == WAIT_OBJECT_0) {//означає, що процес завершився (об'єкт у сигнальному стані)
            std::cout << "Process [" << i << "]: FINISHED" << std::endl;
        }
        else {
            std::cout << "Process [" << i << "]: STILL RUNNING" << std::endl;
        }
        // Закриваю дескриптор процесу після перевірки
        CloseHandle(processHandles[i]);
    }
    CloseHandle(hAnonMutex);
    CloseHandle(hSemaphore);
    CloseHandle(hTimer);
    CloseHandle(hSingleInstance);

    std::cout << "\nParent: Work completed." << std::endl;
    system("pause"); 
    return 0;
}