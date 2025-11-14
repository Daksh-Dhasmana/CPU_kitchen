#include "raylib.h"
#include <vector>
#include <string>
#include <deque>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <map>

using namespace std;

// --- UI Style Definitions ---
#define COLOR_BACKGROUND_TOP      Color{ 44, 62, 80, 255 }
#define COLOR_BACKGROUND_BOTTOM   Color{ 52, 73, 94, 255 }
#define COLOR_PANEL               Color{ 41, 128, 185, 70 }
#define COLOR_SHADOW              Color{ 30, 40, 50, 255 }
#define COLOR_STOVE_IDLE          Color{ 127, 140, 141, 255 }
#define COLOR_STOVE_BUSY          Color{ 149, 165, 166, 255 }
#define COLOR_STOVE_ACCENT_IDLE   Color{ 52, 73, 94, 255 }
#define COLOR_STOVE_ACCENT_BUSY   Color{ 231, 76, 60, 255 }
#define COLOR_ORDER_WAITING       Color{ 241, 196, 15, 255 }
#define COLOR_ORDER_COOKING       Color{ 46, 204, 113, 255 }
#define COLOR_PROGRESS_BAR        Color{ 52, 152, 219, 255 }
#define COLOR_TEXT_LIGHT          Color{ 236, 240, 241, 255 }
#define COLOR_TEXT_DARK           Color{ 44, 62, 80, 255 }
#define COLOR_BUTTON_FCFS         Color{ 52, 152, 219, 255 }
#define COLOR_BUTTON_SJF          Color{ 46, 204, 113, 255 }
#define COLOR_BUTTON_RR           Color{ 155, 89, 182, 255 }
#define COLOR_BUTTON_MANUAL       Color{ 230, 126, 34, 255 }

// --- Constants and Enums ---
const double TIME_QUANTUM = 2.0; // Time slice for Round Robin

enum class GameScreen {
    MAIN_MENU,
    ALGORITHM_SELECTION,
    SCHEDULING_MODE,
    MANUAL_MODE
};

enum class SchedulingAlgorithm {
    FCFS,
    SJF,
    RR
};

enum class OrderState {
    WAITING,
    COOKING,
    DONE
};

// --- Data Structures ---
struct Order {
    int id;
    float cookTime;
    float remainingTime;
    double arrivalTime;
    double startTime;
    OrderState state;
    Vector2 position;
    bool isDragging = false;
};

struct Stove {
    int id = -1;
    bool isCooking = false;
    int cookingOrderId = -1;
    double cookingTimer = 0.0;
    Rectangle rect = { 0, 0, 0, 0 };
    Rectangle dropZone = { 0, 0, 0, 0 };
};

struct Button {
    Rectangle rect;
    string text;
    Color color;
};

// --- Global State Variables ---
static GameScreen currentScreen = GameScreen::MAIN_MENU;
static SchedulingAlgorithm currentAlgorithm = SchedulingAlgorithm::FCFS;
static vector<Order> allOrders;
static deque<int> waitingQueue;
static vector<Stove> stoves;
static double totalTurnaroundTime = 0.0;
static int completedOrders = 0;
static int nextOrderId = 0;
static double orderSpawnTimer = 0.0;
static double orderSpawnInterval = 2.2;
static int draggedOrderId = -1;

// --- Function Declarations ---
void ResetSimulation();
void UpdateAutomaticMode(double frameTime, double currentTime);
void UpdateManualMode(double frameTime, double currentTime);
void DrawAutomaticMode(int screenWidth, int screenHeight);
void DrawManualMode(int screenWidth, int screenHeight);
void DrawStove(const Stove& stove);
void DrawOrder(const Order& order, const Stove* cookingStove);
void HandleMouseInput(double currentTime);
void UpdateOrderPositions(int screenWidth);
Order* FindOrderById(int id);
const Stove* FindStoveForOrder(int orderId);
void DrawBackground(int screenWidth, int screenHeight);
int FindShortestJobId();

