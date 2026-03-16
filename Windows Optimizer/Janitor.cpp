#include <windows.h>
#include <tlhelp32.h>
#include <iostream>
#include <vector>
#include <string>
#include "Janitor.h"
#include <psapi.h>
#include <winsvc.h>

struct StartupItem {
	std::string name;
	std::string path;
};

void ListAllProcesses() {
	// Take a snapshot of all windows processes
	HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (hSnapshot == INVALID_HANDLE_VALUE) return;

	PROCESSENTRY32 pe;
	pe.dwSize = sizeof(PROCESSENTRY32);

	// walk through processes
	if (Process32First(hSnapshot, &pe)) {
		do {
			// pe.szExeFile is the name (e.g "chrome.exe")
			std::wcout << L"System running: " << pe.szExeFile << std::endl;
		} while (Process32Next(hSnapshot, &pe));
	}
	CloseHandle(hSnapshot);
}

void PurgeProcesses() {
	// These are examples; be careful not to kill critical system tasks!
	// /F means Force, /IM means Image Name
	
	// 1. Kill all unwanted tasks running
	//                           || add lines and change this to kill other processes
	//							 \/ you can find them in the task manager ( right click the bar below and click task manager)
	system("taskkill /F /IM " "msedge.exe" " /T > nul 2>&1");
	system("taskkill /F /IM " "Chrome.exe" " /T > nul 2>&1");
	system("taskkill /F /IM " "GameBarPresenceWriter.exe.exe" " /T > nul 2>&1");
	//system("taskkill /F /IM " "Brave.exe" " /T > nul 2>&1");

	// 2. Clear User Temp (%temp%)
	// /q = quiet, /f = force, /s = subdirectories
	// We use 'pushd' to move into the folder and clear everything inside it
	system("pushd %temp% && (rd /s /q . 2>nul & del /f /s /q * 2>nul)");

	// 3. Clear System Temp (C:\Windows\Temp)
	system("pushd C:\\Windows\\Temp && (rd /s /q . 2>nul & del /f /s /q * 2>nul)");

	// 4. Clear Windows Prefetch
	system("del /f /s /q C:\\Windows\\Prefetch\\* > nul 2>&1");
}

void FlushRAM() {
	// Get a list of all process IDs running on the system
	DWORD aProcesses[1024], cbNeeded, cProcesses;
	if (!EnumProcesses(aProcesses, sizeof(aProcesses), &cbNeeded)) return;

	// Calculate how many process identifiers were returned
	cProcesses = cbNeeded / sizeof(DWORD);

	for (unsigned int i = 0; i < cProcesses; i++) {
		if (aProcesses[i] != 0) {
			// Try to open the process with permissions to limit its memory
			HANDLE  hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_SET_QUOTA, FALSE, aProcesses[i]);

			if (hProcess != NULL) {
				// This line will flush the RAM for that process
				EmptyWorkingSet(hProcess);
				CloseHandle(hProcess);
			}
		}
	}
}

void SetUltimatePerformance() {
	// This is a custom GUID 
	// It will stay the same every time you run the program.
	const char* AppPlanGUID = "99999999-9999-9999-9999-999999999999";
	const char* ultimateTemplate = "e9a42b02-d5df-448d-aa00-03f14749eb61";

	// 1. Try to set it active. 
	// If it exists, this works and we are done.
	std::string setCmd = "powercfg /setactive " + std::string(AppPlanGUID);
	if (system(setCmd.c_str()) != 0) {
		// 2. If it failed (result != 0), the plan doesn't exist. 
		// We create it using our specific GUID.
		std::string importCmd = "powercfg -duplicatescheme " + std::string(ultimateTemplate) + " " + std::string(AppPlanGUID);
		system(importCmd.c_str());

		// 3. Now activate the one we just created
		system(setCmd.c_str());
	}
}

void SetBalancedPerformance() {
	// 381b4222-f694-41f0-9685-ff5bb260df2e is the GUID for standard 'Balanced'
	system("powercfg /setactive 381b4222-f694-41f0-9685-ff5bb260df2e");
}

std::vector<StartupItem> GetStartupApps() {
	std::vector<StartupItem> items;
	HKEY hKey;
	// We open the "Run" key in the Registry
	if (RegOpenKeyExA(HKEY_CURRENT_USER, "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
		char valueName[1024];
		BYTE valueData[1024];
		DWORD nameSize, dataSize, type;

		for (int i = 0; ; i++) {
			nameSize = sizeof(valueName);
			dataSize = sizeof(valueData);
			// we (enumerate) loop through every entry in the folder
			if (RegEnumValueA(hKey, i, valueName, &nameSize, NULL, &type, valueData, &dataSize) != ERROR_SUCCESS)
				break;

			items.push_back({ valueName, (char*)valueData });
		}
		RegCloseKey(hKey);
	}
	return items;
}

void DisableStartupApp(std::string appName) {
	HKEY hKey;
	if (RegOpenKeyExA(HKEY_CURRENT_USER, "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
		// This deletes the specific entry by its name (e.g., "Discord")
		RegDeleteValueA(hKey, appName.c_str());
		RegCloseKey(hKey);
	}

}



float GetRAMUsage() {
	MEMORYSTATUSEX memInfo;
	memInfo.dwLength = sizeof(MEMORYSTATUSEX);
	GlobalMemoryStatusEx(&memInfo);

	// Return the percentage of physical memory in use (0.0 to 100.0)
	return (float)memInfo.dwMemoryLoad;
}

bool ManageService(const char* serviceName, bool start) {
	SC_HANDLE scm = OpenSCManager(NULL, NULL, SC_MANAGER_ALL_ACCESS);
	if (!scm) return false;

	SC_HANDLE svc = OpenServiceA(scm, serviceName, SERVICE_STOP | SERVICE_START | SERVICE_QUERY_STATUS);
	if (!svc) {
		CloseServiceHandle(scm);
		return false;
	}

	SERVICE_STATUS status;
	if (start) {
		StartService(svc, 0, NULL);
	}
	else {
		ControlService(svc, SERVICE_CONTROL_STOP, &status);
	}

	CloseServiceHandle(svc);
	CloseServiceHandle(scm);
	return true;
}

void DeepClean() {// 1. Windows Update Cleanup (Clears the 'SoftwareDistribution' folder)
	// We stop the update service first, clear it, then restart it.
	system("net stop wuauserv > nul 2>&1");
	system("del /f /s /q %systemroot%\\SoftwareDistribution\\Download\\* > nul 2>&1");
	system("net start wuauserv > nul 2>&1");

	// 2. DISM Cleanup (The heavy hitter)
	// This removes old versions of Windows components that are no longer needed.
	// This can take 1-2 minutes to finish.
	system("dism /online /cleanup-image /startcomponentcleanup /resetbase > nul 2>&1");

	// 3. Clear Thumbnail Cache
	system("del /f /s /q %LocalAppData%\\Microsoft\\Windows\\Explorer\\thumbcache_*.db > nul 2>&1");

	// 4. Empty the Recycle Bin (All drives)
	system("rd /s /q %systemdrive%\\$Recycle.Bin > nul 2>&1");
}