#include "robot.h"
#include <algorithm>
#include <iostream>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace std;

string ask(const string& prompt) {
    cout << prompt;
    string line;
    if (!getline(cin, line)) throw runtime_error("输入结束。");
    return line;
}

int number(const string& prompt, int low, int high) {
    istringstream in(ask(prompt));
    int n;
    string extra;
    if (!(in >> n) || (in >> extra) || n < low || n > high)
        throw runtime_error("请输入范围内的整数。");
    return n;
}

void summary(const Robot& b) {
    if (b.history.empty()) {
        cout << "当前还没有训练记录。\n";
        return;
    }
    int count = 0, sum = 0;
    for (const auto& r : b.history) {
        if (r.success) {
            ++count;
            sum += r.steps;
        }
    }
    cout << "训练成功 " << count << '/' << b.history.size() << " 回合";
    if (count) cout << "，成功回合平均 " << 1.0 * sum / count << " 步";
    cout << '\n';
}

void records(const Robot& b, int first, int last) {
    cout << "回合\t步数\t结果\t总奖励\t碰撞\n";
    for (int i = first; i <= last; ++i) {
        const auto& r = b.history.at(i - 1);
        cout << i << '\t' << r.steps << '\t' << (r.success ? "成功" : "超时")
             << '\t' << r.reward << '\t' << r.hits << '\n';
    }
}

void demo(const Robot& b) {
    if (b.q.empty()) throw runtime_error("请先训练或加载已训练的存档。");
    Route route = b.evaluate();
    b.grid.show(route.path);
    cout << "路线（行,列）从 1 开始\n";
    for (int s : route.path)
        cout << "(" << s / b.grid.cols + 1 << "," << s % b.grid.cols + 1 << ") ";
    cout << "\n关闭探索后走了 " << route.steps() << " 步，"
         << (route.success ? "到达终点" : (route.cycle ? "重复到达同一位置，陷入循环" : "达到步数上限"));
    int d = b.grid.shortest();
    if (d == -1) cout << "，BFS 判定不可达";
    else {
        cout << "，BFS 最短 " << d << " 步";
        if (route.success) cout << "，相差 " << route.steps() - d << " 步";
    }
    cout << '\n';
    exportReplay(b, route, "replay.html");
    cout << "打开 replay.html 可逐步播放。\n";
}

void menu(Robot& b) {
    while (cin) {
        cout << "\n===== 网格机器人强化学习系统 =====\n"
             << "1 从零训练     2 演示路线     3 查询训练记录\n"
             << "4 保存存档     5 加载存档     6 多种子评估\n"
             << "7 切换地图     8 修改参数     9 探索率对比\n"
             << "10 查看地图和参数    11 查询某格 Q 值    0 退出\n";
        try {
            int choice = number("请选择 > ", 0, 11);
            if (choice == 0) return;
            if (choice == 1) {
                b.train();
                int n = b.cfg.episodes;
                records(b, 1, min(n, 5));
                if (n > 10) cout << "... 其余回合可用菜单 3 逐条查询 ...\n";
                if (n > 5) records(b, max(6, n - 4), n);
                summary(b);
                exportLog(b, "training.csv");
                cout << "全部记录已导出 training.csv。\n";
            } else if (choice == 2) {
                demo(b);
            } else if (choice == 3) {
                summary(b);
                if (b.history.empty()) continue;
                int first = number("起始回合（0 显示全部）> ", 0, b.cfg.episodes);
                if (!first) records(b, 1, b.cfg.episodes);
                else records(b, first, number("结束回合 > ", first, b.cfg.episodes));
            } else if (choice == 4) {
                saveModel(b, "model.txt");
                cout << "已保存到 model.txt，包含地图、参数、Q 表和记录。\n";
            } else if (choice == 5) {
                string file = ask("存档路径（回车选 model.txt）> ");
                b = loadModel(file.empty() ? "model.txt" : file);
                cout << "加载成功。\n";
                b.grid.show();
                b.cfg.show();
                summary(b);
            } else if (choice == 6 || choice == 9) {
                benchmark(b, choice == 9);
            } else if (choice == 7) {
                string file = ask("地图路径（如 data/small.txt，回车恢复默认）> ");
                b.grid = loadGrid(file.empty() ? "data/maze.txt" : file);
                b.q.clear();
                b.history.clear();
                b.grid.show();
                cout << "地图已更新，旧 Q 表和记录已清空。\n";
                int d = b.grid.shortest();
                if (d < 0) cout << "警告：起点与终点不连通。\n";
                else if (d > b.cfg.limit) cout << "警告：步数上限小于最短路。\n";
            } else if (choice == 8) {
                b.cfg.show();
                istringstream input(ask("依次输入 回合数 步数上限 种子 学习率 折扣因子 探索率 移动奖励 碰撞奖励 终点奖励\n> "));
                Config next = readConfig(input);
                string extra;
                if (input >> extra) throw runtime_error("多余参数，原设置不变。");
                b.cfg = next;
                b.q.clear();
                b.history.clear();
                cout << "参数已更新，旧 Q 表和记录已清空。\n";
                if (b.grid.shortest() > b.cfg.limit) cout << "警告：步数上限小于最短路。\n";
            } else if (choice == 10) {
                b.grid.show();
                b.cfg.show();
                summary(b);
            } else if (choice == 11) {
                if (b.q.empty()) throw runtime_error("暂无 Q 表。");
                int r = number("行号（从 1 开始）> ", 1, b.grid.rows);
                int c = number("列号（从 1 开始）> ", 1, b.grid.cols);
                const auto& v = b.q[(r - 1) * b.grid.cols + c - 1];
                cout << "上 " << v[0] << "  右 " << v[1] << "  下 " << v[2] << "  左 " << v[3] << '\n';
            }
        } catch (const exception& e) {
            cout << "提示：" << e.what() << '\n';
        }
    }
}

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    try {
        if (argc > 4) throw runtime_error("用法：robot [模式 [地图文件 [参数文件]]]");
        string mode = argc > 1 ? argv[1] : "--menu";
        Robot b = readInputs(argc > 2 ? argv[2] : "data/maze.txt",
                             argc > 3 ? argv[3] : "data/default.txt");
        b.grid.show();
        b.cfg.show();
        if (mode == "--menu") menu(b);
        else if (mode == "--eval" || mode == "--compare") benchmark(b, mode == "--compare");
        else if (mode == "--demo") {
            b.train();
            summary(b);
            exportLog(b, "training.csv");
            saveModel(b, "model.txt");
            Robot copy = loadModel("model.txt");
            cout << "已重新读取 model.txt。\n";
            demo(copy);
        } else throw runtime_error("支持 --menu、--demo、--eval、--compare。");
    } catch (const exception& e) {
        cerr << "错误：" << e.what() << '\n';
        return 1;
    }
}
