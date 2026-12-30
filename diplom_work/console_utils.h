#ifndef CONSOLE_UTILS_H
#define CONSOLE_UTILS_H
#include <string>
#include <cstdint>
class ConsoleUtils 
{
public:
    static void ClearScreen();
    static void WaitForEnter();
    static void PrintHeader(const std::string& title);
    static void PrintSeparator();
    static int GetIntegerInput(const std::string& prompt, int min, int max);
    static std::string GetStringInput(const std::string& prompt);
    static bool GetYesNoInput(const std::string& prompt);
    static std::string FormatFileSize(uintmax_t bytes);
    static std::string GetCurrentDateTime();
    static double GetDoubleInput(const std::string& prompt, double min, double max);
}; 

#endif 