#include <windows.h>
#include <vector>
#include <string>
#include <random>
#include <sstream>

// Константы
const int GRID_SIZE = 10;
const int CELL_SIZE = 35;
const int GRID_OFFSET_X = 50;
const int GRID_OFFSET_Y = 120;
const int ATTEMPTS = 50;

// Структура корабля
struct Ship {
    int size;
    int hits;
    std::vector<POINT> cells;

    Ship(int s) : size(s), hits(0) {}
};

// Глобальные переменные
HWND g_hMainWindow;
HWND g_hStatusLabel;
HWND g_hAttemptsLabel;
int g_attemptsLeft = ATTEMPTS;
bool g_gameEnded = false;
std::vector<Ship> g_enemyShips;
std::vector<std::vector<wchar_t>> g_enemyGrid;
std::random_device g_rd;
std::mt19937 g_gen(g_rd());

// Цвета темной темы
const COLORREF DARK_BG = RGB(15, 20, 30);
const COLORREF GRID_BG = RGB(30, 35, 50);
const COLORREF GRID_BORDER = RGB(70, 80, 110);
const COLORREF HIT_COLOR = RGB(220, 80, 80);
const COLORREF MISS_COLOR = RGB(65, 105, 160);
const COLORREF SHIP_COLOR = RGB(80, 140, 200);
const COLORREF TEXT_LIGHT = RGB(220, 230, 255);
const COLORREF TEXT_ACCENT = RGB(100, 180, 255);

// Прототипы функций
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
void CreateGameUI(HWND hwnd);
void DrawGame(HDC hdc);
void DrawGrid(HDC hdc);
void DrawCell(HDC hdc, int x, int y, int row, int col);
void GenerateEnemyShips();
bool CanPlaceShip(int row, int col, int size, bool horizontal);
void PlaceShipRandomly(int size);
void HandleCellClick(int row, int col);
void CheckGameEnd();
void ShowAllShips();
int GetSunkShipsCount();
void UpdateStatus(const std::wstring& text);
void DrawRoundedRect(HDC hdc, int x, int y, int width, int height, int radius, COLORREF color);

// Точка входа
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    // Регистрация класса окна
    WNDCLASS wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"SeaBattle";
    wc.hbrBackground = NULL;
    wc.hCursor = LoadCursor(NULL, IDC_HAND);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);

    if (!RegisterClass(&wc)) {
        MessageBox(NULL, L"Ошибка регистрации класса окна!", L"Ошибка", MB_ICONERROR);
        return -1;
    }

    // Создание окна
    g_hMainWindow = CreateWindow(
        L"SeaBattle",
        L"Морской Бой",
        WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        900, 750,
        NULL, NULL, hInstance, NULL
    );

    if (!g_hMainWindow) {
        MessageBox(NULL, L"Ошибка создания окна!", L"Ошибка", MB_ICONERROR);
        return -1;
    }

    // Инициализация сетки
    g_enemyGrid.resize(GRID_SIZE, std::vector<wchar_t>(GRID_SIZE, L' '));
    GenerateEnemyShips();

    ShowWindow(g_hMainWindow, nCmdShow);
    UpdateWindow(g_hMainWindow);

    // Цикл сообщений
    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return (int)msg.wParam;
}

// Оконная процедура
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE:
        CreateGameUI(hwnd);
        break;

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        DrawGame(hdc);
        EndPaint(hwnd, &ps);
    }
    break;

    case WM_CTLCOLORSTATIC:
    {
        HDC hdcStatic = (HDC)wParam;
        SetTextColor(hdcStatic, TEXT_LIGHT);
        SetBkColor(hdcStatic, DARK_BG);
        return (LRESULT)CreateSolidBrush(DARK_BG);
    }

    case WM_LBUTTONDOWN:
    {
        if (g_gameEnded) break;

        int x = LOWORD(lParam);
        int y = HIWORD(lParam);

        // Проверяем клик по клетке
        if (x >= GRID_OFFSET_X && y >= GRID_OFFSET_Y) {
            int col = (x - GRID_OFFSET_X) / CELL_SIZE;
            int row = (y - GRID_OFFSET_Y) / CELL_SIZE;

            if (row >= 0 && row < GRID_SIZE && col >= 0 && col < GRID_SIZE) {
                HandleCellClick(row, col);
                InvalidateRect(hwnd, NULL, TRUE);
            }
        }
    }
    break;

    case WM_DESTROY:
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
    return 0;
}

