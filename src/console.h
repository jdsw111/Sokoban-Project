#pragma once

#include <string>

void initConsole();
void drawScreen(const std::string& text);
int readKey();
bool readLine(std::string& text);
