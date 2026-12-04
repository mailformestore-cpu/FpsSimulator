#include "Logger.h"

#include <Windows.h>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <vector>

Logger::~Logger() {
    Shutdown();
}

bool Logger::Initialize(const std::string& filePath, LogLevel minLevel) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_initialized && m_file.is_open()) {
        m_file.flush();
        m_file.close();
    }

    m_minLevel = minLevel;
    m_filePath = filePath.empty() ? "FpsSimCore.log" : filePath;

    std::error_code ec;
    std::filesystem::path p(m_filePath);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    m_file.open(m_filePath, std::ios::out | std::ios::app);
    m_initialized = m_file.is_open();
    return m_initialized;
}

void Logger::Shutdown() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_file.is_open()) {
        m_file.flush();
        m_file.close();
    }
    m_initialized = false;
}

void Logger::SetMinLevel(LogLevel minLevel) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_minLevel = minLevel;
}

LogLevel Logger::GetMinLevel() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_minLevel;
}

const char* Logger::LevelToString(LogLevel level) const {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info: return "INFO";
        case LogLevel::Warning: return "WARN";
        case LogLevel::Error: return "ERROR";
        default: return "UNKNOWN";
    }
}

void Logger::Log(LogLevel level, const char* fmt, ...) {
    if (!fmt) {
        return;
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    if (static_cast<int>(level) < static_cast<int>(m_minLevel)) {
        return;
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);

    char msgBuf[2048]{};
    va_list args;
    va_start(args, fmt);
    vsnprintf_s(msgBuf, sizeof(msgBuf), _TRUNCATE, fmt, args);
    va_end(args);

    char lineBuf[2304]{};
    snprintf(
        lineBuf,
        sizeof(lineBuf),
        "[%04u-%02u-%02u %02u:%02u:%02u.%03u] [%s] %s\n",
        st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
        LevelToString(level),
        msgBuf);

    OutputDebugStringA(lineBuf);
    if (m_file.is_open()) {
        m_file << lineBuf;
        if (level >= LogLevel::Warning) {
            m_file.flush();
        }
    }
}

void Logger::LogHResult(LogLevel level, const char* context, long hr) {
    Log(level, "%s failed with HRESULT 0x%08lX", context ? context : "Operation", static_cast<unsigned long>(hr));
}
