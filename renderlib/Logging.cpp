#include "Logging.h"

#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/base_sink.h>

#include <codecvt>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <locale>
#include <ostream>
#include <mutex>
#include <deque>
#include <unordered_map>
#if defined(__APPLE__) || defined(__linux__)
#include <pwd.h>
#include <unistd.h>
#elif defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__) // WIN32
#include <ShlObj.h>
#endif

// the logs are written to LOGFILE
#define LOGFILE "logfile.log"

static std::filesystem::path sLogFileDirectory = "";
static spdlog::logger* sLogger = nullptr;

namespace {
class CallbackSink : public spdlog::sinks::base_sink<std::mutex>
{
public:
  Logging::SinkId add(std::function<void(const std::string&)> callback,
                      spdlog::level::level_enum level,
                      bool replayHistory)
  {
    std::lock_guard<std::mutex> lock(this->mutex_);
    const auto id = ++m_nextId;
    if (replayHistory) {
      for (const auto& entry : m_history) {
        if (entry.first >= level) {
          callback(entry.second);
        }
      }
    }
    m_callbacks.emplace(id, Subscriber{ std::move(callback), level });
    return id;
  }

  void remove(Logging::SinkId id)
  {
    std::lock_guard<std::mutex> lock(this->mutex_);
    m_callbacks.erase(id);
  }

protected:
  void sink_it_(const spdlog::details::log_msg& msg) override
  {
    spdlog::memory_buf_t formatted;
    this->formatter_->format(msg, formatted);
    const std::string line(formatted.data(), formatted.size());
    if (m_history.size() == 10000) {
      m_history.pop_front();
    }
    m_history.emplace_back(msg.level, line);
    for (const auto& entry : m_callbacks) {
      if (msg.level >= entry.second.level) {
        entry.second.callback(line);
      }
    }
  }
  void flush_() override {}

private:
  struct Subscriber
  {
    std::function<void(const std::string&)> callback;
    spdlog::level::level_enum level;
  };
  Logging::SinkId m_nextId = 0;
  std::deque<std::pair<spdlog::level::level_enum, std::string>> m_history;
  std::unordered_map<Logging::SinkId, Subscriber> m_callbacks;
};

auto sCallbackSink = std::make_shared<CallbackSink>();
}

Logging::SinkId
Logging::AddSink(std::function<void(const std::string&)> callback,
                 spdlog::level::level_enum level,
                 bool replayHistory)
{
  return sCallbackSink->add(std::move(callback), level, replayHistory);
}

void
Logging::RemoveSink(SinkId id)
{
  sCallbackSink->remove(id);
}

void
Logging::Enable(bool enabled)
{
  spdlog::set_level(enabled ? spdlog::level::trace : spdlog::level::off);
}

std::filesystem::path
getLogPath()
{
#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__)
  PWSTR path = nullptr;
  HRESULT hr = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path);
  if (SUCCEEDED(hr)) {
    // Create a wstring_convert object with the appropriate codecvt facet
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;

    // Convert the wide string to a string
    std::string rootdir = converter.to_bytes(path);

    CoTaskMemFree(path);
    return std::filesystem::path(rootdir) / "AllenInstitute" / "agave";
  } else {
    CoTaskMemFree(path);
    std::cout << "Failed to get local app data directory." << std::endl;
    std::cout << "Falling back to user home directory." << std::endl;
    // use user home directory instead
    return std::filesystem::path(getenv("USERPROFILE")) / "AllenInstitute" / "agave";
  }
#elif __APPLE__
  const char* rootdir = getenv("HOME");
  if (!rootdir) {
    struct passwd* pwd = getpwuid(getuid());
    if (pwd)
      rootdir = pwd->pw_dir;
  }
  return std::filesystem::path(rootdir) / "Library" / "Logs" / "AllenInstitute" / "agave";
#elif __linux__
  const char* rootdir = getenv("HOME");
  if (!rootdir) {
    struct passwd* pwd = getpwuid(getuid());
    if (pwd)
      rootdir = pwd->pw_dir;
  }
  return std::filesystem::path(rootdir) / ".agave";
#else
#error "Unknown compiler"
#endif
}

void
Logging::Init()
{
  sLogFileDirectory = getLogPath();
  // make dir if doesn't exist.  throws on error
  std::filesystem::create_directories(sLogFileDirectory);
  std::filesystem::path logFilePath = sLogFileDirectory / LOGFILE;

  // 1. log to stdout
  auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();

  // 2. log to file
  static const size_t MAX_LOG_FILE_SIZE_BYTES = static_cast<size_t>(1024 * 1024 * 4); // 4 MB
  auto file_sink =
    std::make_shared<spdlog::sinks::rotating_file_sink_mt>(logFilePath.string(), MAX_LOG_FILE_SIZE_BYTES, 3);

  // unify the two loggers as the default single logger
  sLogger = new spdlog::logger("agave", { console_sink, file_sink, sCallbackSink });
  spdlog::set_default_logger(std::shared_ptr<spdlog::logger>(sLogger));
  spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] %v");
  spdlog::flush_on(spdlog::level::trace);

  Logging::Enable(true);

  LOG_INFO << "Logging Init DONE";
  LOG_INFO << "Log directory: " << sLogFileDirectory.string();
}
