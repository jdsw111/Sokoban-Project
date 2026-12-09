#ifndef SOKOBAN_STORAGE_H
#define SOKOBAN_STORAGE_H

#include "game.h"
#include <array>
#include <filesystem>

bool saveGame(const std::filesystem::path& dataDir, const Game& game,
              int level, const std::string& name, std::string& error);
bool loadGame(const std::filesystem::path& dataDir,
              const std::array<std::filesystem::path, 3>& builtinFiles,
              Game& game, int& level, std::string& name, std::string& error);

struct Score {
    int moves = -1;  // 还没有通关记录
    int pushes = 0;
};
using Scores = std::array<Score, 3>;

bool readScores(const std::filesystem::path& dataDir, Scores& scores, std::string& error);
bool updateScore(const std::filesystem::path& dataDir, int level, int moves,
                 int pushes, std::string& error);
bool clearScores(const std::filesystem::path& dataDir, std::string& error);

#endif
