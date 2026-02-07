#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <ws2tcpip.h>
#include <winuser.h>

#pragma comment(lib, "ws2_32.lib")

int LFS_OUTGAUGE_PORT = -1;
int RPM_THRESHOLD = 0;
int IGNITION_DELAY = 10;

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

int floatBytesToInt(uint8_t *bytes) {
    float f;
    memcpy(&f, bytes, sizeof(float));
    return (int)f;
}

void tapIgnition() {

    HWND hwnd = FindWindowA(NULL, "Live for Speed"); // titre exact
    if (!hwnd) {
        printf("Window not found!\n");
        return;
    }

    WPARAM key = 0x49;

    PostMessage(hwnd, WM_KEYDOWN, key, 0);
    Sleep(20);
    PostMessage(hwnd, WM_KEYUP, key, 0);

    Sleep(IGNITION_DELAY);

    PostMessage(hwnd, WM_KEYDOWN, key, 0);
    Sleep(20);
    PostMessage(hwnd, WM_KEYUP, key, 0);

    return;
}

void get_last_error() {
    LPVOID lpMsgBuf;
    DWORD dw = GetLastError();

    if (FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER |
        FORMAT_MESSAGE_FROM_SYSTEM |
        FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL,
        dw,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        (LPTSTR) &lpMsgBuf,
        0, NULL) == 0
    ) {
        fprintf(stderr, "Getting error message failed!!!\n");
        exit(1);
    }

    fprintf(stderr, "Error: %s\n", (char*)lpMsgBuf);
    free(lpMsgBuf);
}

int routine() {

    WSADATA wsa;
    SOCKET sock;
    struct sockaddr_in addr;
    uint8_t buffer[1024];

    if (WSAStartup(MAKEWORD(2,2), &wsa) != 0) {
        printf("WSAStartup failed\n");
        return 1;
    }

    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == INVALID_SOCKET) {
        printf("Socket creation failed\n");
        return 1;
    }

    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(LFS_OUTGAUGE_PORT);

    if (bind(sock, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        printf("Bind failed\n");
        return 1;
    }

    int ready = 1;

    while (1) {

        int len = recv(sock, (char*)buffer, sizeof(buffer), 0);
        if (len < 20) continue;

        int rpm = floatBytesToInt(buffer + 16);

        if (rpm > RPM_THRESHOLD && ready) {
            ready = 0;
            tapIgnition();
        }

        if (rpm < RPM_THRESHOLD && !ready) {
            ready = 1;
        }
    }

    closesocket(sock);
    WSACleanup();

    return 0;
}

const char g_szClassName[] = "myWindowClass";

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
    LPSTR lpCmdLine, int nCmdShow)
{
    WNDCLASSEX wc;
    HWND hwnd;
    MSG Msg;

    wc.cbSize        = sizeof(WNDCLASSEX);
    wc.style         = 0;
    wc.lpfnWndProc   = WindowProc;
    wc.cbClsExtra    = 0;
    wc.cbWndExtra    = 0;
    wc.hInstance     = hInstance;
    wc.hIcon         = LoadIcon(NULL, IDI_APPLICATION);
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1);
    wc.lpszMenuName  = NULL;
    wc.lpszClassName = g_szClassName;
    wc.hIconSm       = LoadIcon(NULL, IDI_APPLICATION);

    if(!RegisterClassEx(&wc))
    {
        MessageBox(NULL, "Window Registration Failed!", "Error!",
            MB_ICONEXCLAMATION | MB_OK);
        return 0;
    }

    hwnd = CreateWindowEx(
        WS_EX_CLIENTEDGE,
        g_szClassName,
        "REV Limiter",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        NULL, NULL, hInstance, NULL);

    if(hwnd == NULL)
    {
        MessageBox(NULL, "Window Creation Failed!", "Error!",
            MB_ICONEXCLAMATION | MB_OK);
        return 0;
    }

    ShowWindow(hwnd, nCmdShow);

    while(GetMessage(&Msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&Msg);
        DispatchMessage(&Msg);
    }

    return 0;
}

