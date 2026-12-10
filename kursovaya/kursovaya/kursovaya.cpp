// Курсовая работа, тема 24: задача об инфекции стригущего лишая.
// Моделирование распространения инфекции по участку кожи N x N клеток.
// Приложение Windows на C++ (Win32 API).

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <string>
#include <vector>
#include <cwchar>
#include "SkinModel.h"

#ifdef _MSC_VER
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

// Идентификаторы элементов управления
#define ID_SIZE      201
#define ID_PROB      202
#define ID_SICK      203
#define ID_IMMUNE    204
#define ID_DIAGONAL  205
#define ID_START     206
#define ID_STEP      207
#define ID_RESET     208
#define ID_SPEED     209
#define TIMER_ID      1

// Цвета состояний клетки
const COLORREF COLOR_HEALTHY = RGB(222, 240, 214);
const COLORREF COLOR_INFECTED = RGB(205, 40, 40);
const COLORREF COLOR_IMMUNE = RGB(95, 125, 210);
const COLORREF COLOR_GRID = RGB(170, 180, 170);

// Область поля и области графика в окне
const RECT FIELD = { 10, 10, 650, 650 };
const RECT CHART = { 670, 470, 1090, 650 };

const int SPEEDS[] = { 800, 400, 150, 50 };   // интервал таймера, мс

// ---------- Состояние приложения ----------
SkinModel model;
History history;
bool running = false;
int sickTime = 6, immuneTime = 4;

HWND hWndMain, hSize, hProb, hSick, hImmune, hDiagonal, hStart, hSpeed;
HWND hTime, hInfected, hImmuneCnt, hHealthy, hPeak, hMessage;
HFONT hFont;
HWND hLegend[3];          // цветные квадратики легенды
HBRUSH legendBrush[3];

// ---------- Вспомогательные функции ----------

HWND addControl(const wchar_t* cls, const wchar_t* text, DWORD style,
    int x, int y, int w, int h, int id, DWORD exStyle = 0) {
    HWND c = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h,
        hWndMain, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)hFont, TRUE);
    return c;
}

std::wstring readText(HWND h) {
    wchar_t buf[64];
    GetWindowTextW(h, buf, 64);
    return buf;
}

// Целое число из поля ввода; false, если введено не число
bool readInt(HWND h, int& value) {
    std::wstring s = readText(h);
    if (s.empty()) return false;
    wchar_t* end;
    value = (int)wcstol(s.c_str(), &end, 10);
    return *end == L'\0';
}

// Дробное число; разрешаем и точку, и запятую
bool readDouble(HWND h, double& value) {
    std::wstring s = readText(h);
    for (wchar_t& ch : s) if (ch == L',') ch = L'.';
    if (s.empty()) return false;
    wchar_t* end;
    value = wcstod(s.c_str(), &end);
    return *end == L'\0';
}

void warn(const wchar_t* text) {
    MessageBoxW(hWndMain, text, L"Проверка параметров", MB_OK | MB_ICONWARNING);
}

void setLabel(HWND h, const wchar_t* fmt, int value) {
    wchar_t buf[96];
    swprintf_s(buf, fmt, value);
    SetWindowTextW(h, buf);
}

// Обновление счётчиков справа
void showCounts() {
    Counts k = model.counts();
    int total = model.size() * model.size();
    wchar_t buf[96];
    setLabel(hTime, L"Время: %d", model.time());
    swprintf_s(buf, L"Заражённые: %d (%.1f %%)", k.infected, 100.0 * k.infected / total);
    SetWindowTextW(hInfected, buf);
    swprintf_s(buf, L"Невосприимчивые: %d (%.1f %%)", k.immune, 100.0 * k.immune / total);
    SetWindowTextW(hImmuneCnt, buf);
    swprintf_s(buf, L"Здоровые: %d (%.1f %%)", k.healthy, 100.0 * k.healthy / total);
    SetWindowTextW(hHealthy, buf);
    int when;
    int peak = history.peak(when);
    swprintf_s(buf, L"Пик заражения: %d клеток (время %d)", peak, when);
    SetWindowTextW(hPeak, buf);
}

void redraw() {
    InvalidateRect(hWndMain, &FIELD, FALSE);
    InvalidateRect(hWndMain, &CHART, FALSE);
}

