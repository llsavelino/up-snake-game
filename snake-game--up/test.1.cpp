#include <iostream>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <string>
#include <chrono>
#include "os.h"

using namespace std;
using std::cout;

unsigned int gameSpeed{ 10 };
const unsigned int MAX_SPEED{ 32 };

// 1.1 Movimento Fluido: Usamos float para posição, mas renderizamos int
float headX{}, headY{}, dirX{ 0 }, dirY{ 0 };

int foodX, foodY;

struct Point { int x, y; };
vector<Point> tail;

// 4.2 Otimização: Mapa de Ocupação para evitar loops O(n)
bool occupied[HEIGHT][WIDTH];

// 4.1 Otimização: Double Buffer (Célula + Cor)
struct Pixel { char ch; string color; bool operator!=(const Pixel& other) const { return ch != other.ch || color != other.color; } };
vector<vector<Pixel>> backBuffer(HEIGHT, vector<Pixel>(WIDTH));
vector<vector<Pixel>> frontBuffer(HEIGHT, vector<Pixel>(WIDTH));

static inline auto current_time_ms(void) -> long long { using namespace std::chrono; return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count(); }
static inline auto randomColor(void) -> string { string colors[]{ RED, GREEN, YELLOW, BLUE, MAGENTA, CYAN, WHITE }; return colors[rand() % 7]; }

void particleExplosion(int x, int y) {
    // Efeito simples sem o buffer complexo para finalização
    cout << "\033[2J\033[H";
    for (int i = 0; i < 30; i++) {
        int px = x + (rand() % 10 - 5);
        int py = y + (rand() % 6 - 3);
        if (px >= 0 && px < WIDTH && py >= 0 && py < HEIGHT) {
            cout << "\033[" << (py + 2) << ";" << (px + 2) << "H" << randomColor() << "*" << RESET;
        }
        cout << flush;
        sleep_ms(10);
    }
}

inline auto Setup(void) -> void {
    gameOver = false;
    dirX = 0; dirY = 0;
    score = 0;

    // Centralizar
    headX = WIDTH / 2.0f;
    headY = HEIGHT / 2.0f;

    tail.clear();

    // Limpar mapa de ocupação
    for (int y = 0; y < HEIGHT; y++) for (int x = 0; x < WIDTH; x++) occupied[y][x] = false;

    // Inicializar buffers com espaço vazio
    Pixel empty = { ' ', RESET };
    for (int y = 0; y < HEIGHT; y++) { for (int x = 0; x < WIDTH; x++) { backBuffer[y][x] = empty; frontBuffer[y][x] = empty; } }

    srand(time(0));
    foodX = rand() % (WIDTH - 2) + 1;
    foodY = rand() % (HEIGHT - 2) + 1;

    setupTerminal();
    cout << "\033[2J"; // Limpa tela inteira uma vez no início

    {
        cout << BORDER_COLOR;
        cout << "\033[1;1H"; // Canto superior esquerdo
        for (int i = 0; i < WIDTH + 2; i++) cout << ((i % 2 == 0) ? "#" : "%");
        for (int i = 0; i < HEIGHT; i++) {
            cout << "\033[" << (i + 2) << ";1H]";         // Esquerda
            cout << "\033[" << (i + 2) << ";" << (WIDTH + 2) << "H["; // Direita
        }
        cout << "\033[" << (HEIGHT + 2) << ";1H";
        for (int i = 0; i < WIDTH + 2; i++) cout << ((i % 2 == 0) ? "#" : "%");
        cout << RESET;
    }
}

void Input() {
    char c = getch_nonblock();
    if (c == 0) return;

    // Lógica para evitar virada 180 graus instantânea
    if ((c == 'a' || c == '4') && dirX == 0) { dirX = -1; dirY = 0; }
    else if ((c == 'd' || c == '6') && dirX == 0) { dirX = 1; dirY = 0; }
    else if ((c == 'w' || c == '8') && dirY == 0) { dirX = 0; dirY = -1; }
    else if ((c == 's' || c == '5') && dirY == 0) { dirX = 0; dirY = 1; }
    else if (c == 'x' || c == '0') gameOver = true;
}