// Создание элементов интерфейса
void CreateGameUI(HWND hwnd) {
    // Заголовок
    CreateWindow(
        L"STATIC",
        L"МОРСКОЙ БОЙ",
        WS_VISIBLE | WS_CHILD | SS_CENTER,
        0, 20, 900, 40,
        hwnd, NULL, NULL, NULL
    );

    // Подзаголовок
    CreateWindow(
        L"STATIC",
        L"Найдите и уничтожьте 10 кораблей противника",
        WS_VISIBLE | WS_CHILD | SS_CENTER,
        0, 60, 900, 25,
        hwnd, NULL, NULL, NULL
    );

    // Заголовок сетки
    CreateWindow(
        L"STATIC",
        L"ФЛОТ ПРОТИВНИКА",
        WS_VISIBLE | WS_CHILD | SS_CENTER,
        0, 90, 900, 25,
        hwnd, NULL, NULL, NULL
    );

    // Статус игры
    g_hStatusLabel = CreateWindow(
        L"STATIC",
        L"Игра началась! Атакуйте корабли противника!",
        WS_VISIBLE | WS_CHILD | SS_CENTER,
        0, 520, 900, 30,
        hwnd, NULL, NULL, NULL
    );

    // Счетчик попыток
    std::wstring attemptsText = L"Выстрелов: " + std::to_wstring(g_attemptsLeft);
    g_hAttemptsLabel = CreateWindow(
        L"STATIC",
        attemptsText.c_str(),
        WS_VISIBLE | WS_CHILD | SS_CENTER,
        0, 550, 900, 25,
        hwnd, NULL, NULL, NULL
    );

    // Легенда
    CreateWindow(
        L"STATIC",
        L"X - попадание   O - промах   S - корабль",
        WS_VISIBLE | WS_CHILD | SS_CENTER,
        0, 580, 900, 20,
        hwnd, NULL, NULL, NULL
    );
}

// Рисование всего игрового интерфейса
void DrawGame(HDC hdc) {
    RECT rect;
    GetClientRect(g_hMainWindow, &rect);

    // Рисуем фон
    HBRUSH hBackground = CreateSolidBrush(DARK_BG);
    FillRect(hdc, &rect, hBackground);
    DeleteObject(hBackground);

    // Рисуем сетку
    DrawGrid(hdc);
}

// Рисование сетки
void DrawGrid(HDC hdc) {
    HFONT hTitleFont = CreateFont(28, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, VARIABLE_PITCH, L"Arial");
    HFONT hCoordFont = CreateFont(14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, VARIABLE_PITCH, L"Arial");

    HFONT hOldFont = (HFONT)SelectObject(hdc, hTitleFont);

    SetTextColor(hdc, TEXT_ACCENT);
    SetBkMode(hdc, TRANSPARENT);

    // Буквы сверху
    SelectObject(hdc, hCoordFont);
    wchar_t letters[] = L"АБВГДЕЖЗИК";
    for (int i = 0; i < GRID_SIZE; i++) {
        TextOut(hdc, GRID_OFFSET_X + 12 + i * CELL_SIZE, GRID_OFFSET_Y - 25, &letters[i], 1);
    }

    // Цифры слева
    for (int i = 0; i < GRID_SIZE; i++) {
        std::wstring num = std::to_wstring(i + 1);
        TextOut(hdc, GRID_OFFSET_X - 25, GRID_OFFSET_Y + 10 + i * CELL_SIZE, num.c_str(), (int)num.length());
    }

    // Клетки
    for (int row = 0; row < GRID_SIZE; row++) {
        for (int col = 0; col < GRID_SIZE; col++) {
            DrawCell(hdc, GRID_OFFSET_X + col * CELL_SIZE,
                GRID_OFFSET_Y + row * CELL_SIZE, row, col);
        }
    }

    SelectObject(hdc, hOldFont);
    DeleteObject(hTitleFont);
    DeleteObject(hCoordFont);
}

