#include "robot.h"
#include <algorithm>
#include <iostream>
#include <queue>
#include <random>

using namespace std;

int Grid::move(int s, int a) const {
    static const int dr[] = {-1, 0, 1, 0};
    static const int dc[] = {0, 1, 0, -1};
    int r = s / cols + dr[a], c = s % cols + dc[a];
    // 越界和撞墙都消耗一步，位置保持不变。
    if (r < 0 || r >= rows || c < 0 || c >= cols || cells[r][c] == '#')
        return s;
    return r * cols + c;
}

int Grid::shortest() const {
    vector<int> dist(size(), -1);
    queue<int> todo;
    dist[start] = 0;
    todo.push(start);
    while (!todo.empty()) {
        int s = todo.front();
        todo.pop();
        if (s == goal) return dist[s];
        for (int a = 0; a < 4; ++a) {
            int next = move(s, a);
            if (dist[next] == -1) {
                dist[next] = dist[s] + 1;
                todo.push(next);
            }
        }
    }
    return -1;
}

void Grid::show(const vector<int>& path) const {
    auto view = cells;
    for (int s : path)
        if (s != start && s != goal) view[s / cols][s % cols] = '*';
    for (const auto& row : view) {
        for (char ch : row) cout << ' ' << ch;
        cout << '\n';
    }
    cout << "S 起点  G 终点  # 障碍  . 空地  * 路线\n";
}

void Config::show() const {
    cout << "训练 " << episodes << " 回合，每回合最多 " << limit << " 步，种子 " << seed
         << "\n学习率 " << alpha << "  折扣因子 " << gamma << "  探索率 " << epsilon
         << "\n普通移动 " << step << "  碰撞 " << hit << "  到达终点 " << win << '\n';
}

// 相同价值按上、右、下、左的顺序取第一个，评估中没有随机动作。
static int greedy(const Values& row) {
    return static_cast<int>(max_element(row.begin(), row.end()) - row.begin());
}

void Robot::train() {
    q.assign(grid.size(), Values{});
    history.clear();
    mt19937 rng(cfg.seed);
    for (int i = 0; i < cfg.episodes; ++i) {
        int s = grid.start;
        Record rec;
        while (rec.steps < cfg.limit) {
            // 把相同种子的原始随机数按固定方式映射，便于跨编译器复现。
            double u = rng() / 4294967296.0;
            int a = u < cfg.epsilon ? static_cast<int>(rng() % 4) : greedy(q[s]);
            int next = grid.move(s, a);
            bool done = next == grid.goal;
            double reward = done ? cfg.win : (next == s ? cfg.hit : cfg.step);

            // Q-learning 的目标值。终点没有下一步，不能继续折算价值。
            double target = reward;
            if (!done) target += cfg.gamma * q[next][greedy(q[next])];
            q[s][a] += cfg.alpha * (target - q[s][a]);

            ++rec.steps;
            rec.reward += reward;
            if (next == s) ++rec.hits;
            s = next;
            if (done) {
                rec.success = true;
                break;
            }
        }
        history.push_back(rec);
    }
}

Route Robot::evaluate() const {
    Route result;
    int s = grid.start;
    vector<bool> seen(grid.size(), false);
    result.path.push_back(s);
    seen[s] = true;
    while (result.steps() < cfg.limit) {
        s = grid.move(s, greedy(q.at(s)));
        result.path.push_back(s);
        if (s == grid.goal) {
            result.success = true;
            break;
        }
        // 固定策略在相同状态一定重复相同动作，可提前判定陷入循环。
        if (seen[s]) {
            result.cycle = true;
            break;
        }
        seen[s] = true;
    }
    return result;
}
