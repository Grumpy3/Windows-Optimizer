#pragma once
#include <vector>

struct StartupItem;

void ListAllProcesses();
void PurgeProcesses();
void FlushRAM();
void SetUltimatePerformance();
void SetBalancedPerformance();
std::vector<StartupItem> GetStartupApps();
void DisableStartupApp(std::string appName);
bool ManageService(const char* serviceName, bool start);
void DeepClean();


float GetRAMUsage();