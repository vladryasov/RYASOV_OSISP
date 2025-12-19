#include <windows.h>
#include <iostream>
#include <vector>
#include <fstream>
#include <sstream>
#include <string>

struct ProcessTask {
    std::string command;   // Full command line to execute
    DWORD timeoutMs;       // How long to wait before killing (ms)
};

// Read tasks from file
std::vector<ProcessTask> LoadTasksFromFile(const std::string& filename) {
    std::vector<ProcessTask> tasks;
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "[X] Failed to open tasks file: " << filename << "\n";
        return tasks;
    }

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) continue;
        std::istringstream iss(line);
        std::string command;
        std::string timeoutStr;

        if (!std::getline(iss, command, ',')) continue;
        if (!std::getline(iss, timeoutStr)) continue;

        DWORD timeout = std::stoul(timeoutStr);
        tasks.push_back({ command, timeout });
    }
    return tasks;
}

// Start all processes
std::vector<PROCESS_INFORMATION> StartProcesses(const std::vector<ProcessTask>& tasks) {
    std::vector<PROCESS_INFORMATION> processes(tasks.size());

    for (size_t i = 0; i < tasks.size(); ++i) {
        STARTUPINFO si;
        ZeroMemory(&si, sizeof(si));
        si.cb = sizeof(si);
        ZeroMemory(&processes[i], sizeof(PROCESS_INFORMATION));

        std::cout << "[*] Starting process " << (i + 1)
            << " (" << tasks[i].command << ") with timeout "
            << tasks[i].timeoutMs / 1000 << "s\n";

        if (CreateProcess(
            NULL,
            (LPSTR)tasks[i].command.c_str(),
            NULL,
            NULL,
            FALSE,
            0,
            NULL,
            NULL,
            &si,
            &processes[i]))
        {
            std::cout << "[+] Process " << (i + 1) << " started. PID: "
                << processes[i].dwProcessId << "\n";
        }
        else {
            std::cout << "[X] Failed to start process " << (i + 1)
                << ". Error: " << GetLastError() << "\n";
        }
    }

    return processes;
}

// Monitor and close processes
void MonitorProcesses(const std::vector<ProcessTask>& tasks, std::vector<PROCESS_INFORMATION>& processes) {
    std::vector<HANDLE> handles;
    for (auto& pi : processes) handles.push_back(pi.hProcess);

    std::vector<bool> finished(processes.size(), false);

    DWORD start = GetTickCount();

    while (true) {
        // Ждём любой процесс с таймаутом 100 мс
        DWORD result = WaitForMultipleObjects(handles.size(), handles.data(), FALSE, 100);

        DWORD now = GetTickCount();
        bool allDone = true;

        for (size_t i = 0; i < processes.size(); ++i) {
            if (finished[i]) continue;

            allDone = false;

            DWORD elapsed = now - start;
            if (elapsed >= tasks[i].timeoutMs) {
                std::cout << "[!] Process " << (i + 1) << " timed out, terminating...\n";
                TerminateProcess(processes[i].hProcess, 0);
                finished[i] = true;
                CloseHandle(processes[i].hProcess);
                CloseHandle(processes[i].hThread);
            }
            else {
                DWORD waitResult = WaitForSingleObject(processes[i].hProcess, 0);
                if (waitResult == WAIT_OBJECT_0) {
                    std::cout << "[+] Process " << (i + 1) << " exited normally.\n";
                    finished[i] = true;
                    CloseHandle(processes[i].hProcess);
                    CloseHandle(processes[i].hThread);
                }
            }
        }

        if (allDone) break;
        Sleep(50); // небольшая пауза, чтобы не грузить CPU
    }
}

int main() {
    const std::string tasksFile = "tasks.txt";

    while (true) {
        // Load tasks from file
        std::vector<ProcessTask> tasks = LoadTasksFromFile(tasksFile);
        if (tasks.empty()) {
            std::cerr << "[X] No tasks loaded. Check the tasks file.\n";
            return 0;
        }

        // Start and monitor processes
        std::vector<PROCESS_INFORMATION> processes = StartProcesses(tasks);
        MonitorProcesses(tasks, processes);

        std::cout << "\n[*] All processes handled. Looping again in 5 seconds...\n";
        Sleep(5000);
    }

    return 0;
}