DWORD WINAPI routineThread(LPVOID lpParam)
{
    routine();
    return 0;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    static HWND outgaugeText;
    static HWND fieldLfsOutgaugePort;
    static HWND fieldLfsOutgaugePortEnterButton;
    static HWND rpmsLimitText;
    static HWND exitButton;
    static HWND fieldRpmsLimit;
    static HWND ignitionDelayText;
    static HWND fieldIgnitionDelay;
    static HWND applyButton;

    switch (uMsg)
    {
    case WM_CREATE:

        outgaugeText = CreateWindow(
            "STATIC",
            "OutGauge port:",
            WS_CHILD | WS_VISIBLE,
            10, 10, 100, 20,
            hwnd,
            NULL,
            GetModuleHandle(NULL),
            NULL
        );
        fieldLfsOutgaugePort = CreateWindowEx(
            0,
            "EDIT",
            "",
            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_CENTER,
            10, 30, 100, 50,
            hwnd,
            (HMENU)1, // ID
            GetModuleHandle(NULL),
            NULL
        );
        SendMessage(fieldLfsOutgaugePort, EM_SETLIMITTEXT, 5, 0);
        fieldLfsOutgaugePortEnterButton = CreateWindow(
            "BUTTON",
            "Connect",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            10, 90, 100, 50,
            hwnd,
            (HMENU)2,
            GetModuleHandle(NULL),
            NULL
        );
        break;

    case WM_COMMAND:
    {
        // Button Connect clicked
        if(LOWORD(wParam) == 2)
        {
            char buffer[256];
            GetWindowText(fieldLfsOutgaugePort, buffer, sizeof(buffer));
            LFS_OUTGAUGE_PORT = atoi(buffer);
            if (LFS_OUTGAUGE_PORT < 1 || LFS_OUTGAUGE_PORT > 65535)
            {
                MessageBox(hwnd, "Invalid port number", "Error", MB_ICONERROR);
            }
            else 
            {
                DestroyWindow(outgaugeText);
                DestroyWindow(fieldLfsOutgaugePort);
                DestroyWindow(fieldLfsOutgaugePortEnterButton);
                exitButton = CreateWindow(
                    "BUTTON",
                    "Exit",
                    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                    10, 500, 100, 50,
                    hwnd,
                    (HMENU)3,
                    GetModuleHandle(NULL),
                    NULL
                );

                rpmsLimitText = CreateWindow(
                    "STATIC",
                    "RPMs limit:",
                    WS_CHILD | WS_VISIBLE,
                    10, 10, 100, 20,
                    hwnd,
                    NULL,
                    GetModuleHandle(NULL),
                    NULL
                );

                fieldRpmsLimit = CreateWindowEx(
                    0,
                    "EDIT",
                    "",
                    WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER,
                    10, 40, 100, 50,
                    hwnd,
                    (HMENU)4,
                    GetModuleHandle(NULL),
                    NULL
                );

                ignitionDelayText = CreateWindow(
                    "STATIC",
                    "Ignition delay (ms):",
                    WS_CHILD | WS_VISIBLE,
                    10, 100, 150, 20,
                    hwnd,
                    NULL,
                    GetModuleHandle(NULL),
                    NULL
                );

                fieldIgnitionDelay = CreateWindowEx(
                    0,
                    "EDIT",
                    "",
                    WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER,
                    10, 130, 100, 50,
                    hwnd,
                    (HMENU)5,
                    GetModuleHandle(NULL),
                    NULL
                );

                applyButton = CreateWindow(
                    "BUTTON",
                    "Apply",
                    WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                    10, 190, 100, 50,
                    hwnd,
                    (HMENU)6,          // ID du bouton
                    GetModuleHandle(NULL),
                    NULL
                );
                CreateThread(NULL, 0, routineThread, NULL, 0, NULL);
            }
        }

        // Button Exit clicked
        if(LOWORD(wParam) == 3) 
        {
            PostMessage(hwnd, WM_CLOSE, 0, 0);
        }
        
        // Button Apply clicked
        if(LOWORD(wParam) == 6) 
        {
            char buffer[64];

            GetWindowText(fieldRpmsLimit, buffer, sizeof(buffer));
            RPM_THRESHOLD = atoi(buffer);

            GetWindowText(fieldIgnitionDelay, buffer, sizeof(buffer));
            IGNITION_DELAY = atoi(buffer);
        }

        break;
    }

    case WM_CLOSE:
        DestroyWindow(hwnd);
        break;

    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int main(int argc, char **argv) {

    HINSTANCE hInstance = NULL;
    HINSTANCE hPrevInstance = 0;
    PSTR lpCmdLine = argv[1];
    int nCmdShow = 1;

    WinMain(hInstance, hPrevInstance, lpCmdLine, nCmdShow);

    return 0;
}