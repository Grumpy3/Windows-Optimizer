#include <vector>
#include <string>
#include "ImGui/imgui.h"
#include "ImGui/imgui_impl_win32.h"
#include "ImGui/imgui_impl_dx11.h"
#include <d3d11.h>
#include <tchar.h>
#include "Janitor.h"

struct StartupItem {
    std::string name;
    std::string path;
};


// Global DirectX 11 Variables
static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

// Forward declarations of helper functions
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static char status[128] = "Waiting for user...";

// place to store last 100 RAM readings
static float ramValues[100] = { 0 };
static int valuesOffset = 0;
static double refreshTimer = 0.0;

// Main Entry Point
int main(int, char**)
{
    // 1. Create Application Window (Win32)
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"GamerJanitorClass", nullptr };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(wc.lpszClassName, L"Gamer Janitor v1.0", WS_OVERLAPPEDWINDOW, 100, 100, 1280, 800, nullptr, nullptr, wc.hInstance, nullptr);

    // 2. Initialize DirectX 11
    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    // 3. Show the window
    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    // 4. Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Setup Style (Dark Mode for Gamers)
    ImGui::StyleColorsDark();

    // Setup Platform/Renderer backends
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    // Main Loop
    bool done = false;
    while (!done)
    {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done) break;

        // Start the Dear ImGui frame
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // --- [ TOOL UI START ] ---
        {
            ImGui::Begin("Dashboard");
            ImGui::Text("System Status: Active");
            ImGui::Separator();

            if (ImGui::Button("Purge Background Tasks", ImVec2(200, 50))) {
                PurgeProcesses();
                strcpy_s(status, "Purge Complete! Resources freed.");
            }
            ImGui::Text("Status: %s", status);

            // RAM flushing
            if (ImGui::Button("Flush RAM", ImVec2(200, 50))) {
                FlushRAM();
            }

            // RAM Graph

            // 1. Logic to update the data
            if (ImGui::GetTime() > refreshTimer) {
                ramValues[valuesOffset] = GetRAMUsage();
                valuesOffset = (valuesOffset + 1) % 100; // Loop back to start of array
                refreshTimer = ImGui::GetTime() + 0.2; // Update everu 200ms
            }

            // 2. Draw the graph
            ImGui::Text("Live RAM Usage (%%)");
            ImGui::PlotLines("##RAMGraph", ramValues, 100, valuesOffset, "Usage (%)", 0.0f, 100.0f, ImVec2(0, 80));

            // Show the current number clearly

            ImGui::SameLine();
            ImGui::Text("%.1f%%", ramValues[(valuesOffset - 1 + 100) % 100]);

            // Toggle through powermodes

            static int powerMode = 0;

            ImGui::Text("Power Optimization");
            if (ImGui::RadioButton("Balanced (Deafult)", &powerMode, 0)) {
                SetBalancedPerformance();
            }
            ImGui::SameLine();
            if (ImGui::RadioButton("Ultimate Performance", &powerMode, 1)) {
                SetUltimatePerformance();
            }

            if (powerMode == 1) {
                ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "High power mode ON!");
            }

            static std::vector<StartupItem> myApps = GetStartupApps();
            ImGui::SeparatorText("Startup Manager");
            if (ImGui::Button("Refresh List")) { myApps = GetStartupApps(); }

            ImGui::BeginChild("Apps: ", ImVec2(0, 100), true);
            for (int i = 0; i < myApps.size(); i++) {
                ImGui::PushID(i); // Giv each row unique ID so buttons dont conflict

                ImGui::Text("%s", myApps[i].name.c_str());
                ImGui::SameLine();

                if (ImGui::SmallButton("Disable")) {
                    DisableStartupApp(myApps[i].name);
                    myApps = GetStartupApps(); // Refresh the list immediately
                }

                ImGui::TextDisabled(" Path: %s", myApps[i].path.c_str());
                ImGui::Separator();

                ImGui::PopID();
            }
            ImGui::EndChild();
            
            // Service Optimizer
            ImGui::SeparatorText("Service Optimizer");

            auto DrawServiceControl = [](const char* label, const char* internalName) {
                ImGui::Text("%s:", label);
                ImGui::SameLine(200);
                if (ImGui::SmallButton((std::string("Stop##") + internalName).c_str())) {
                    ManageService(internalName, false);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton((std::string("Start##") + internalName).c_str())) {
                    ManageService(internalName, true);
                }
                };

            DrawServiceControl("Print Spooler", "Spooler");
            DrawServiceControl("Telemetry", "DiagTrack");
            DrawServiceControl("SysMain (Superfetch)", "SysMain");

            // DeepClean
            static bool isCleaning = false;

            ImGui::SeparatorText("Advanced Maintenance");

            if (ImGui::Button("Run Deep Clean (Takes 1-2 mins)", ImVec2(250, 40))) {
                isCleaning = true;
                // We use a small trick: DeepClean() will block the UI until done.
                // For a GitHub-ready app, this is okay for now, but usually you'd use a thread.
                DeepClean();
                isCleaning = false;
            }

            if (isCleaning) {
                ImGui::TextColored(ImVec4(1, 1, 0, 1), "Deep Cleaning in progress... Please wait.");
            }

            ImGui::End();
        }
        // --- [ TOOL UI END ] ---

        // Rendering
        const float clear_color_with_alpha[4] = { 0.1f, 0.1f, 0.1f, 1.00f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui::Render();
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        g_pSwapChain->Present(1, 0); // Present with vsync
    }

    // Cleanup
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return 0;
}

// Helper functions for DirectX 11 (Standard Boilerplate)
bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res != S_OK) return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D() {
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget() {
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

// Forward declare message handler from imgui_impl_win32.cpp
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg) {
    case WM_SIZE:
        if (g_pd3dDevice != nullptr && wParam != SIZE_MINIMIZED) {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xFFF0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}