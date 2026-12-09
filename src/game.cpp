#include "game.h"
#include <cctype>
#include <sstream>

using namespace std;

// 同一格中，站在目标点上的人和箱子分别记为 5 和 6。
static int dig(char c) {
    switch (c) {
        case '#': return 2;
        case ' ': return 0;
        case '$': return 1;
        case '@': return 3;
        case '.': return 4;
        case '+': return 5;
        case '*': return 6;
        default: return -1;
    }
}

bool validateBoard(const Board& board, string& error) {
    error.clear();
    if (board.empty() || board.size() > 20 || board[0].empty() || board[0].size() > 20) {
        error = "地图的行数、列数都应在 1 到 20 之间。";
        return false;
    }

    int players = 0, boxes = 0, goals = 0;
    for (size_t i = 0; i < board.size(); ++i) {
        if (board[i].size() != board[0].size()) {
            error = "地图第 " + to_string(i + 1) + " 行的列数与首行不同。";
            return false;
        }
        for (size_t j = 0; j < board[i].size(); ++j) {
            int cell = dig(board[i][j]);
            if (cell < 0) {
                error = "地图第 " + to_string(i + 1) + " 行、第 " + to_string(j + 1)
                       + " 列出现非法字符。";
                return false;
            }
            if (cell == 3 || cell == 5) ++players;
            if (cell == 1 || cell == 6) ++boxes;
            if (cell == 4 || cell == 5 || cell == 6) ++goals;
        }
    }
    if (players != 1) error = "地图必须恰好有一名玩家。";
    else if (boxes == 0 || boxes != goals) error = "箱子和目标点须数量相等，并且至少各有一个。";
    return error.empty();
}

bool readBoard(istream& input, Board& board, string& error) {
    string line;
    getline(input, line);
    if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
    istringstream header(line);
    int rows, cols;
    char extra;
    if (!(header >> rows) || !isspace(header.peek()) || !(header >> cols) || header >> extra) {
        error = "地图文件首行应为用空格分隔的行数和列数。";
        return false;
    }
    if (rows < 1 || rows > 20 || cols < 1 || cols > 20) {
        error = "地图的行数、列数都应在 1 到 20 之间。";
        return false;
    }

    Board level;
    for (int i = 0; i < rows; ++i) {
        if (!getline(input, line)) {
            error = "地图行数少于文件头声明的行数。";
            return false;
        }
        // 兼容 CRLF 换行，行末空格是地图的一部分，要保留。
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (static_cast<int>(line.size()) != cols) {
            error = "地图第 " + to_string(i + 1) + " 行的长度与声明的列数不符。";
            return false;
        }
        level.push_back(line);
    }
    if (getline(input, line)) {
        error = "地图行数多于文件头声明的行数。";
        return false;
    }
    if (!input.eof() || input.bad()) {
        error = "读取地图文件时发生错误。";
        return false;
    }
    if (!validateBoard(level, error)) return false;
    board = level;
    return true;
}

void Game::begin(const Board& level) {
    // 调用前已校验过行列与人物。数组外围填墙，可直接判定无围墙地图的边界。
    m = static_cast<int>(level.size());
    n = static_cast<int>(level[0].size());
    for (int i = 0; i < 25; i++)
        for (int j = 0; j < 25; j++) mp[i][j] = 2;
    for (int i = 1; i <= m; i++) {
        for (int j = 1; j <= n; j++) {
            mp[i][j] = dig(level[i - 1][j - 1]);
            if (mp[i][j] == 3 || mp[i][j] == 5) {
                x00 = i;
                y00 = j;
            }
        }
    }
    restart();
}

void Game::restart() {
    pushes = 0;
    while (!st.empty()) st.pop();
    for (int i = 0; i < 25; i++)
        for (int j = 0; j < 25; j++) cur[i][j] = mp[i][j];
    x = x00;
    y = y00;
}

void Game::draw(ostream& out) const {
    for (int i = 1; i <= m; i++) {
        for (int j = 1; j <= n; j++) {
            switch (cur[i][j]) {
                case 2: out << '#'; break;
                case 0: out << ' '; break;
                case 1: out << '$'; break;
                case 3: out << '@'; break;
                case 4: out << '.'; break;
                case 5: out << '+'; break;
                case 6: out << '*'; break;
            }
        }
        out << '\n';
    }
}

