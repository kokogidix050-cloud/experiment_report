#pragma once
#include <array>
#include <iosfwd>
#include <string>
#include <vector>

// 地图使用行列表示，传给 Q 表的状态编号从 0 开始。
struct Grid {
    int rows = 0, cols = 0, start = -1, goal = -1;
    std::vector<std::string> cells;
    int size() const { return rows * cols; }
    int move(int state, int action) const;
    int shortest() const;
    void show(const std::vector<int>& path = {}) const;
};

struct Config {
    int episodes = 0, limit = 0, seed = 0;
    double alpha = 0, gamma = 0, epsilon = 0;
    double step = 0, hit = 0, win = 0;
    void show() const;
};

struct Record {
    int steps = 0;
    bool success = false;
    double reward = 0;
    int hits = 0;
};

struct Route {
    std::vector<int> path;
    bool success = false;
    bool cycle = false;
    int steps() const { return static_cast<int>(path.size()) - 1; }
};

using Values = std::array<double, 4>; // 上、右、下、左
struct Robot {
    Grid grid;
    Config cfg;
    std::vector<Values> q;
    std::vector<Record> history;
    void train();
    Route evaluate() const;
};

// 文件输入与实验统计
Grid readGrid(std::istream& in);
Grid loadGrid(const std::string& file);
Config readConfig(std::istream& in);
Robot readInputs(const std::string& mapName, const std::string& configName);
void saveModel(const Robot& robot, const std::string& file);
Robot loadModel(const std::string& file);
void exportLog(const Robot& robot, const std::string& file);
void exportReplay(const Robot& robot, const Route& route, const std::string& file);
void benchmark(Robot robot, bool compare);
