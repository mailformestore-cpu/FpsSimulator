#pragma once

#include <fstream>
#include <mutex>
#include <string>

enum class LogLevel : int {
    Debug = 0,
    Info = 1,
    Warning = 2,
    Error = 3
};

class Logger {
public:
    Logger() = default;
    ~Logger();

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    bool Initialize(const std::string& filePath, LogLevel minLevel = LogLevel::Info);
    void Shutdown();

    void SetMinLevel(LogLevel minLevel);
    LogLevel GetMinLevel() const;

    void Log(LogLevel level, const char* fmt, ...);
    void LogHResult(LogLevel level, const char* context, long hr);

private:
    const char* LevelToString(LogLevel level) const;

    mutable std::mutex m_mutex;
    std::ofstream m_file;
    std::string m_filePath;
    LogLevel m_minLevel = LogLevel::Info;
    bool m_initialized = false;
};