void setRunning(bool on) {
    running = on;
    if (on) {
        int idx = (int)SendMessageW(hSpeed, CB_GETCURSEL, 0, 0);
        SetTimer(hWndMain, TIMER_ID, SPEEDS[idx < 0 ? 1 : idx], NULL);
        SetWindowTextW(hStart, L"Пауза");
    }
    else {
        KillTimer(hWndMain, TIMER_ID);
        SetWindowTextW(hStart, L"Пуск");
    }
}

// Чтение параметров и создание нового участка кожи
bool resetModel() {
    int n, sick, immune;
    double p;
    if (!readInt(hSize, n) || !SkinModel::isValidSize(n)) {
        warn(L"Размер участка N должен быть нечётным числом от 3 до 101.");
        return false;
    }
    if (!readDouble(hProb, p) || p < 0 || p > 1) {
        warn(L"Вероятность заражения должна быть числом от 0 до 1.");
        return false;
    }
    if (!readInt(hSick, sick) || sick < 1 || sick > 50 ||
        !readInt(hImmune, immune) || immune < 1 || immune > 50) {
        warn(L"Сроки болезни и иммунитета должны быть целыми числами от 1 до 50.");
        return false;
    }
    bool diag = SendMessageW(hDiagonal, BM_GETCHECK, 0, 0) == BST_CHECKED;

    setRunning(false);
    sickTime = sick;
    immuneTime = immune;
    model.setup(n, p, sick, immune, diag);
    history.clear();
    history.add(model.counts());
    SetWindowTextW(hMessage, L"Заражена центральная клетка. Нажмите «Пуск» или «Шаг».");
    showCounts();
    redraw();
    return true;
}

// Один шаг моделирования
void doStep() {
    if (model.isOver()) {
        setRunning(false);
        return;
    }
    model.step();
    history.add(model.counts());
    showCounts();
    if (model.isOver()) {
        setRunning(false);
        wchar_t buf[96];
        swprintf_s(buf, L"Инфекция прекратилась. Время моделирования: %d.", model.time());
        SetWindowTextW(hMessage, buf);
    }
    redraw();
}

// Размер клетки в точках и левый верхний угол поля (поле выравнивается по центру)
int cellSize(int& x0, int& y0) {
    int n = model.size();
    int side = FIELD.right - FIELD.left;
    int cs = side / n;
    x0 = FIELD.left + (side - cs * n) / 2;
    y0 = FIELD.top + (side - cs * n) / 2;
    return cs;
}

// Цвет заражённой клетки темнеет по мере течения болезни
COLORREF cellColor(const Cell& c) {
    if (c.state == CellState::Healthy) return COLOR_HEALTHY;
    if (c.state == CellState::Immune) return COLOR_IMMUNE;
    int k = sickTime > 1 ? 90 * c.timer / (sickTime - 1) : 0;
    return RGB(GetRValue(COLOR_INFECTED) + 40 - k / 2, GetGValue(COLOR_INFECTED) + 40 - k / 3,
        GetBValue(COLOR_INFECTED) + 40 - k / 3);
}

// ---------- Рисование ----------