// --- Core Functions ---
void ResetSimulation() {
    allOrders.clear();
    waitingQueue.clear();
    stoves.clear();
    totalTurnaroundTime = 0.0;
    completedOrders = 0;
    nextOrderId = 0;
    orderSpawnTimer = 0.0;
    draggedOrderId = -1;
    orderSpawnInterval = 2.2;

    int stoveCount = 3;
    float stoveWidth = 110;
    float stoveHeight = 110;
    float stoveSpacing = 50;
    float totalStoveWidth = (stoveCount * stoveWidth) + ((stoveCount - 1) * stoveSpacing);
    float stoveStartY = (float)GetScreenHeight() - stoveHeight - 80;
    float stoveStartX = ((float)GetScreenWidth() - totalStoveWidth) / 2.0f;

    for (int i = 0; i < stoveCount; i++) {
        Stove newStove;
        newStove.id = i;
        newStove.rect = { stoveStartX + i * (stoveWidth + stoveSpacing), stoveStartY, stoveWidth, stoveHeight };
        newStove.dropZone = newStove.rect;
        stoves.push_back(newStove);
    }
}

int main(void)
{
    const int screenWidth = 960;
    const int screenHeight = 720;

    InitWindow(screenWidth, screenHeight, "CPU Kitchen - Scheduling Algorithms");
    SetTargetFPS(60);

    // Main Menu Buttons
    Button btnAutoModes = { { screenWidth / 2.0f - 150, screenHeight / 2.0f - 20, 300, 60 }, "Learning Modes", COLOR_BUTTON_FCFS };
    Button btnManualMode = { { screenWidth / 2.0f - 150, screenHeight / 2.0f + 60, 300, 60 }, "Manual Scheduling", COLOR_BUTTON_MANUAL };

    // Algorithm Selection Buttons
    Button btnFCFS = { { screenWidth / 2.0f - 150, screenHeight / 2.0f - 90, 300, 60 }, "First-Come, First-Served", COLOR_BUTTON_FCFS };
    Button btnSJF = { { screenWidth / 2.0f - 150, screenHeight / 2.0f - 10, 300, 60 }, "Shortest Job First", COLOR_BUTTON_SJF };
    Button btnRR = { { screenWidth / 2.0f - 150, screenHeight / 2.0f + 70, 300, 60 }, "Round Robin", COLOR_BUTTON_RR };

    while (!WindowShouldClose())
    {
        double frameTime = GetFrameTime();
        double currentTime = GetTime();
        Vector2 mousePos = GetMousePosition();

        // --- Update Logic ---
        switch (currentScreen)
        {
        case GameScreen::MAIN_MENU:
        {
            if (CheckCollisionPointRec(mousePos, btnAutoModes.rect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                currentScreen = GameScreen::ALGORITHM_SELECTION;
            }
            if (CheckCollisionPointRec(mousePos, btnManualMode.rect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                currentScreen = GameScreen::MANUAL_MODE;
                ResetSimulation();
            }
        }
        break;

        case GameScreen::ALGORITHM_SELECTION:
        {
            if (IsKeyPressed(KEY_ESCAPE)) currentScreen = GameScreen::MAIN_MENU;
            if (CheckCollisionPointRec(mousePos, btnFCFS.rect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                currentAlgorithm = SchedulingAlgorithm::FCFS;
                currentScreen = GameScreen::SCHEDULING_MODE;
                ResetSimulation();
            }
            if (CheckCollisionPointRec(mousePos, btnSJF.rect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                currentAlgorithm = SchedulingAlgorithm::SJF;
                currentScreen = GameScreen::SCHEDULING_MODE;
                ResetSimulation();
            }
            if (CheckCollisionPointRec(mousePos, btnRR.rect) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                currentAlgorithm = SchedulingAlgorithm::RR;
                currentScreen = GameScreen::SCHEDULING_MODE;
                ResetSimulation();
            }
        }
        break;

        case GameScreen::SCHEDULING_MODE:
        {
            if (IsKeyPressed(KEY_ESCAPE)) currentScreen = GameScreen::ALGORITHM_SELECTION;
            UpdateAutomaticMode(frameTime, currentTime);
            UpdateOrderPositions(screenWidth);
            allOrders.erase(remove_if(allOrders.begin(), allOrders.end(), [](const Order& o) { return o.state == OrderState::DONE; }), allOrders.end());
        }
        break;
        case GameScreen::MANUAL_MODE:
        {
            if (IsKeyPressed(KEY_ESCAPE)) currentScreen = GameScreen::MAIN_MENU;
            HandleMouseInput(currentTime);
            UpdateManualMode(frameTime, currentTime);
            UpdateOrderPositions(screenWidth);
            allOrders.erase(remove_if(allOrders.begin(), allOrders.end(), [](const Order& o) { return o.state == OrderState::DONE; }), allOrders.end());
        }
        break;
        }

        // --- Drawing ---
        BeginDrawing();
        DrawBackground(screenWidth, screenHeight);

        switch (currentScreen)
        {
        case GameScreen::MAIN_MENU:
        {
            DrawText("CPU KITCHEN SIMULATOR", (int)(screenWidth / 2.0f - MeasureText("CPU KITCHEN SIMULATOR", 50) / 2.0f), (int)(screenHeight / 2.0f - 150), 50, COLOR_TEXT_LIGHT);
            DrawText("A CPU Scheduling Visualization Tool", (int)(screenWidth / 2.0f - MeasureText("A CPU Scheduling Visualization Tool", 20) / 2.0f), (int)(screenHeight / 2.0f - 90), 20, LIGHTGRAY);

            DrawRectangle((int)btnAutoModes.rect.x + 4, (int)btnAutoModes.rect.y + 4, (int)btnAutoModes.rect.width, (int)btnAutoModes.rect.height, COLOR_SHADOW);
            DrawRectangleRec(btnAutoModes.rect, btnAutoModes.color);
            DrawText(btnAutoModes.text.c_str(), (int)(btnAutoModes.rect.x + (btnAutoModes.rect.width - MeasureText(btnAutoModes.text.c_str(), 20)) / 2.0f), (int)(btnAutoModes.rect.y + 20), 20, COLOR_TEXT_LIGHT);

            DrawRectangle((int)btnManualMode.rect.x + 4, (int)btnManualMode.rect.y + 4, (int)btnManualMode.rect.width, (int)btnManualMode.rect.height, COLOR_SHADOW);
            DrawRectangleRec(btnManualMode.rect, btnManualMode.color);
            DrawText(btnManualMode.text.c_str(), (int)(btnManualMode.rect.x + (btnManualMode.rect.width - MeasureText(btnManualMode.text.c_str(), 20)) / 2.0f), (int)(btnManualMode.rect.y + 20), 20, COLOR_TEXT_LIGHT);
        }
        break;

        case GameScreen::ALGORITHM_SELECTION:
        {
            DrawText("SELECT AN ALGORITHM", (int)(screenWidth / 2.0f - MeasureText("SELECT AN ALGORITHM", 40) / 2.0f), (int)(screenHeight / 2.0f - 180), 40, COLOR_TEXT_LIGHT);

            auto drawBtn = [&](const Button& b) {
                DrawRectangle((int)b.rect.x + 4, (int)b.rect.y + 4, (int)b.rect.width, (int)b.rect.height, COLOR_SHADOW);
                DrawRectangleRec(b.rect, b.color);
                DrawText(b.text.c_str(), (int)(b.rect.x + (b.rect.width - MeasureText(b.text.c_str(), 20)) / 2.0f), (int)(b.rect.y + 20), 20, COLOR_TEXT_LIGHT);
                };

            drawBtn(btnFCFS);
            drawBtn(btnSJF);
            drawBtn(btnRR);
        }
        break;

        case GameScreen::SCHEDULING_MODE: DrawAutomaticMode(screenWidth, screenHeight); break;
        case GameScreen::MANUAL_MODE: DrawManualMode(screenWidth, screenHeight); break;
        }

        EndDrawing();
    }
    CloseWindow();
    return 0;
}

// --- Mode-Specific Update Functions ---
void UpdateAutomaticMode(double frameTime, double currentTime) {
    // 1. Spawn New Orders
    orderSpawnTimer += frameTime;
    if (orderSpawnTimer >= orderSpawnInterval) {
        orderSpawnTimer = 0;
        Order newOrder;
        newOrder.id = nextOrderId++;
        newOrder.cookTime = (float)GetRandomValue(80, 100) / 10.0f;
        newOrder.remainingTime = newOrder.cookTime;
        newOrder.arrivalTime = currentTime;
        newOrder.state = OrderState::WAITING;
        allOrders.push_back(newOrder);
        waitingQueue.push_back(newOrder.id);
        orderSpawnInterval = max(1.5, orderSpawnInterval - 0.05);
    }

    // 2. Update Stoves & Handle Cooking Logic
    for (auto& stove : stoves) {
        if (stove.isCooking) {
            stove.cookingTimer += frameTime;
            Order* order = FindOrderById(stove.cookingOrderId);

            if (order != nullptr) {
                order->remainingTime -= (float)frameTime;

                // Check for completion
                if (order->remainingTime <= 0) {
                    order->state = OrderState::DONE;
                    totalTurnaroundTime += (currentTime - order->arrivalTime);
                    completedOrders++;
                    stove.isCooking = false;
                    stove.cookingOrderId = -1;
                    stove.cookingTimer = 0;
                }
                // Check for Round Robin preemption
                else if (currentAlgorithm == SchedulingAlgorithm::RR && stove.cookingTimer >= TIME_QUANTUM) {
                    waitingQueue.push_back(order->id);
                    stove.isCooking = false;
                    stove.cookingOrderId = -1;
                    stove.cookingTimer = 0;
                }
            }
        }
    }

    // 3. Schedule New Orders onto Idle Stoves
    for (auto& stove : stoves) {
        if (!stove.isCooking && !waitingQueue.empty()) {
            int orderIdToSchedule = -1;

            switch (currentAlgorithm) {
            case SchedulingAlgorithm::FCFS:
            case SchedulingAlgorithm::RR:
                orderIdToSchedule = waitingQueue.front();
                waitingQueue.pop_front();
                break;
            case SchedulingAlgorithm::SJF:
                orderIdToSchedule = FindShortestJobId();
                if (orderIdToSchedule != -1) {
                    waitingQueue.erase(remove(waitingQueue.begin(), waitingQueue.end(), orderIdToSchedule), waitingQueue.end());
                }
                break;
            }

            if (orderIdToSchedule != -1) {
                Order* order = FindOrderById(orderIdToSchedule);
                if (order != nullptr) {
                    order->state = OrderState::COOKING;
                    order->startTime = currentTime;
                    stove.isCooking = true;
                    stove.cookingOrderId = order->id;
                    stove.cookingTimer = 0.0;
                }
            }
        }
    }
}

void UpdateManualMode(double frameTime, double currentTime) {
    // 1. Spawn New Orders
    orderSpawnTimer += frameTime;
    if (orderSpawnTimer >= orderSpawnInterval) {
        orderSpawnTimer = 0;
        Order newOrder;
        newOrder.id = nextOrderId++;
        newOrder.cookTime = (float)GetRandomValue(60, 120) / 10.0f;
        newOrder.remainingTime = newOrder.cookTime;
        newOrder.arrivalTime = currentTime;
        newOrder.state = OrderState::WAITING;
        allOrders.push_back(newOrder);
        waitingQueue.push_back(newOrder.id);
        orderSpawnInterval = max(1.5, orderSpawnInterval - 0.05);
    }

    // 2. Update Stoves & Handle Cooking Logic (FIXED)
    for (auto& stove : stoves) {
        if (stove.isCooking) {
            Order* order = FindOrderById(stove.cookingOrderId);

            if (order != nullptr) {
                // Decrement the order's remaining time
                order->remainingTime -= (float)frameTime;

                // Check for completion using remainingTime
                if (order->remainingTime <= 0) {
                    order->state = OrderState::DONE;
                    totalTurnaroundTime += (currentTime - order->arrivalTime);
                    completedOrders++;
                    stove.isCooking = false;
                    stove.cookingOrderId = -1;
                    stove.cookingTimer = 0;
                }
            }
            // If order is null (which shouldn't happen), clear the stove
            else {
                stove.isCooking = false;
                stove.cookingOrderId = -1;
                stove.cookingTimer = 0;
            }
        }
    }
}

void HandleMouseInput(double currentTime) {
    Vector2 mousePos = GetMousePosition();

    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        for (auto& order : allOrders) {
            Rectangle orderRect = { order.position.x - 35, order.position.y - 25, 70, 50 };
            if (order.state == OrderState::WAITING && CheckCollisionPointRec(mousePos, orderRect)) {
                order.isDragging = true;
                draggedOrderId = order.id;
                waitingQueue.erase(remove(waitingQueue.begin(), waitingQueue.end(), order.id), waitingQueue.end());
                break;
            }
        }
    }
    else if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON) && draggedOrderId != -1) {
        Order* order = FindOrderById(draggedOrderId);
        if (order != nullptr) {
            order->isDragging = false;
            Stove* targetStove = nullptr;
            for (auto& stove : stoves) {
                if (!stove.isCooking && CheckCollisionPointRec(mousePos, stove.dropZone)) {
                    targetStove = &stove;
                    break;
                }
            }
            if (targetStove != nullptr) {
                order->state = OrderState::COOKING;
                order->startTime = currentTime;
                targetStove->isCooking = true;
                targetStove->cookingOrderId = order->id;
                targetStove->cookingTimer = 0.0;
            }
            else {
                waitingQueue.push_back(order->id);
            }
        }
        draggedOrderId = -1;
    }

    if (draggedOrderId != -1) {
        Order* order = FindOrderById(draggedOrderId);
        if (order != nullptr) {
            order->position = mousePos;
        }
    }
}

// --- Shared Helper and Drawing Functions ---
void UpdateOrderPositions(int screenWidth) {
    if (currentScreen == GameScreen::SCHEDULING_MODE && currentAlgorithm == SchedulingAlgorithm::SJF) {
        sort(waitingQueue.begin(), waitingQueue.end(), [&](int a, int b) {
            Order* orderA = FindOrderById(a);
            Order* orderB = FindOrderById(b);
            if (orderA && orderB) {
                return orderA->cookTime < orderB->cookTime;
            }
            return false;
            });
    }

    float queueItemWidth = 80;
    float queueStartX = screenWidth / 2.0f - (waitingQueue.size() * queueItemWidth / 2.0f);
    for (size_t i = 0; i < waitingQueue.size(); ++i) {
        int orderId = waitingQueue[i];
        Order* order = FindOrderById(orderId);
        if (order != nullptr && !order->isDragging) {
            order->position = { queueStartX + (i * queueItemWidth) + 35, 120 };
        }
    }
    for (auto& order : allOrders) {
        if (order.state == OrderState::COOKING) {
            const Stove* cookingStove = FindStoveForOrder(order.id);
            if (cookingStove != nullptr) {
                order.position = { cookingStove->rect.x + cookingStove->rect.width / 2.0f, cookingStove->rect.y + cookingStove->rect.height / 2.0f };
            }
        }
    }
}

Order* FindOrderById(int id) {
    for (auto& order : allOrders) {
        if (order.id == id) return &order;
    }
    return nullptr;
}

const Stove* FindStoveForOrder(int orderId) {
    for (const auto& stove : stoves) {
        if (stove.cookingOrderId == orderId) return &stove;
    }
    return nullptr;
}

int FindShortestJobId() {
    if (waitingQueue.empty()) return -1;

    int shortestJobId = -1;
    float shortestTime = 1e9;

    for (int id : waitingQueue) {
        Order* order = FindOrderById(id);
        if (order && order->cookTime < shortestTime) {
            shortestTime = order->cookTime;
            shortestJobId = id;
        }
    }
    return shortestJobId;
}

void DrawBackground(int screenWidth, int screenHeight) {
    DrawRectangleGradientV(0, 0, screenWidth, screenHeight, COLOR_BACKGROUND_TOP, COLOR_BACKGROUND_BOTTOM);
}

void DrawStove(const Stove& stove) {
    DrawRectangle((int)stove.rect.x + 4, (int)stove.rect.y + 4, (int)stove.rect.width, (int)stove.rect.height, COLOR_SHADOW);
    DrawRectangleRec(stove.rect, stove.isCooking ? COLOR_STOVE_BUSY : COLOR_STOVE_IDLE);

    Color accentColor = stove.isCooking ? COLOR_STOVE_ACCENT_BUSY : COLOR_STOVE_ACCENT_IDLE;
    DrawRectangle((int)(stove.rect.x + 15), (int)(stove.rect.y + 35), (int)(stove.rect.width - 30), (int)(stove.rect.height - 50), accentColor);

    DrawText(TextFormat("CPU %d", stove.id + 1), (int)(stove.rect.x + 15), (int)(stove.rect.y + 10), 20, COLOR_TEXT_LIGHT);
    const char* status = stove.isCooking ? "BUSY" : "IDLE";
    DrawText(status, (int)(stove.rect.x + (stove.rect.width - MeasureText(status, 15)) / 2.0f), (int)(stove.rect.y + stove.rect.height - 25), 15, COLOR_TEXT_LIGHT);

    if (draggedOrderId != -1 && CheckCollisionPointRec(GetMousePosition(), stove.dropZone) && !stove.isCooking) {
        DrawRectangleLinesEx(stove.dropZone, 4, COLOR_ORDER_COOKING);
    }
}

void DrawOrder(const Order& order, const Stove* cookingStove) {
    Color orderColor = (order.state == OrderState::WAITING) ? COLOR_ORDER_WAITING : COLOR_ORDER_COOKING;

    Rectangle orderRect = { order.position.x - 35, order.position.y - 25, 70, 50 };
    DrawRectangle((int)(orderRect.x + 3), (int)(orderRect.y + 3), (int)orderRect.width, (int)orderRect.height, ColorAlpha(COLOR_SHADOW, 0.7f));
    DrawRectangleRec(orderRect, orderColor);
    DrawLine((int)orderRect.x, (int)(orderRect.y + 10), (int)(orderRect.x + orderRect.width), (int)(orderRect.y + 10), ColorAlpha(COLOR_TEXT_DARK, 0.3f));

    stringstream ss;
    if (currentAlgorithm == SchedulingAlgorithm::RR && order.state == OrderState::COOKING) {
        ss << fixed << setprecision(1) << order.remainingTime;
    }
    else {
        ss << fixed << setprecision(1) << order.cookTime;
    }

    string cookText = ss.str() + "s";
    DrawText(cookText.c_str(), (int)(order.position.x - MeasureText(cookText.c_str(), 16) / 2.0f), (int)(order.position.y - 10), 16, COLOR_TEXT_DARK);
    DrawText(TextFormat("ID %d", order.id), (int)(order.position.x - MeasureText(TextFormat("ID %d", order.id), 12) / 2.0f), (int)(order.position.y + 8), 12, COLOR_PROGRESS_BAR);

    if (order.state == OrderState::COOKING) {
        float progress = 1.0f - (order.remainingTime / order.cookTime);
        Rectangle barBack = { order.position.x - 25, order.position.y + 25, 50, 8 };
        Rectangle barFront = { barBack.x, barBack.y, barBack.width * progress, barBack.height };
        DrawRectangleRec(barBack, DARKGRAY);
        DrawRectangleRec(barFront, COLOR_PROGRESS_BAR);
        DrawRectangleLinesEx(barBack, 1, COLOR_TEXT_DARK);
    }
}

void DrawCommonUI(int screenWidth, int screenHeight, const char* strategy) {
    DrawRectangle(0, 80, screenWidth, 90, COLOR_PANEL);
    DrawRectangle(0, screenHeight - 90, screenWidth, 90, COLOR_PANEL);

    DrawText("READY QUEUE", 20, 95, 20, COLOR_TEXT_LIGHT);

    for (const auto& stove : stoves) DrawStove(stove);

    Order* draggedOrderPtr = nullptr;
    for (auto& order : allOrders) {
        if (order.isDragging) {
            draggedOrderPtr = &order;
            continue;
        }
        DrawOrder(order, FindStoveForOrder(order.id));
    }
    if (draggedOrderPtr != nullptr) DrawOrder(*draggedOrderPtr, FindStoveForOrder(draggedOrderPtr->id));

    float avgTime = (completedOrders > 0) ? (float)totalTurnaroundTime / completedOrders : 0.0f;
    float metricsY = (float)screenHeight - 70;
    DrawText("METRICS:", 20, (int)metricsY, 22, COLOR_TEXT_LIGHT);
    DrawText(TextFormat("Completed Orders: %d", completedOrders), 20, (int)metricsY + 28, 20, COLOR_TEXT_LIGHT);
    DrawText(TextFormat("Avg Turnaround Time: %.2f s", avgTime), 300, (int)metricsY + 28, 20, COLOR_TEXT_LIGHT);
    DrawText(strategy, (int)(screenWidth - MeasureText(strategy, 18) - 20), (int)screenHeight - 30, 18, ORANGE);
}

void DrawAutomaticMode(int screenWidth, int screenHeight) {
    const char* title = "";
    const char* strategy = "";
    switch (currentAlgorithm) {
    case SchedulingAlgorithm::FCFS: title = "FCFS SCHEDULING"; strategy = "Strategy: First-Come, First-Served"; break;
    case SchedulingAlgorithm::SJF: title = "SJF SCHEDULING"; strategy = "Strategy: Shortest Job First"; break;
    case SchedulingAlgorithm::RR: title = "ROUND ROBIN SCHEDULING"; strategy = "Strategy: Round Robin (q=2.0s)"; break;
    }
    DrawText(title, 20, 20, 25, COLOR_TEXT_LIGHT);
    DrawText("Watching an automated scheduler", 20, 50, 18, LIGHTGRAY);
    DrawCommonUI(screenWidth, screenHeight, strategy);
}

void DrawManualMode(int screenWidth, int screenHeight) {
    DrawText("MANUAL SCHEDULING MODE", 20, 20, 25, COLOR_TEXT_LIGHT);
    DrawText("Drag & Drop Orders to IDLE CPUs", 20, 50, 18, LIGHTGRAY);
    DrawCommonUI(screenWidth, screenHeight, "Strategy: MANUAL");
}