// Рисование скругленного прямоугольника
void DrawRoundedRect(HDC hdc, int x, int y, int width, int height, int radius, COLORREF color) {
    HBRUSH hBrush = CreateSolidBrush(color);
    HPEN hPen = CreatePen(PS_SOLID, 1, color);

    HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, hBrush);
    HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);

    RoundRect(hdc, x, y, x + width, y + height, radius, radius);

    SelectObject(hdc, hOldBrush);
    SelectObject(hdc, hOldPen);
    DeleteObject(hBrush);
    DeleteObject(hPen);
}

// Рисование клетки
void DrawCell(HDC hdc, int x, int y, int row, int col) {
    COLORREF cellColor = GRID_BG;
    COLORREF borderColor = GRID_BORDER;
    std::wstring cellText = L"";

    // Определяем состояние клетки
    if (g_enemyGrid[row][col] == L'X') {
        cellColor = HIT_COLOR;
        borderColor = RGB(180, 60, 60);
        cellText = L"X";
    }
    else if (g_enemyGrid[row][col] == L'O') {
        cellColor = MISS_COLOR;
        borderColor = RGB(50, 90, 140);
        cellText = L"O";
    }
    else if (g_enemyGrid[row][col] == L'S') {
        cellColor = SHIP_COLOR;
        borderColor = RGB(60, 120, 180);
        cellText = L"S";
    }
    else {
        cellColor = GRID_BG;
        borderColor = GRID_BORDER;
    }

    // Рисуем клетку со скругленными углами
    DrawRoundedRect(hdc, x + 1, y + 1, CELL_SIZE - 2, CELL_SIZE - 2, 5, cellColor);

    // Рисуем границу
    HPEN hBorderPen = CreatePen(PS_SOLID, 2, borderColor);
    HPEN hOldPen = (HPEN)SelectObject(hdc, hBorderPen);
    HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));

    RoundRect(hdc, x + 1, y + 1, x + CELL_SIZE - 1, y + CELL_SIZE - 1, 5, 5);

    SelectObject(hdc, hOldBrush);
    SelectObject(hdc, hOldPen);
    DeleteObject(hBorderPen);

    // Рисуем текст если есть
    if (!cellText.empty()) {
        HFONT hCellFont = CreateFont(16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, VARIABLE_PITCH, L"Arial");
        HFONT hOldFont = (HFONT)SelectObject(hdc, hCellFont);

        SetTextColor(hdc, TEXT_LIGHT);
        SetBkMode(hdc, TRANSPARENT);

        RECT textRect = { x, y, x + CELL_SIZE, y + CELL_SIZE };
        DrawText(hdc, cellText.c_str(), (int)cellText.length(), &textRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SelectObject(hdc, hOldFont);
        DeleteObject(hCellFont);
    }
}

// Генерация кораблей противника
void GenerateEnemyShips() {
    g_enemyShips.clear();
    int shipSizes[] = { 4, 3, 3, 2, 2, 2, 1, 1, 1, 1 };

    for (int i = 0; i < 10; i++) {
        PlaceShipRandomly(shipSizes[i]);
    }
}

// Проверка возможности размещения корабля
bool CanPlaceShip(int row, int col, int size, bool horizontal) {
    for (int i = 0; i < size; i++) {
        int r = horizontal ? row : row + i;
        int c = horizontal ? col + i : col;

        if (r >= GRID_SIZE || c >= GRID_SIZE) return false;

        // Проверяем соседние клетки
        for (int dr = -1; dr <= 1; dr++) {
            for (int dc = -1; dc <= 1; dc++) {
                int nr = r + dr;
                int nc = c + dc;
                if (nr >= 0 && nr < GRID_SIZE && nc >= 0 && nc < GRID_SIZE) {
                    for (size_t s = 0; s < g_enemyShips.size(); s++) {
                        for (size_t cell = 0; cell < g_enemyShips[s].cells.size(); cell++) { // Исправлено: было 'c'
                            if (g_enemyShips[s].cells[cell].x == nr && g_enemyShips[s].cells[cell].y == nc) {
                                return false;
                            }
                        }
                    }
                }
            }
        }
    }
    return true;
}

// Случайное размещение корабля
void PlaceShipRandomly(int size) {
    std::uniform_int_distribution<int> dis(0, GRID_SIZE - 1);

    bool placed = false;
    int attempts = 0;

    while (!placed && attempts < 100) {
        bool horizontal = dis(g_gen) % 2 == 0;
        int row = dis(g_gen);
        int col = dis(g_gen);

        if (CanPlaceShip(row, col, size, horizontal)) {
            Ship ship(size);
            for (int i = 0; i < size; i++) {
                int r = horizontal ? row : row + i;
                int c = horizontal ? col + i : col;
                ship.cells.push_back({ r, c });
            }
            g_enemyShips.push_back(ship);
            placed = true;
        }
        attempts++;
    }
}

