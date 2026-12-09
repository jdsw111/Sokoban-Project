#include "storage.h"
#include <windows.h>
#include <fstream>
#include <sstream>

using namespace std;
namespace fs = std::filesystem;

static bool makeDataDir(const fs::path& dir, string& error) {
    error_code ec;
    fs::create_directories(dir, ec);
    if (ec) error = "无法创建数据目录，请检查目录的写入权限。";
    return !ec;
}

// 临时文件和正式文件放在同一目录，全部写完后才替换旧文件。
static bool writeFile(const fs::path& file, const string& text, string& error) {
    fs::path temp = file;
    temp += "." + to_string(GetCurrentProcessId()) + ".tmp";
    ofstream out(temp, ios::binary | ios::trunc);
    if (!out) {
        error = "无法创建临时文件，请检查目录的写入权限。";
        return false;
    }
    out << text;
    out.close();
    if (out && MoveFileExW(temp.c_str(), file.c_str(),
                           MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    error_code ec;
    fs::remove(temp, ec);
    error = "文件写入失败，请检查磁盘空间或文件是否被占用。";
    return false;
}

// 一行恰好有两个整数。拒绝数字后面夹带的其他内容。
static bool twoNumbers(const string& line, int& a, int& b) {
    istringstream in(line);
    char extra;
    return (in >> a >> b) && !(in >> extra);
}

static bool validName(const string& name) {
    if (name.empty() || name.size() > 1024) return false;
    for (unsigned char c : name) {
        if (c < 32 || c == 127) return false;
    }
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name.data(),
                               static_cast<int>(name.size()), nullptr, 0) > 0;
}

bool saveGame(const fs::path& dataDir, const Game& game, int level,
              const string& name, string& error) {
    if (level < 0 || level > 3 || !validName(name)) {
        error = "关卡编号或名称无效，无法保存。";
        return false;
    }
    const Board initial = game.initialBoard();
    if (!validateBoard(initial, error) || !makeDataDir(dataDir, error)) return false;
    const string history = game.moveHistory();
    ostringstream out;
    out << "SOKOBAN-SAVE-1\n" << level << '\n' << name << '\n'
        << game.moves() << ' ' << game.pushes << '\n' << history << '\n'
        << initial.size() << ' ' << initial.front().size() << '\n';
    for (const string& row : initial) out << row << '\n';
    return writeFile(dataDir / "progress.sav", out.str(), error);
}

bool loadGame(const fs::path& dataDir, const array<fs::path, 3>& builtinFiles,
              Game& game, int& level, string& name, string& error) {
    ifstream in(dataDir / "progress.sav");
    if (!in) {
        error = "找不到或无法打开存档。";
        return false;
    }
    string header, id, savedName, counts, history;
    int moves, pushes;
    if (!getline(in, header) || header != "SOKOBAN-SAVE-1" ||
        !getline(in, id) || id.size() != 1 || id[0] < '0' || id[0] > '3' ||
        !getline(in, savedName) || !validName(savedName) ||
        !getline(in, counts) || !twoNumbers(counts, moves, pushes) ||
        moves < 0 || pushes < 0 || pushes > moves ||
        !getline(in, history) || history.size() != static_cast<size_t>(moves)) {
        error = "存档的格式、关卡信息或步数有误。";
        return false;
    }
    Board initial;
    if (!readBoard(in, initial, error)) return false;
    int savedLevel = id[0] - '0';
    if (savedLevel != 0) {
        ifstream source(builtinFiles[savedLevel - 1], ios::binary);
        Board original;
        if (!source || !readBoard(source, original, error) || original != initial) {
            error = "存档中的地图与对应的内置关卡不一致，或关卡文件无法读取。";
            return false;
        }
    }

    // 用一次新的挑战重走有效步骤，同时还原撤销记录。中途失败仍保留原局面。
    Game restored;
    restored.begin(initial);
    for (char key : history) {
        if (restored.check() || !restored.transfer(key)) {
            error = "存档中的移动和地图不符。";
            return false;
        }
    }
    if (restored.pushes != pushes) {
        error = "存档中的推箱次数与实际操作不符。";
        return false;
    }
    game = std::move(restored);
    level = savedLevel;
    name = savedName;
    return true;
}

bool readScores(const fs::path& dataDir, Scores& scores, string& error) {
    fs::path file = dataDir / "records.txt";
    Scores result{};
    error_code ec;
    if (!fs::exists(file, ec) && !ec) {
        scores = result;
        return true;
    }
    ifstream in(file);
    if (!in) {
        error = "无法打开纪录文件。";
        return false;
    }
    string line;
    if (!getline(in, line) || line != "SOKOBAN-RECORDS-1") {
        error = "纪录文件格式有误。";
        return false;
    }
    for (Score& s : result) {
        if (!getline(in, line) || !twoNumbers(line, s.moves, s.pushes) ||
            s.moves < -1 || s.pushes < 0 ||
            (s.moves == -1 ? s.pushes != 0 : s.pushes > s.moves)) {
            error = "纪录文件中的步数或推数有误。";
            return false;
        }
    }
    if (getline(in, line) || in.bad()) {
        error = "纪录文件行数有误或读取失败。";
        return false;
    }
    scores = result;
    return true;
}

static bool writeScores(const fs::path& dataDir, const Scores& scores, string& error) {
    ostringstream out;
    out << "SOKOBAN-RECORDS-1\n";
    for (const Score& s : scores) out << s.moves << ' ' << s.pushes << '\n';
    return writeFile(dataDir / "records.txt", out.str(), error);
}

// 两个窗口同时通关时，一次只允许一个窗口修改成绩表。
static HANDLE lockScores(const fs::path& dataDir, string& error) {
    if (!makeDataDir(dataDir, error)) return INVALID_HANDLE_VALUE;
    HANDLE lock = CreateFileW((dataDir / "records.lock").c_str(), GENERIC_WRITE | DELETE,
                              0, nullptr, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (lock == INVALID_HANDLE_VALUE) error = "纪录文件正被占用，或目录无法写入。";
    return lock;
}

bool updateScore(const fs::path& dataDir, int level, int moves, int pushes, string& error) {
    if (level < 1 || level > 3 || moves < 0 || pushes < 0 || pushes > moves) {
        error = "关卡编号或成绩无效。";
        return false;
    }
    HANDLE lock = lockScores(dataDir, error);
    if (lock == INVALID_HANDLE_VALUE) return false;
    Scores scores;
    bool ok = readScores(dataDir, scores, error);
    if (ok) {
        Score& best = scores[level - 1];
        if (best.moves == -1 || moves < best.moves ||
            (moves == best.moves && pushes < best.pushes)) {
            best = {moves, pushes};
            ok = writeScores(dataDir, scores, error);
        }
    }
    CloseHandle(lock);
    return ok;
}

bool clearScores(const fs::path& dataDir, string& error) {
    HANDLE lock = lockScores(dataDir, error);
    if (lock == INVALID_HANDLE_VALUE) return false;
    bool ok = writeScores(dataDir, Scores{}, error);
    CloseHandle(lock);
    return ok;
}