void drawField(HDC hdc) {
    int w = FIELD.right - FIELD.left, h = FIELD.bottom - FIELD.top;
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    RECT all = { 0, 0, w, h };
    FillRect(mem, &all, (HBRUSH)GetStockObject(WHITE_BRUSH));

    int x0, y0;
    int cs = cellSize(x0, y0);
    x0 -= FIELD.left;
    y0 -= FIELD.top;
    int n = model.size();

    for (int r = 0; r < n; r++)
        for (int c = 0; c < n; c++) {
            HBRUSH br = CreateSolidBrush(cellColor(model.at(r, c)));
            RECT cell = { x0 + c * cs, y0 + r * cs, x0 + (c + 1) * cs, y0 + (r + 1) * cs };
            FillRect(mem, &cell, br);
            DeleteObject(br);
        }

    // Сетка, если клетки достаточно крупные
    if (cs >= 6) {
        HPEN pen = CreatePen(PS_SOLID, 1, COLOR_GRID);
        HGDIOBJ old = SelectObject(mem, pen);
        for (int i = 0; i <= n; i++) {
            MoveToEx(mem, x0 + i * cs, y0, NULL);
            LineTo(mem, x0 + i * cs, y0 + n * cs);
            MoveToEx(mem, x0, y0 + i * cs, NULL);
            LineTo(mem, x0 + n * cs, y0 + i * cs);
        }
        SelectObject(mem, old);
        DeleteObject(pen);
    }

    BitBlt(hdc, FIELD.left, FIELD.top, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

// График доли клеток каждого вида по времени (последние 300 шагов)
void drawChart(HDC hdc) {
    int w = CHART.right - CHART.left, h = CHART.bottom - CHART.top;
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);
    HGDIOBJ oldFont = SelectObject(mem, hFont);

    RECT all = { 0, 0, w, h };
    FillRect(mem, &all, (HBRUSH)GetStockObject(WHITE_BRUSH));
    FrameRect(mem, &all, (HBRUSH)GetStockObject(GRAY_BRUSH));
    SetBkMode(mem, TRANSPARENT);

    const int left = 36, top = 8, right = w - 8, bottom = h - 22;
    SetTextColor(mem, RGB(90, 90, 90));
    TextOutW(mem, 4, top - 2, L"100%", 4);
    TextOutW(mem, 14, bottom - 14, L"0%", 2);
    TextOutW(mem, left, bottom + 3, L"время", 5);
    HPEN axis = CreatePen(PS_SOLID, 1, RGB(150, 150, 150));
    HGDIOBJ oldPen = SelectObject(mem, axis);
    MoveToEx(mem, left, top, NULL);
    LineTo(mem, left, bottom);
    LineTo(mem, right, bottom);

    const std::vector<Counts>& d = history.items();
    int total = model.size() * model.size();
    int count = (int)d.size();
    int first = count > 300 ? count - 300 : 0;
    int shown = count - first;
    if (shown >= 2 && total > 0) {
        COLORREF colors[3] = { RGB(80, 160, 70), COLOR_INFECTED, COLOR_IMMUNE };
        std::vector<POINT> pts(shown);
        for (int line = 0; line < 3; line++) {
            for (int i = 0; i < shown; i++) {
                const Counts& k = d[first + i];
                int v = line == 0 ? k.healthy : (line == 1 ? k.infected : k.immune);
                pts[i].x = left + (right - left) * i / (shown - 1);
                pts[i].y = bottom - (bottom - top) * v / total;
            }
            HPEN pen = CreatePen(PS_SOLID, 2, colors[line]);
            SelectObject(mem, pen);
            Polyline(mem, pts.data(), shown);
            SelectObject(mem, axis);
            DeleteObject(pen);
        }
    }
    SelectObject(mem, oldPen);
    DeleteObject(axis);

    BitBlt(hdc, CHART.left, CHART.top, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldFont);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

// ---------- Создание окна ----------

void createControls() {
    hFont = CreateFontW(-15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
        CLEARTYPE_QUALITY, 0, L"Segoe UI");

    addControl(L"BUTTON", L"Параметры модели", BS_GROUPBOX, 670, 6, 420, 182, 0);
    addControl(L"STATIC", L"Размер участка N (нечётное):", 0, 684, 34, 230, 22, 0);
    hSize = addControl(L"EDIT", L"21", ES_NUMBER | ES_CENTER, 990, 30, 86, 26, ID_SIZE, WS_EX_CLIENTEDGE);
    addControl(L"STATIC", L"Вероятность заражения соседа:", 0, 684, 66, 230, 22, 0);
    hProb = addControl(L"EDIT", L"0.5", ES_CENTER, 990, 62, 86, 26, ID_PROB, WS_EX_CLIENTEDGE);
    addControl(L"STATIC", L"Срок болезни, ед. времени:", 0, 684, 98, 230, 22, 0);
    hSick = addControl(L"EDIT", L"6", ES_NUMBER | ES_CENTER, 990, 94, 86, 26, ID_SICK, WS_EX_CLIENTEDGE);
    addControl(L"STATIC", L"Срок иммунитета, ед. времени:", 0, 684, 130, 230, 22, 0);
    hImmune = addControl(L"EDIT", L"4", ES_NUMBER | ES_CENTER, 990, 126, 86, 26, ID_IMMUNE, WS_EX_CLIENTEDGE);
    hDiagonal = addControl(L"BUTTON", L"Заражать и соседей по диагонали", BS_AUTOCHECKBOX,
        684, 158, 390, 24, ID_DIAGONAL);

    addControl(L"BUTTON", L"Управление", BS_GROUPBOX, 670, 196, 420, 116, 0);
    hStart = addControl(L"BUTTON", L"Пуск", BS_PUSHBUTTON, 684, 222, 124, 32, ID_START);
    addControl(L"BUTTON", L"Шаг", BS_PUSHBUTTON, 818, 222, 124, 32, ID_STEP);
    addControl(L"BUTTON", L"Сброс", BS_PUSHBUTTON, 952, 222, 124, 32, ID_RESET);
    addControl(L"STATIC", L"Скорость:", 0, 684, 272, 80, 22, 0);
    hSpeed = addControl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 770, 266, 170, 200, ID_SPEED);
    const wchar_t* names[] = { L"Медленно", L"Средне", L"Быстро", L"Очень быстро" };
    for (int i = 0; i < 4; i++) SendMessageW(hSpeed, CB_ADDSTRING, 0, (LPARAM)names[i]);
    SendMessageW(hSpeed, CB_SETCURSEL, 1, 0);

    addControl(L"BUTTON", L"Состояние участка", BS_GROUPBOX, 670, 320, 420, 142, 0);
    hTime = addControl(L"STATIC", L"", 0, 684, 344, 390, 22, 0);
    hInfected = addControl(L"STATIC", L"", 0, 706, 368, 370, 22, 0);
    hImmuneCnt = addControl(L"STATIC", L"", 0, 706, 392, 370, 22, 0);
    hHealthy = addControl(L"STATIC", L"", 0, 706, 416, 370, 22, 0);
    hPeak = addControl(L"STATIC", L"", 0, 684, 438, 390, 22, 0);

    // Легенда: квадратики окрашиваются в WM_CTLCOLORSTATIC
    COLORREF colors[3] = { COLOR_INFECTED, COLOR_IMMUNE, COLOR_HEALTHY };
    for (int i = 0; i < 3; i++) {
        legendBrush[i] = CreateSolidBrush(colors[i]);
        hLegend[i] = addControl(L"STATIC", L"", WS_BORDER, 684, 372 + 24 * i, 14, 14, 0);
    }

    hMessage = addControl(L"STATIC", L"", 0, 10, 656, 1080, 22, 0);
}

// ---------- Оконная процедура ----------

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        hWndMain = hwnd;
        createControls();
        resetModel();
        return 0;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_START:
            if (model.isOver()) {
                SetWindowTextW(hMessage, L"Инфекции на участке нет. Нажмите «Сброс» или заразите клетку щелчком.");
                break;
            }
            setRunning(!running);
            break;
        case ID_STEP:
            setRunning(false);
            doStep();
            break;
        case ID_RESET:
            resetModel();
            break;
        case ID_SPEED:
            if (HIWORD(wParam) == CBN_SELCHANGE && running) setRunning(true);   // перезапуск таймера
            break;
        }
        return 0;

    case WM_CTLCOLORSTATIC:
        for (int i = 0; i < 3; i++)
            if ((HWND)lParam == hLegend[i]) return (LRESULT)legendBrush[i];
        break;

    case WM_TIMER:
        if (wParam == TIMER_ID) doStep();
        return 0;

    case WM_LBUTTONDOWN: {
        // Щелчок по здоровой клетке заражает её
        int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
        int x0, y0;
        int cs = cellSize(x0, y0);
        int n = model.size();
        if (x >= x0 && y >= y0 && x < x0 + cs * n && y < y0 + cs * n) {
            int col = (x - x0) / cs, row = (y - y0) / cs;
            if (model.infect(row, col)) {
                wchar_t buf[96];
                swprintf_s(buf, L"Заражена клетка: строка %d, столбец %d.", row + 1, col + 1);
                SetWindowTextW(hMessage, buf);
                showCounts();
                redraw();
            }
        }
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        drawField(hdc);
        drawChart(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_ID);
        DeleteObject(hFont);
        for (int i = 0; i < 3; i++) DeleteObject(legendBrush[i]);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"RingwormModel";
    RegisterClassExW(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r = { 0, 0, 1100, 684 };
    AdjustWindowRect(&r, style, FALSE);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName,
        L"Моделирование инфекции стригущего лишая", style,
        CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
        NULL, NULL, hInstance, NULL);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
