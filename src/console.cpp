#include "console.h"
#include <conio.h>
#include <windows.h>
#include <iostream>
#include <cwchar>

static bool keyboard = false;
static bool redraw = false;

void initConsole() {
    SetConsoleOutputCP(CP_UTF8);
    DWORD mode;
    keyboard = GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode) != 0;
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (GetConsoleMode(output, &mode)) {
        redraw = SetConsoleMode(output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
    }
}

void drawScreen(const std::string& text) {
    if (redraw) {
        // 回到左上角逐行覆盖，只清除旧行多出来的部分。
        std::string frame = "\x1b[H";
        for (char c : text) {
            if (c == '\n') frame += "\x1b[K";
            frame += c;
        }
        std::cout << frame << "\x1b[J";
    } else {
        std::cout << text;
    }
    std::cout.flush();
}

int readKey() {
    int key;
    if (keyboard) {
        key = _getwch();
        if (key == 0 || key == 0xe0) {
            _getwch();  // 一个功能键会送来两个键码。
            return 0;
        }
    } else {
        key = std::cin.get();
        if (key == EOF) return 'q';
    }
    if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
    return key;
}

bool readLine(std::string& text) {
    if (!keyboard) {
        if (!std::getline(std::cin, text)) return false;
        if (!text.empty() && text.back() == '\r') text.pop_back();
        return true;
    }
    // 文件名允许中文。用宽字符读取整行，再转为程序内部的 UTF-8。
    std::wstring line;
    wchar_t buffer[256];
    DWORD count;
    do {
        if (!ReadConsoleW(GetStdHandle(STD_INPUT_HANDLE), buffer, 256, &count, nullptr)
            || count == 0) return false;
        line.append(buffer, count);
    } while (line.back() != L'\n');
    while (!line.empty() && (line.back() == L'\r' || line.back() == L'\n')) {
        line.pop_back();
    }
    int size = WideCharToMultiByte(CP_UTF8, 0, line.data(), static_cast<int>(line.size()),
                                   nullptr, 0, nullptr, nullptr);
    text.resize(size);
    if (size > 0) {
        WideCharToMultiByte(CP_UTF8, 0, line.data(), static_cast<int>(line.size()),
                            text.data(), size, nullptr, nullptr);
    }
    return true;
}
