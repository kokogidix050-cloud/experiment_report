#include "robot.h"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <stdexcept>

using namespace std;

static ifstream openInput(const string& name) {
    ifstream in(name);
    if (!in) throw runtime_error("无法打开 " + name + "，请检查文件名和工作目录。");
    // 接受 Windows 记事本保存的 UTF-8 BOM。
    if (in.peek() == 0xEF) {
        string bom(3, ' ');
        if (!in.read(&bom[0], 3) || bom != "\xEF\xBB\xBF")
            throw runtime_error("文件编码错误，请使用 UTF-8。");
    }
    return in;
}

static void checkEnd(istream& in) {
    string extra;
    if (in >> extra) throw runtime_error("文件末尾有多余数据。");
    if (in.bad()) throw runtime_error("读取文件失败。");
}

Grid readGrid(istream& in) {
    Grid g;
    if (!(in >> g.rows >> g.cols) || g.rows < 1 || g.cols < 1 ||
        g.rows > 30 || g.cols > 30)
        throw runtime_error("地图为空或尺寸无效，行列数应在 1 到 30 之间。");
    g.cells.resize(g.rows);
    for (int r = 0; r < g.rows; ++r) {
        string& row = g.cells[r];
        if (!(in >> row) || static_cast<int>(row.size()) != g.cols)
            throw runtime_error("第 " + to_string(r + 1) + " 行长度错误。");
        for (int c = 0; c < g.cols; ++c) {
            char ch = row[c];
            if (ch == 'S' || ch == 'G') {
                int& pos = ch == 'S' ? g.start : g.goal;
                if (pos != -1) throw runtime_error("起点或终点重复。");
                pos = r * g.cols + c;
            } else if (ch != '.' && ch != '#') {
                throw runtime_error("地图只允许 S G . # 四种字符。");
            }
        }
    }
    if (g.start < 0 || g.goal < 0) throw runtime_error("缺少起点或终点。");
    return g;
}

Config readConfig(istream& in) {
    Config c;
    if (!(in >> c.episodes >> c.limit >> c.seed >> c.alpha >> c.gamma >> c.epsilon
             >> c.step >> c.hit >> c.win))
        throw runtime_error("参数缺失或格式错误，需输入 9 个数。");
    if (c.episodes < 1 || c.episodes > 10000 || c.limit < 1 || c.limit > 2000 || c.seed < 0)
        throw runtime_error("回合数限 1~10000，步数限 1~2000，种子需为非负整数。");
    if (!(c.alpha > 0 && c.alpha <= 1 && c.gamma >= 0 && c.gamma <= 1 &&
          c.epsilon >= 0 && c.epsilon <= 1))
        throw runtime_error("学习率应在 (0,1]，折扣因子与探索率应在 [0,1]。");
    for (double x : {c.step, c.hit, c.win})
        if (!isfinite(x) || abs(x) > 10000) throw runtime_error("奖励绝对值不能超过 10000。");
    return c;
}

Grid loadGrid(const string& file) {
    auto in = openInput(file);
    Grid grid = readGrid(in);
    checkEnd(in);
    return grid;
}

Robot readInputs(const string& mapName, const string& configName) {
    auto cfgFile = openInput(configName);
    Robot bot;
    bot.grid = loadGrid(mapName);
    bot.cfg = readConfig(cfgFile);
    checkEnd(cfgFile);
    return bot;
}

// 地图、参数、Q 表、逐回合记录放入同一份快照，防止混用不同实验的数据。
void saveModel(const Robot& b, const string& file) {
    ofstream out(file);
    if (!out) throw runtime_error("无法创建存档。");
    const Config& c = b.cfg;
    out << setprecision(17) << "GRID_Q_V1\n" << b.grid.rows << ' ' << b.grid.cols << '\n';
    for (const auto& row : b.grid.cells) out << row << '\n';
    out << c.episodes << ' ' << c.limit << ' ' << c.seed << '\n'
        << c.alpha << ' ' << c.gamma << ' ' << c.epsilon << '\n'
        << c.step << ' ' << c.hit << ' ' << c.win << '\n';
    out << "Q " << b.q.size() << '\n';
    for (const auto& v : b.q)
        out << v[0] << ' ' << v[1] << ' ' << v[2] << ' ' << v[3] << '\n';
    out << "LOG " << b.history.size() << '\n';
    int i = 0;
    for (const auto& r : b.history)
        out << ++i << ' ' << r.steps << ' ' << r.success << ' ' << r.reward << ' ' << r.hits << '\n';
    out.close();
    if (!out) throw runtime_error("存档未能完整写入。");
}

Robot loadModel(const string& file) {
    auto in = openInput(file);
    Robot b;
    string tag;
    int count;
    if (!(in >> tag) || tag != "GRID_Q_V1") throw runtime_error("存档为空或版本不符。");
    b.grid = readGrid(in);
    b.cfg = readConfig(in);
    if (!(in >> tag >> count) || tag != "Q" || (count != b.grid.size() && count != 0))
        throw runtime_error("Q 表大小与地图不符。");
    b.q.resize(count);
    for (auto& row : b.q)
        for (double& x : row)
            if (!(in >> x) || !isfinite(x) || abs(x) > 1e12) throw runtime_error("Q 值损坏。");
    if (!(in >> tag >> count) || tag != "LOG" || count != (b.q.empty() ? 0 : b.cfg.episodes))
        throw runtime_error("训练记录条数错误。");
    for (int i = 1; i <= count; ++i) {
        int id;
        Record r;
        if (!(in >> id >> r.steps >> r.success >> r.reward >> r.hits) ||
            id != i || r.steps < 1 || r.steps > b.cfg.limit || !isfinite(r.reward) ||
            (!r.success && r.steps != b.cfg.limit) || r.hits < 0 || r.hits > r.steps - r.success)
            throw runtime_error("训练记录重复、缺失或内容错误。");
        b.history.push_back(r);
    }
    checkEnd(in);
    return b;
}

void exportLog(const Robot& b, const string& file) {
    ofstream out(file);
    out << "episode,steps,success,reward,hits\n" << setprecision(12);
    int i = 0;
    for (const auto& r : b.history)
        out << ++i << ',' << r.steps << ',' << r.success << ',' << r.reward << ',' << r.hits << '\n';
    out.close();
    if (!out) throw runtime_error("训练 CSV 写入失败。");
}

void exportReplay(const Robot& b, const Route& route, const string& file) {
    auto input = openInput("data/replay.tpl");
    ofstream out(file);
    out << "<!doctype html>\n<html lang=\"zh-CN\"><meta charset=\"UTF-8\">\n"
        << "<script>const board=[";
    for (const auto& row : b.grid.cells) out << "'" << row << "',";
    out << "],path=[";
    for (int s : route.path) out << s << ',';
    out << "],values=[";
    for (int s : route.path) {
        out << '[';
        for (double v : b.q[s]) out << setprecision(12) << v << ',';
        out << "],";
    }
    out << "],logs=[";
    for (const auto& row : b.history) out << (row.success ? row.steps : -row.steps) << ',';
    out << "],bfs=" << b.grid.shortest() << ",episodes=" << b.cfg.episodes
        << ",seed=" << b.cfg.seed << ",outcome='"
        << (route.success ? "到达终点" : (route.cycle ? "陷入循环" : "达到步数上限"))
        << "';</script>\n" << input.rdbuf();
    out.close();
    if (!out) throw runtime_error("回放网页写入失败。");
}
