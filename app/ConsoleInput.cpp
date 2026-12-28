#include "app/ConsoleInput.h"

#include <iostream>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace daw {
#ifdef _WIN32
namespace {
std::string toUtf8(const std::wstring& wide)
{
    const int size = static_cast<int>(wide.size());
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), size, nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), size, utf8.data(), length, nullptr, nullptr);
    return utf8;
}

// std::cin não entrega acentos no console do Windows: ler em UTF-16.
bool readConsoleLine(HANDLE input, std::string& utf8Line)
{
    std::wstring line;
    wchar_t c = 0;
    DWORD read = 0;
    while (ReadConsoleW(input, &c, 1, &read, nullptr) && read == 1) {
        if (c == L'\n') {
            utf8Line = toUtf8(line);
            return line.empty() || line.front() != L'\x1a';  // Ctrl+Z
        }
        if (c != L'\r') {
            line += c;
        }
    }
    return false;
}
}  // namespace

void useUtf8Console()
{
    SetConsoleOutputCP(CP_UTF8);
}

bool readLine(std::string& utf8Line)
{
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(input, &mode)) {
        return readConsoleLine(input, utf8Line);
    }
    return static_cast<bool>(std::getline(std::cin, utf8Line));  // redirecionado: já em UTF-8
}
#else
void useUtf8Console() {}

bool readLine(std::string& utf8Line)
{
    return static_cast<bool>(std::getline(std::cin, utf8Line));
}
#endif
}  // namespace daw
