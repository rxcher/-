// SkinModel.h - модель распространения стригущего лишая по участку кожи N x N.
// Файл не зависит от Windows, поэтому модель можно проверять отдельно от интерфейса.
#pragma once
#include <vector>
#include <random>
#include <ctime>

// Состояние клетки кожи
enum class CellState { Healthy, Infected, Immune };

struct Cell {
    CellState state;
    int timer;      // сколько единиц времени клетка находится в текущем состоянии
};

// Количество клеток каждого вида
struct Counts {
    int healthy;
    int infected;
    int immune;
};

class SkinModel {
public:
    static const int MIN_SIZE = 3;
    static const int MAX_SIZE = 101;

    SkinModel() : n(0), prob(0.5), sickTime(6), immuneTime(4), diagonal(false), t(0),
        gen((unsigned)std::time(nullptr)) {
    }

    // Размер должен быть нечётным, чтобы существовала центральная клетка
    static bool isValidSize(int size) {
        return size >= MIN_SIZE && size <= MAX_SIZE && size % 2 == 1;
    }

    // Новый участок: все клетки здоровы, заражена только центральная
    void setup(int size, double p, int sick, int immune, bool useDiagonal) {
        n = size;
        prob = p;
        sickTime = sick;
        immuneTime = immune;
        diagonal = useDiagonal;
        t = 0;
        Cell healthy = { CellState::Healthy, 0 };
        cells.assign(n * n, healthy);
        infect(n / 2, n / 2);
    }

    void setSeed(unsigned seed) { gen.seed(seed); }

    // Заразить здоровую клетку вручную (щелчок мышью)
    bool infect(int row, int col) {
        if (!inside(row, col)) return false;
        Cell& c = cells[row * n + col];
        if (c.state != CellState::Healthy) return false;
        c.state = CellState::Infected;
        c.timer = 0;
        return true;
    }

    // Одна единица времени. Все клетки меняются одновременно:
    // новое состояние строится в копии по старому состоянию
    void step() {
        std::vector<Cell> next = cells;
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                const Cell& cur = cells[r * n + c];
                Cell& upd = next[r * n + c];

                if (cur.state == CellState::Infected) {
                    // попытка заразить каждую здоровую соседнюю клетку
                    for (int dr = -1; dr <= 1; dr++)
                        for (int dc = -1; dc <= 1; dc++) {
                            if (dr == 0 && dc == 0) continue;
                            if (!diagonal && dr != 0 && dc != 0) continue;
                            int nr = r + dr, nc = c + dc;
                            if (!inside(nr, nc)) continue;
                            Cell& nb = next[nr * n + nc];
                            if (cells[nr * n + nc].state == CellState::Healthy &&
                                nb.state == CellState::Healthy && chance()) {
                                nb.state = CellState::Infected;
                                nb.timer = 0;
                            }
                        }
                    // через sickTime единиц времени клетка становится невосприимчивой
                    upd.timer = cur.timer + 1;
                    if (upd.timer >= sickTime) {
                        upd.state = CellState::Immune;
                        upd.timer = 0;
                    }
                }
                else if (cur.state == CellState::Immune) {
                    // иммунитет действует immuneTime единиц, потом клетка снова здорова
                    upd.timer = cur.timer + 1;
                    if (upd.timer >= immuneTime) {
                        upd.state = CellState::Healthy;
                        upd.timer = 0;
                    }
                }
            }
        }
        cells.swap(next);
        t++;
    }

    Counts counts() const {
        Counts k = { 0, 0, 0 };
        for (const Cell& c : cells) {
            if (c.state == CellState::Healthy) k.healthy++;
            else if (c.state == CellState::Infected) k.infected++;
            else k.immune++;
        }
        return k;
    }

    bool isOver() const { return counts().infected == 0; }

    int size() const { return n; }
    int time() const { return t; }
    double probability() const { return prob; }
    const Cell& at(int row, int col) const { return cells[row * n + col]; }

private:
    int n;
    double prob;
    int sickTime;
    int immuneTime;
    bool diagonal;
    int t;
    std::vector<Cell> cells;
    std::mt19937 gen;

    bool inside(int row, int col) const { return row >= 0 && row < n && col >= 0 && col < n; }

    bool chance() {
        std::uniform_real_distribution<double> d(0.0, 1.0);
        return d(gen) < prob;
    }
};

// История численности клеток по шагам - для графика и итогов
class History {
public:
    void clear() { data.clear(); }
    void add(const Counts& k) { data.push_back(k); }
    const std::vector<Counts>& items() const { return data; }
    int length() const { return (int)data.size(); }

    // Наибольшее число заражённых клеток и момент, когда оно было
    int peak(int& when) const {
        int best = 0;
        when = 0;
        for (int i = 0; i < (int)data.size(); i++)
            if (data[i].infected > best) {
                best = data[i].infected;
                when = i;
            }
        return best;
    }

private:
    std::vector<Counts> data;
};
