#include "console.h"
#include "editor.h"
#include "game.h"
#include "storage.h"
#include <windows.h>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace std;
namespace fs = std::filesystem;

const int levelCount = 3;
struct Round {
    Game game;
    int level = 0;       // 0 表示自定义地图。
    string name;
};

static string levelName(int number) {
    return "第 " + to_string(number) + " / " + to_string(levelCount) + " 关";
}

static bool openMap(const fs::path& file, Board& board, string& error) {
    ifstream in(file, ios::binary);
    if (!in) {
        error = "找不到或无法打开地图：" + file.u8string();
        return false;
    }
    return readBoard(in, board, error);
}

static bool startBuiltin(const fs::path& root, int number, Round& round, string& error) {
    Board board;
    if (!openMap(root / "levels" / (to_string(number) + ".map"), board, error)) return false;
    round.level = number;
    round.name = levelName(number);
    round.game.begin(board);
    return true;
}

static bool chooseCustom(const fs::path& root, Round& round) {
    string error, name;
    while (true) {
        drawScreen("自定义地图\n输入 levels 下的文件名或完整路径，直接回车返回菜单。\n"
                   + error + "\n> ");
        if (!readLine(name) || name.empty()) return false;
        if (name.size() >= 2 && name.front() == '"' && name.back() == '"') {
            name = name.substr(1, name.size() - 2);
        }
        fs::path file = root / "levels" / fs::u8path(name);
        Board board;
        if (openMap(file, board, error)) {
            round.game.begin(board);
            round.level = 0;
            round.name = file.filename().u8string();
            return true;
        }
    }
}

static int chooseLevel() {
    drawScreen("选择内置关卡\n\n1  单箱入门\n2  隔墙运箱\n3  六箱归位\n\n按数字开始，Q 返回。\n");
    while (true) {
        int key = readKey();
        if (key == 'q') return 0;
        if (key >= '1' && key < '1' + levelCount) return key - '0';
    }
}

static string boardScreen(const Round& round) {
    ostringstream out;
    if (round.level == 0) out << "自定义地图  ";
    out << round.name << "    移动步数 " << round.game.moves()
        << "    推箱次数 " << round.game.pushes << "\n\n";
    round.game.draw(out);
    out << '\n';
    return out.str();
}

static void showScores(const fs::path& dataDir) {
    string message;
    while (true) {
        Scores scores;
        string error;
        ostringstream out;
        out << "内置关卡最佳纪录\n步数越少越好；步数相同时，推箱少的成绩优先。\n\n";
        if (readScores(dataDir, scores, error)) {
            for (int i = 0; i < levelCount; ++i) {
                out << "第 " << i + 1 << " 关    ";
                if (scores[i].moves < 0) out << "暂无纪录";
                else out << scores[i].moves << " 步    " << scores[i].pushes << " 次推箱";
                out << '\n';
            }
        } else out << error << '\n';
        drawScreen(out.str() + "\nX 清空纪录    Q 返回\n" + message + "\n");
        int key = readKey();
        if (key == 'q') return;
        if (key == 'x') {
            drawScreen(out.str() + "\n确定清空三关的纪录？按 Y 确认，其他键取消。\n");
            if (readKey() == 'y') {
                if (clearScores(dataDir, error)) message = "纪录已清空。";
                else message = error;
            }
        }
    }
}

static string play(const fs::path& root, Round& round) {
    const fs::path dataDir = root / "data";
    Game& game = round.game;
    string message;
    while (true) {
        string screen = boardScreen(round);
        if (game.check()) {
            if (round.level && !updateScore(dataDir, round.level, game.moves(),
                                            game.pushes, message)) {
                message = "纪录未保存：" + message;
            }
            int next = round.level % levelCount + 1;
            drawScreen(screen + "恭喜通关！\nN 挑战内置第 " + to_string(next)
                       + " 关    R 重玩本关    Q 返回菜单\n" + message + "\n");
            int key;
            do { key = readKey(); } while (key != 'n' && key != 'r' && key != 'q');
            if (key == 'q') return "";
            if (key == 'r') game.restart();
            if (key == 'n' && !startBuiltin(root, next, round, message)) return message;
            message.clear();
            continue;
        }
        screen += "W 上    A 左    S 下    D 右\nU 撤销    R 重开    P 存档并暂停    Q 返回菜单\n";
        if (game.deadCorner()) screen += "有箱子困在非目标墙角，可按 U 撤销或按 R 重开。\n";
        drawScreen(screen + message + "\n");
        int key = readKey();
        message.clear();
        switch (key) {
            case 'w': case 'a': case 's': case 'd':
                if (!game.transfer((char)key)) message = "这个方向走不通。";
                break;
            case 'u':
                if (!game.revoke()) message = "没有可以撤销的移动。";
                break;
            case 'r': game.restart(); break;
            case 'q': return "";
            case 'p':
                if (saveGame(dataDir, game, round.level, round.name, message))
                    return "本局已保存。按 C 可以继续。";
                break;
        }
    }
}

int main() {
    initConsole();
    // 以 exe 的位置定位同级资源，无论从哪个工作目录启动均使用同一套关卡。
    wstring path(32768, L'\0');
    DWORD length = GetModuleFileNameW(nullptr, path.data(), (DWORD)path.size());
    if (!length || length == path.size()) {
        cerr << "无法定位程序所在目录。\n";
        return 1;
    }
    path.resize(length);
    fs::path root = fs::path(path).parent_path().parent_path();
    array<fs::path, levelCount> builtinFiles;
    for (int i = 0; i < levelCount; ++i) {
        builtinFiles[i] = root / "levels" / (to_string(i + 1) + ".map");
    }
    string message;
    while (true) {
        drawScreen("推箱子\n\nG 开始第一关    L 选择内置关卡    M 载入自定义地图\n"
                   "C 继续存档      B 最佳纪录        E 地图编辑器\nQ 退出\n\n" + message + "\n");
        int key = readKey();
        if (key == 'q') return 0;
        message.clear();
        Round round;
        bool ready = false;
        try {
            switch (key) {
                case 'g': ready = startBuiltin(root, 1, round, message); break;
                case 'l': {
                    int number = chooseLevel();
                    if (number) ready = startBuiltin(root, number, round, message);
                    break;
                }
                case 'm': ready = chooseCustom(root, round); break;
                case 'c':
                    ready = loadGame(root / "data", builtinFiles, round.game,
                                     round.level, round.name, message);
                    break;
                case 'b': showScores(root / "data"); break;
                case 'e': message = editMap(root / "levels"); break;
            }
            if (ready) message = play(root, round);
        } catch (const fs::filesystem_error&) {
            message = "文件路径无效或无法访问，请检查路径后重试。";
        }
    }
}
