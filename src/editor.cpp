#include "editor.h"
#include "console.h"
#include "game.h"
#include <windows.h>
#include <sstream>
#include <iomanip>

namespace fs = std::filesystem;
using namespace std;

static string editorScreen(const Board& board) {
    ostringstream out;
    out << "地图编辑器   行、列均从 1 开始\n\n    ";
    for (int col = 1; col <= (int)board[0].size(); ++col) {
        out << (col >= 10 ? char('0' + col / 10) : ' ');
    }
    out << "\n    ";
    for (int col = 1; col <= (int)board[0].size(); ++col) out << col % 10;
    out << '\n';
    for (int row = 0; row < (int)board.size(); ++row) {
        out << setw(2) << row + 1 << "  " << board[row] << '\n';
    }
    out << "\nP 行 列 符号   放置元素（例如 P 2 3 @）\n"
        << "D 行 列        清为空地\n"
        << "# 墙   . 目标   $ 箱   @ 人   * 箱在目标上   + 人在目标上\n"
        << "S 保存   Q 返回菜单   输入指令后按回车\n";
    return out.str();
}

static bool saveMap(const fs::path& levels, string name, const Board& board, string& message) {
    if (name.empty() || name.find_first_of("\\/:*?\"<>|") != string::npos) {
        message = "请输入 levels 目录下的文件名，例如 练习.map。";
        return false;
    }
    fs::path file = fs::u8path(name);
    if (!file.has_extension()) file += ".map";
    if (file.extension() != ".map") {
        message = "编辑器使用 .map 扩展名。";
        return false;
    }
    ostringstream out;
    out << board.size() << ' ' << board[0].size() << '\n';
    for (const string& row : board) out << row << '\n';
    string data = out.str();
    fs::path path = levels / file;
    // CREATE_NEW 只新建文件，已有的内置关卡和其他地图都不会被覆盖。
    HANDLE handle = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        message = "无法新建地图。请检查文件名、目录权限，或换用未被占用的名字。";
        return false;
    }
    DWORD written = 0;
    bool ok = WriteFile(handle, data.data(), (DWORD)data.size(), &written, nullptr)
              && written == data.size();
    if (!CloseHandle(handle)) ok = false;
    if (!ok) {
        DeleteFileW(path.c_str());
        message = "地图写入失败。";
        return false;
    }
    message = "已保存到 levels/" + file.u8string() + "。按 M 可载入试玩。";
    return true;
}

string editMap(const fs::path& levels) {
    string line, extra, message;
    int rows, cols;
    while (true) {
        drawScreen("创建地图\n" + message + "\n输入行数和列数（1 到 20），例如 6 8。直接回车返回菜单。\n> ");
        if (!readLine(line) || line.empty()) return "";
        istringstream input(line);
        if (input >> rows >> cols && !(input >> extra) &&
            rows >= 1 && rows <= 20 && cols >= 1 && cols <= 20) break;
        message = "尺寸有误，请输入两个范围内的整数。";
    }
    Board board(rows, string(cols, ' '));
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            if (r == 0 || c == 0 || r == rows - 1 || c == cols - 1) board[r][c] = '#';
        }
    }
    message.clear();
    while (true) {
        string screen = editorScreen(board);
        drawScreen(screen + message + "\n> ");
        if (!readLine(line)) return "";
        istringstream input(line);
        string command;
        input >> command;
        if ((command == "q" || command == "Q") && !(input >> extra)) return "";
        if ((command == "s" || command == "S") && !(input >> extra)) {
            if (!validateBoard(board, message)) continue;
            drawScreen(screen + "\n输入新地图的文件名（直接回车继续编辑）\n> ");
            if (!readLine(line)) return "";
            if (line.empty()) continue;
            if (saveMap(levels, line, board, message)) return message;
            continue;
        }
        int row, col;
        char tile = ' ';
        bool place = command == "P" || command == "p";
        bool erase = command == "D" || command == "d";
        if ((!place && !erase) || !(input >> row >> col) ||
            (place && (!(input >> tile) || string("#.$@*+").find(tile) == string::npos)) ||
            (input >> extra)) {
            message = "指令格式有误。放置可用 P 2 3 @，清空可用 D 2 3。";
        } else if (row < 1 || row > rows || col < 1 || col > cols) {
            message = "行号或列号超出地图范围。";
        } else {
            board[row - 1][col - 1] = tile;
            message.clear();
        }
    }
}
