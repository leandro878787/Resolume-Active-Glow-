#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <tlhelp32.h>
#include <string>
#include <thread>
#include <atomic>
#include <fstream>
#include <mutex>
#include <cwctype>

static HWND g_overlay = nullptr;
static HWND g_target = nullptr;
static std::atomic<bool> g_running{true};
static std::atomic<bool> g_visible{true};
static std::mutex g_logMutex;
static constexpr unsigned short OSC_PORT = 7001;

static void Log(const std::string& s) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    std::ofstream f("ActiveGlow-OSC.log", std::ios::app);
    if (f) f << s << "\n";
}
static std::string OscAddress(const char* data, int len) {
    if (len <= 0) return {};
    std::string s(data, data + len);
    auto end = s.find('\0');
    if (end != std::string::npos) s.resize(end);
    if (s.empty() || s[0] != '/') return {};
    return s;
}
static void OscThread() {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2,2), &wsa) != 0) { Log("ERRO: WSAStartup."); return; }
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET) { Log("ERRO: socket UDP."); WSACleanup(); return; }
    sockaddr_in addr{};
    addr.sin_family = AF_INET; addr.sin_port = htons(OSC_PORT); addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        Log("ERRO: porta UDP 7001 indisponível."); closesocket(sock); WSACleanup(); return;
    }
    Log("Escutando UDP/OSC na porta 7001.");
    char buffer[8192];
    while (g_running) {
        fd_set set; FD_ZERO(&set); FD_SET(sock, &set);
        timeval tv{0,250000};
        int ready = select(0, &set, nullptr, nullptr, &tv);
        if (ready > 0 && FD_ISSET(sock, &set)) {
            int n = recv(sock, buffer, sizeof(buffer), 0);
            if (n > 0) {
                auto address = OscAddress(buffer, n);
                Log((address.empty() ? "UDP recebido" : "OSC: " + address) + " | bytes=" + std::to_string(n));
            }
        }
    }
    closesocket(sock); WSACleanup();
}
static bool IsResolumeProcess(DWORD pid) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe); bool found = false;
    if (Process32FirstW(snap, &pe)) do {
        if (pe.th32ProcessID == pid) {
            std::wstring name = pe.szExeFile;
            for (auto& c : name) c = (wchar_t)towlower(c);
            found = name.find(L"arena.exe") != std::wstring::npos || name.find(L"resolume") != std::wstring::npos;
            break;
        }
    } while (Process32NextW(snap, &pe));
    CloseHandle(snap); return found;
}
static BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM) {
    if (!IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER)) return TRUE;
    DWORD pid = 0; GetWindowThreadProcessId(hwnd, &pid);
    if (pid && IsResolumeProcess(pid)) { g_target = hwnd; return FALSE; }
    return TRUE;
}
static HWND FindResolumeWindow() { g_target = nullptr; EnumWindows(EnumWindowsProc, 0); return g_target; }

// Teste de alinhamento: região aproximada da grade observada na captura do Arena.
// A próxima etapa substituirá esta área única pelo mapeamento individual de cada clip.
static void DrawOverlay(HWND hwnd) {
    PAINTSTRUCT ps{}; HDC dc = BeginPaint(hwnd, &ps);
    RECT r{}; GetClientRect(hwnd, &r);
    const int w = r.right - r.left;
    const int h = r.bottom - r.top;

    RECT grid{
        static_cast<LONG>(w * 0.218),
        static_cast<LONG>(h * 0.040),
        static_cast<LONG>(w * 0.688),
        static_cast<LONG>(h * 0.365)
    };

    HBRUSH brush = CreateSolidBrush(RGB(40,190,255));
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(40,190,255));
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    HGDIOBJ oldPen = SelectObject(dc, pen);
    Rectangle(dc, grid.left, grid.top, grid.right, grid.bottom);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(pen);
    DeleteObject(brush);

    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(40,190,255));
    RECT label = grid;
    label.bottom = label.top + 24;
    DrawTextW(dc, L"ACTIVE GLOW - ÁREA DA GRADE (TESTE)", -1, &label, DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    EndPaint(hwnd, &ps);
}
static LRESULT CALLBACK OverlayProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch(msg) {
    case WM_PAINT: DrawOverlay(hwnd); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_NCHITTEST: return HTTRANSPARENT;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    std::thread(OscThread).detach();
    WNDCLASSW wc{}; wc.lpfnWndProc=OverlayProc; wc.hInstance=instance; wc.lpszClassName=L"ResolumeActiveGlowOverlay";
    RegisterClassW(&wc);
    g_overlay=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
        wc.lpszClassName,L"Resolume Active Glow",WS_POPUP,0,0,100,100,nullptr,nullptr,instance,nullptr);
    if(!g_overlay){Log("ERRO: não criou a sobreposição.");g_running=false;return 1;}
    SetLayeredWindowAttributes(g_overlay,0,105,LWA_ALPHA); ShowWindow(g_overlay,SW_SHOWNOACTIVATE);
    Log("Iniciado. F8 mostra/oculta; ESC encerra.");
    MSG msg{};
    while(g_running) {
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT)g_running=false;TranslateMessage(&msg);DispatchMessageW(&msg);}
        if(GetAsyncKeyState(VK_ESCAPE)&1){g_running=false;break;}
        if(GetAsyncKeyState(VK_F8)&1){g_visible=!g_visible;if(!g_visible)ShowWindow(g_overlay,SW_HIDE);}
        HWND target=FindResolumeWindow();
        if(target&&g_visible&&IsWindowVisible(target)){
            RECT r{}; if(GetWindowRect(target,&r)){
                SetWindowPos(g_overlay,HWND_TOPMOST,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE|SWP_SHOWWINDOW);
                InvalidateRect(g_overlay,nullptr,TRUE);
            }
        } else ShowWindow(g_overlay,SW_HIDE);
        Sleep(40);
    }
    g_running=false; if(g_overlay)DestroyWindow(g_overlay); Log("Encerrado."); return 0;
}
