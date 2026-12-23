// 只在测试时编译。见 README 中的命令，不与 src/main.cpp 一起链接。
#include "../src/robot.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace std;

template<class F> void rejected(F test) {
    try { test(); }
    catch (const runtime_error&) { return; }
    throw runtime_error("无效输入被接受");
}

int main() {
    const string cfg = "data/default.txt";
    auto bot = readInputs("data/maze.txt", cfg);
    assert(bot.grid.shortest() == 20);
    assert(bot.grid.move(0, 0) == 0 && bot.grid.move(2, 1) == 2);
    assert(bot.grid.move(0, 1) == 1 && bot.grid.move(0, 2) == 8);
    bot.train();
    auto route = bot.evaluate();
    assert(route.success && route.steps() == 20 && bot.history.size() == 600);
    int success = 0;
    for (auto r : bot.history) success += r.success;
    assert(success == 592);
    for (int i = 1; i <= route.steps(); ++i) {
        int s = route.path[i - 1], t = route.path[i];
        assert(abs(s/8 - t/8) + abs(s%8 - t%8) == 1 && bot.grid.cells[t/8][t%8] != '#');
    }
    saveModel(bot, "test_roundtrip.tmp");
    Robot copy = loadModel("test_roundtrip.tmp");
    remove("test_roundtrip.tmp");
    assert(copy.q == bot.q && copy.evaluate().path == route.path);
    assert(copy.history.size() == bot.history.size());
    for (size_t i = 0; i < bot.history.size(); ++i) {
        auto x = bot.history[i], y = copy.history[i];
        assert(x.steps == y.steps && x.success == y.success && x.reward == y.reward && x.hits == y.hits);
    }
    // 只有一个动作能直接进入终点。首个动作向上，故在下方放起点。
    istringstream one("2 1 G S");
    bot.grid = readGrid(one);
    bot.cfg.episodes = bot.cfg.limit = 1;
    bot.cfg.epsilon = 0;
    bot.train();
    assert(bot.history[0].success && abs(bot.q[1][0] - 30.0) < 1e-9);

    bot = readInputs("data/maze.txt", "tests/early.txt");
    bot.train();
    assert(bot.evaluate().cycle && bot.evaluate().steps() == 3);
    bot = readInputs("data/maze.txt", "tests/short.txt");
    bot.train();
    assert(!bot.evaluate().success && bot.evaluate().steps() == 10);
    bot = readInputs("data/small.txt", cfg);
    bot.train();
    assert(bot.grid.shortest() == 7 && bot.evaluate().steps() == 7 && bot.evaluate().success);
    bot = readInputs("data/blocked.txt", cfg);
    bot.train();
    assert(bot.grid.shortest() == -1 && !bot.evaluate().success);
    rejected([] { loadGrid("tests/duplicate.txt"); });
    rejected([] { loadGrid("tests/no_such_map.txt"); });
    rejected([] { readInputs("data/maze.txt", "tests/invalid.txt"); });
    rejected([] { loadModel("tests/broken.txt"); });
    for (string text : {"", "1 2 SGX", "1 2 S.", "1 3 S?G", "1 3 SGG"}) {
        istringstream in(text);
        rejected([&] { readGrid(in); });
    }
    cout << "PASS: grid, Q-learning, BFS, evaluation, save/load and invalid input\n";
}
