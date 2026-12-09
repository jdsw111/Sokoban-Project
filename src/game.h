#ifndef SOKOBAN_GAME_H
#define SOKOBAN_GAME_H

#include <istream>
#include <ostream>
#include <stack>
#include <string>
#include <vector>

using Board = std::vector<std::string>;

bool validateBoard(const Board& board, std::string& error);
bool readBoard(std::istream& input, Board& board, std::string& error);

struct Game {
    int pushes = 0;

    void begin(const Board& level);
    void restart();
    bool transfer(char direction);
    bool revoke();
    bool check() const;
    bool deadCorner() const;
    int moves() const;
    Board initialBoard() const;
    std::string moveHistory() const;
    void draw(std::ostream& out) const;

private:
    int mp[25][25] = {}, cur[25][25] = {};  // 初始地图、当前地图；有效格从 1 开始
    int m = 0, n = 0, x00 = 0, y00 = 0, x = 0, y = 0;
    std::stack<int> st;  // 1～4 为左、上、右、下行走，5～8 为同方向推箱
    bool transfer(int d1, int d2);
};

#endif