bool Game::transfer(char direction) {
    switch (tolower(static_cast<unsigned char>(direction))) {
        case 'a': return transfer(0, -1);
        case 'w': return transfer(-1, 0);
        case 'd': return transfer(0, 1);
        case 's': return transfer(1, 0);
        default: return false;
    }
}

bool Game::transfer(int d1, int d2) {
    // carcur 把七种格子分成空格（0）、箱子（1）、墙（2）和人物（-1）。
    static const int carcur[] = {0, 1, 2, -1, 0, -1, 1};
    int num, x1 = x + d1, y1 = y + d2, x2 = x + 2*d1, y2 = y + 2*d2;
    if (x1 < 1 || x1 > m || y1 < 1 || y1 > n) return false;
    if (d2 == -1) num = 1;
    else if (d2 == 1) num = 3;
    else if (d1 == -1) num = 2;
    else num = 4;

    if (carcur[cur[x1][y1]] == 0) {  // 只走路
        st.push(num);
        if (cur[x][y] == 3) cur[x][y] = 0;
        else cur[x][y] = 4;
        if (cur[x1][y1] == 0) cur[x1][y1] = 3;
        else cur[x1][y1] = 5;
    } else if (carcur[cur[x1][y1]] == 1 && carcur[cur[x2][y2]] == 0) {
        // 相邻格里有箱子时，前面一格最多到地图外围的墙。
        st.push(num + 4);
        if (cur[x][y] == 3) cur[x][y] = 0;
        else cur[x][y] = 4;
        if (cur[x1][y1] == 1) cur[x1][y1] = 3;
        else cur[x1][y1] = 5;
        if (cur[x2][y2] == 0) cur[x2][y2] = 1;
        else cur[x2][y2] = 6;
        ++pushes;
    } else {
        return false;
    }
    x = x1;
    y = y1;
    return true;
}

bool Game::revoke() {
    if (st.empty()) return false;
    int t = st.top();
    st.pop();
    bool pushed = t > 4;
    if (pushed) t -= 4;
    int x1 = x, y1 = y;
    if (t == 1) y1 = y + 1;
    else if (t == 2) x1 = x + 1;
    else if (t == 3) y1 = y - 1;
    else x1 = x - 1;

    if (cur[x1][y1] == 0) cur[x1][y1] = 3;
    else cur[x1][y1] = 5;
    if (!pushed) {
        if (cur[x][y] == 3) cur[x][y] = 0;
        else cur[x][y] = 4;
    } else {
        // 箱子和玩家原来的位置分处玩家两侧。
        int x2 = 2*x - x1, y2 = 2*y - y1;
        if (cur[x][y] == 3) cur[x][y] = 1;
        else cur[x][y] = 6;
        if (cur[x2][y2] == 1) cur[x2][y2] = 0;
        else cur[x2][y2] = 4;
        --pushes;
    }
    x = x1;
    y = y1;
    return true;
}

bool Game::check() const {
    for (int i = 1; i <= m; i++) {
        for (int j = 1; j <= n; j++) {
            if (cur[i][j] == 1) return false;
        }
    }
    return m != 0;
}

bool Game::deadCorner() const {
    for (int i = 1; i <= m; i++) {
        for (int j = 1; j <= n; j++) {
            if (cur[i][j] != 1) continue;
            bool vertical = cur[i-1][j] == 2 || cur[i+1][j] == 2;
            bool horizontal = cur[i][j-1] == 2 || cur[i][j+1] == 2;
            if (vertical && horizontal) return true;
        }
    }
    return false;
}

int Game::moves() const {
    return static_cast<int>(st.size());
}

Board Game::initialBoard() const {
    const char symbols[] = " $#@.+*";
    Board level(m, string(n, ' '));
    for (int i = 1; i <= m; i++)
        for (int j = 1; j <= n; j++)
            level[i - 1][j - 1] = symbols[mp[i][j]];
    return level;
}

string Game::moveHistory() const {
    const char keys[] = "awds";
    stack<int> steps = st;
    string history(steps.size(), ' ');
    while (!steps.empty()) {
        int t = steps.top();
        if (t > 4) t -= 4;
        history[steps.size() - 1] = keys[t - 1];
        steps.pop();
    }
    return history;
}