// Обработка клика по клетке
void HandleCellClick(int row, int col) {
    // Проверяем, не стреляли ли уже сюда
    if (g_enemyGrid[row][col] != L' ') return;

    g_attemptsLeft--;

    // Обновляем счетчик попыток
    std::wstring attemptsText = L"Выстрелов: " + std::to_wstring(g_attemptsLeft);
    SetWindowText(g_hAttemptsLabel, attemptsText.c_str());

    bool hit = false;

    for (size_t i = 0; i < g_enemyShips.size(); i++) {
        for (size_t j = 0; j < g_enemyShips[i].cells.size(); j++) {
            if (g_enemyShips[i].cells[j].x == row && g_enemyShips[i].cells[j].y == col) {
                hit = true;
                g_enemyShips[i].hits++;
                g_enemyGrid[row][col] = L'X';

                if (g_enemyShips[i].hits == g_enemyShips[i].size) {
                    UpdateStatus(L"Потоплен " + std::to_wstring(g_enemyShips[i].size) + L"-палубный корабль!");
                }
                else {
                    UpdateStatus(L"Попадание! Продолжайте!");
                }
                break;
            }
        }
        if (hit) break;
    }

    if (!hit) {
        g_enemyGrid[row][col] = L'O';
        UpdateStatus(L"Промах! Продолжайте.");
    }

    CheckGameEnd();
}

// Проверка окончания игры
void CheckGameEnd() {
    // Проверяем победу
    bool allEnemyShipsSunk = true;
    for (size_t i = 0; i < g_enemyShips.size(); i++) {
        if (g_enemyShips[i].hits < g_enemyShips[i].size) {
            allEnemyShipsSunk = false;
            break;
        }
    }

    if (allEnemyShipsSunk) {
        g_gameEnded = true;
        UpdateStatus(L"ПОБЕДА! Все корабли противника потоплены!");

        int sunkShips = GetSunkShipsCount();
        MessageBox(g_hMainWindow,
            L"Поздравляем! Вы уничтожили все вражеские корабли!\n\n"
            L"Корабли противника:\n"
            L"• 4-палубный: 1\n• 3-палубные: 2\n• 2-палубные: 3\n• 1-палубные: 4",
            L"ПОБЕДА!", MB_OK | MB_ICONINFORMATION);
        return;
    }

    // Проверяем поражение
    if (g_attemptsLeft <= 0) {
        g_gameEnded = true;
        UpdateStatus(L"ПОРАЖЕНИЕ! Закончились выстрелы!");

        ShowAllShips();
        InvalidateRect(g_hMainWindow, NULL, TRUE);

        int sunkShips = GetSunkShipsCount();
        std::wstring message = L"Игра окончена! Закончились выстрелы!\n\n" +
            std::to_wstring(sunkShips) + L"/10 кораблей потоплено\n" +
            L"Осталось найти: " + std::to_wstring(10 - sunkShips) + L" кораблей";

        MessageBox(g_hMainWindow, message.c_str(), L"ПОРАЖЕНИЕ", MB_OK | MB_ICONEXCLAMATION);
    }
}

// Показать все корабли
void ShowAllShips() {
    for (size_t i = 0; i < g_enemyShips.size(); i++) {
        for (size_t j = 0; j < g_enemyShips[i].cells.size(); j++) {
            int x = g_enemyShips[i].cells[j].x;
            int y = g_enemyShips[i].cells[j].y;
            if (g_enemyGrid[x][y] != L'X') {
                g_enemyGrid[x][y] = L'S';
            }
        }
    }
}

// Получить количество потопленных кораблей
int GetSunkShipsCount() {
    int count = 0;
    for (size_t i = 0; i < g_enemyShips.size(); i++) {
        if (g_enemyShips[i].hits == g_enemyShips[i].size) count++;
    }
    return count;
}

// Обновление статуса
void UpdateStatus(const std::wstring& text) {
    SetWindowText(g_hStatusLabel, text.c_str());
}