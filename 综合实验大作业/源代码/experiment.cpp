#include "robot.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

using namespace std;

// 使用副本做独立实验，不覆盖菜单中训练好的模型。每个种子只测试一次确定性路线。
void benchmark(Robot b, bool compare) {
    const vector<int> seeds = {7, 19, 42, 73, 101, 202, 314, 512, 888, 1024};
    vector<double> rates = {b.cfg.epsilon};
    if (compare) rates = {0.0, 0.2, 0.5, 0.9};
    int shortest = b.grid.shortest();
    string name = compare ? "comparison.csv" : "evaluation.csv";
    ofstream out(name);
    out << "epsilon,seed,episodes,max_steps,train_success,success,steps,bfs,gap,reason\n";
    cout << "正式评估关闭探索，每个种子从零训练后测试一次。BFS = "
         << (shortest < 0 ? "不可达" : to_string(shortest)) << '\n';
    for (double rate : rates) {
        b.cfg.epsilon = rate;
        int wins = 0, total = 0, optimal = 0;
        cout << "\n训练探索率 " << rate << "\n种子\t训练成功回合\t评估结果\t评估步数\n";
        for (int seed : seeds) {
            b.cfg.seed = seed;
            b.train();
            Route r = b.evaluate();
            int solved = 0;
            for (const auto& row : b.history) solved += row.success;
            if (r.success) {
                ++wins;
                total += r.steps();
                if (r.steps() == shortest) ++optimal;
            }
            cout << seed << '\t' << solved << "\t\t"
                 << (r.success ? "成功" : (r.cycle ? "循环" : "超时")) << "\t\t" << r.steps() << '\n';
            out << setprecision(12) << rate << ',' << seed << ',' << b.cfg.episodes << ','
                << b.cfg.limit << ',' << solved << ',' << r.success << ',' << r.steps() << ','
                << shortest << ',';
            if (r.success) out << r.steps() - shortest;
            out << ',' << (r.success ? "goal" : (r.cycle ? "cycle" : "limit")) << '\n';
        }
        cout << "成功率 " << wins * 100.0 / seeds.size() << "% (" << wins << '/' << seeds.size()
             << ")，成功平均步数 ";
        if (wins) cout << 1.0 * total / wins;
        else cout << "无成功样本";
        cout << "，最短路线 " << optimal << " 次\n";
    }
    out.close();
    if (!out) throw runtime_error("评估 CSV 写入失败。");
    cout << "已导出 " << name << '\n';
}
