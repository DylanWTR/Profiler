#pragma once

#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

namespace profiler {

struct ProfileEvent {
    std::string event_name;
    std::uint64_t start_timestamp_us;
    std::uint64_t duration_us;
    std::uint32_t thread_id;
};

struct ProfileSessionConfig {
    std::string session_name;
    std::string output_filepath;
};

namespace detail {

std::uint64_t get_current_time_us() noexcept {
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch());
    return static_cast<std::uint64_t>(duration.count());
}

std::uint32_t get_current_thread_id() noexcept {
    std::thread::id this_id = std::this_thread::get_id();
    std::size_t hashed_id = std::hash<std::thread::id>{}(this_id);
    return static_cast<std::uint32_t>(hashed_id);
}

class TraceFileWriter {
public:
    bool open_file(const std::string& filepath, const std::string& session_name) {
        output_stream_.open(filepath, std::ios::out | std::ios::trunc);

        if (!output_stream_.is_open()) {
            std::cerr << "Profiler: impossible d’ouvrir le fichier " << filepath << "\n";
            return false;
        }

        output_stream_ << "{\n";
        output_stream_ << "  \"displayTimeUnit\": \"ms\",\n";
        output_stream_ << "  \"otherData\": { \"session\": \"" << session_name << "\" },\n";
        output_stream_ << "  \"traceEvents\": [\n";

        is_first_event_ = true;
        return true;
    }

    void close_file() {
        if (!output_stream_.is_open()) {
            return;
        }

        output_stream_ << "\n  ]\n";
        output_stream_ << "}\n";
        output_stream_.close();
    }

    void write_profile_event(const ProfileEvent& event) {
        if (!output_stream_.is_open()) {
            return;
        }

        if (!is_first_event_) {
            output_stream_ << ",\n";
        } else {
            is_first_event_ = false;
        }

        output_stream_ << "    {\n";
        output_stream_ << "      \"cat\": \"function\",\n";
        output_stream_ << "      \"dur\": " << event.duration_us << ",\n";
        output_stream_ << "      \"name\": \"" << event.event_name << "\",\n";
        output_stream_ << "      \"ph\": \"X\",\n";
        output_stream_ << "      \"pid\": 0,\n";
        output_stream_ << "      \"tid\": " << event.thread_id << ",\n";
        output_stream_ << "      \"ts\": " << event.start_timestamp_us << "\n";
        output_stream_ << "    }";
    }

private:
    std::ofstream output_stream_;
    bool is_first_event_ = true;
};

}  // namespace detail

class ProfileSessionManager {
public:
    static ProfileSessionManager& get_instance() noexcept {
        static ProfileSessionManager instance;
        return instance;
    }

    void start_session(const ProfileSessionConfig& config) {
        if (session_is_active_) {
            stop_session();
        }
        session_is_active_ =
            trace_writer_.open_file(config.output_filepath, config.session_name);
    }

    void stop_session() noexcept {
        if (!session_is_active_) {
            return;
        }

        std::lock_guard<std::mutex> lock(writer_mutex_);
        trace_writer_.close_file();
        session_is_active_ = false;
    }

    void record_event(const ProfileEvent& event) noexcept {
        if (!session_is_active_) {
            return;
        }

        std::lock_guard<std::mutex> lock(writer_mutex_);
        trace_writer_.write_profile_event(event);
    }

    bool is_session_active() const noexcept { return session_is_active_; }

private:
    ProfileSessionManager() = default;
    ~ProfileSessionManager() { stop_session(); }

    ProfileSessionManager(const ProfileSessionManager&) = delete;
    ProfileSessionManager& operator=(const ProfileSessionManager&) = delete;

    detail::TraceFileWriter trace_writer_;
    std::mutex writer_mutex_;
    bool session_is_active_ = false;
};

class ScopeProfiler {
public:
    explicit ScopeProfiler(std::string_view scope_name) noexcept
        : scope_name_(scope_name),
          start_timestamp_us_(detail::get_current_time_us()),
          has_stopped_(false) {}

    ~ScopeProfiler() {
        if (!has_stopped_) {
            stop_profiling();
        }
    }

    void stop_profiling() noexcept {
        std::uint64_t end_timestamp_us = detail::get_current_time_us();
        std::uint64_t duration = end_timestamp_us - start_timestamp_us_;

        ProfileEvent event;
        event.event_name = std::string(scope_name_);
        event.start_timestamp_us = start_timestamp_us_;
        event.duration_us = duration;
        event.thread_id = detail::get_current_thread_id();

        ProfileSessionManager::get_instance().record_event(event);
        has_stopped_ = true;
    }

private:
    std::string scope_name_;
    std::uint64_t start_timestamp_us_;
    bool has_stopped_;
};

}  // namespace profiler

#if defined(_MSC_VER)
#define PROFILER_FUNCTION_SIGNATURE __FUNCSIG__
#else
#define PROFILER_FUNCTION_SIGNATURE __PRETTY_FUNCTION__
#endif

#ifndef PROFILER_ENABLE
#define PROFILER_ENABLE 1
#endif

#if PROFILER_ENABLE

#define PROFILE_BEGIN_SESSION(sessionName, filePath)                               \
    ::profiler::ProfileSessionManager::get_instance().start_session(               \
        ::profiler::ProfileSessionConfig{sessionName, filePath})

#define PROFILE_END_SESSION()                                                      \
    ::profiler::ProfileSessionManager::get_instance().stop_session()

#define PROFILE_SCOPE(scopeName)                                                   \
    ::profiler::ScopeProfiler PROFILER_CONCAT(_scope_profiler_, __LINE__){scopeName}

#define PROFILE_FUNCTION() PROFILE_SCOPE(PROFILER_FUNCTION_SIGNATURE)

#define PROFILER_CONCAT_IMPL(a, b) a##b
#define PROFILER_CONCAT(a, b) PROFILER_CONCAT_IMPL(a, b)

#else
#define PROFILE_BEGIN_SESSION(sessionName, filePath) ((void)0)
#define PROFILE_END_SESSION() ((void)0)
#define PROFILE_SCOPE(scopeName) ((void)0)
#define PROFILE_FUNCTION() ((void)0)
#endif