void Logic() {
    // Armazena posição anterior (inteira) para a cauda
    int prevHeadX = (int)headX;
    int prevHeadY = (int)headY;

    // Atualiza posição com float (base para suavização futura/sub-pixels)
    headX += dirX;
    headY += dirY;

    // Wrap-around (Teletransporte nas bordas)
    if (headX >= WIDTH) headX = 0;
    else if (headX < 0) headX = WIDTH - 1;
    if (headY >= HEIGHT) headY = 0;
    else if (headY < 0) headY = HEIGHT - 1;

    int iHeadX = (int)headX;
    int iHeadY = (int)headY;

    // 4.2 Otimização: Verificação O(1) via matriz bool
    if (occupied[iHeadY][iHeadX]) {
        gameOver = true;
        return;
    }

    // Lógica da Cauda
    if (dirX != 0 || dirY != 0) { // Só atualiza se estiver movendo
        tail.insert(tail.begin(), { prevHeadX, prevHeadY });
        occupied[prevHeadY][prevHeadX] = true; // Marca no mapa O(1)

        // Se comeu
        if (iHeadX == foodX && iHeadY == foodY) {
            score += 10;

            if (gameSpeed < MAX_SPEED) gameSpeed++;

            // Regen food
            bool valid = false;
            while (!valid) {
                foodX = rand() % WIDTH;
                foodY = rand() % HEIGHT;
                if (!occupied[foodY][foodX] && (foodX != iHeadX || foodY != iHeadY))
                    valid = true;
            }
        }
        else {
            // Se não comeu, remove o último segmento
            if (!tail.empty()) {
                Point last = tail.back();
                occupied[last.y][last.x] = false; // Desmarca O(1)
                tail.pop_back();
            }
        }
    }
}

// 4.3 Otimização: Draw sem stringstream pesado e usando Diff
void Draw() {
    // 1. Construir o Framebuffer Atual (Lógica -> Buffer)
    // Limpar buffer atual (soft clear)
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            frontBuffer[y][x] = { ' ', RESET };
        }
    }

    // Desenhar Comida
    frontBuffer[foodY][foodX] = { '$', RED }; // Usando 'o' ou '♥'

    // Desenhar Cauda
    for (const auto& seg : tail) frontBuffer[seg.y][seg.x] = { 'o', GREEN };

    // Desenhar Cabeça
    frontBuffer[(int)headY][(int)headX] = { '@', CYAN };

    // 2. Renderização Diferencial (Real Double Buffer)
    // Só imprime o que mudou entre frontBuffer e backBuffer
    string outputBuffer;
    outputBuffer.reserve(4096); // 4.3: Reserva memória para evitar realocações

    bool cursorMoved = false;

    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            if (frontBuffer[y][x] != backBuffer[y][x]) {
                // Move cursor apenas para a posição alterada
                // Offset +2 por causa da borda
                outputBuffer += "\033[" + to_string(y + 2) + ";" + to_string(x + 2) + "H";
                outputBuffer += frontBuffer[y][x].color;
                outputBuffer += frontBuffer[y][x].ch;

                // Atualiza o backBuffer
                backBuffer[y][x] = frontBuffer[y][x];
            }
        }
    }

    outputBuffer += "\033[" + to_string(HEIGHT + 3) + ";1H" + YELLOW;
    outputBuffer += "Score: " + to_string(score) + "  Size: " + to_string(tail.size() + 1) + "   " + RESET;

    if (!outputBuffer.empty()) {
        cout << outputBuffer << flush;
    }
}

int main() {
    Setup();

    const string showcursor{ "\033[?25h" }, hidecursor{ "\033[?25l" }, cls{ "\033[2J\033[H" };

    cout << hidecursor;

    // 1.1 Loop de Jogo com Timestep Fixo (Fluidez)
    // Separa a velocidade de atualização do jogo (física) da velocidade de renderização
    const int TARGET_TPS{ 10 }, MS_PER_TICK{ 1000 / TARGET_TPS };
    long long lastTime{ current_time_ms() }, timer{ 0 };

    while (!gameOver) {
        long long now = current_time_ms();
        long long delta = now - lastTime;
        lastTime = now;
        timer += delta;

        Input();

        int msPerTick = 1000 / gameSpeed;

        // Processa Lógica em passos fixos
        while (timer >= msPerTick) {
            Logic();
            timer -= msPerTick;
        }

        // Desenha (Interpolado se quiséssemos visual, mas aqui garante FPS alto no terminal)
        Draw();
        sleep_ms(16 /* Pequeno sleep para não fritar a CPU(limita a ~60fps o loop de input / render) */ );
    }

    particleExplosion((int)headX, (int)headY);
    restoreTerminal();
    cout << showcursor << '\r' << cls;

    cout << MAGENTA << "GAME OVER - Score: " << score << RESET << endl;
    return 0;
}