#pragma once

#include <array>
#include <atomic>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <format>
#include <mutex>
#include <source_location>
#include <string_view>
#include <utility>

#ifndef LOG_ACTIVE_LEVEL
#define LOG_ACTIVE_LEVEL 0
#endif

namespace fastlog
{
    enum class Level : uint8_t
    {
        Trace = 0,
        Debug = 1,
        Info = 2,
        Warning = 3,
        Error = 4,
        Critical = 5,
        Off = 6,
    };

    namespace detail
    {
        inline std::atomic<int>& runtime_level()
        {
            static std::atomic<int> value{static_cast<int>(Level::Trace)};

            return value;
        }

        inline std::atomic<bool>& color_enabled()
        {
            static std::atomic<bool> value{true};

            return value;
        }

        inline std::atomic<bool>& source_location_enabled()
        {
            static std::atomic<bool> value{false};

            return value;
        }

        inline std::mutex& output_mutex()
        {
            static std::mutex value;

            return value;
        }

        struct LevelInfo
        {
            std::string_view name;
            std::string_view color;
        };

        inline LevelInfo level_info(Level level)
        {
            switch (level)
            {
            case Level::Trace:
                return {"TRACE", "\x1b[90m"};

            case Level::Debug:
                return {"DEBUG", "\x1b[36m"};

            case Level::Info:
                return {"INFO", "\x1b[32m"};

            case Level::Warning:
                return {"WARNING", "\x1b[33m"};

            case Level::Error:
                return {"ERROR", "\x1b[31m"};

            case Level::Critical:
                return {"FATAL", "\x1b[1;31m"};

            case Level::Off:
                return {"OFF", ""};
            }

            return {"?????", ""};
        }

        class Line
        {
          public:
            static constexpr std::size_t capacity = 2048;

            void append(std::string_view text)
            {
                const std::size_t available = capacity - size_;
                const std::size_t count = text.size() < available ? text.size() : available;

                if (count > 0)
                {
                    std::memcpy(data_.data() + size_, text.data(), count);
                    size_ += count;
                }
            }

            void append(char value)
            {
                if (size_ < capacity)
                {
                    data_[size_++] = value;
                }
            }

            template <typename Integer> void append_integer(Integer value)
            {
                char text[32];

                const auto result = std::to_chars(text, text + sizeof(text), value);

                if (result.ec == std::errc{})
                {
                    append(std::string_view{text, static_cast<std::size_t>(result.ptr - text)});
                }
            }

            void append_source_location(const std::source_location& location)
            {
                std::string_view file{location.file_name()};

                const std::size_t separator = file.find_last_of("/\\");
                if (separator != std::string_view::npos)
                {
                    file.remove_prefix(separator + 1);
                }

                append(file);
                append(':');
                append_integer(location.line());
            }

            template <typename... Args> void append_format(std::format_string<Args...> format, Args&&... args)
            {
                constexpr std::string_view marker = "...[truncated]";
                constexpr std::size_t newline_size = 1;

                const std::size_t available = capacity - size_;
                const std::size_t reserved = marker.size() + newline_size;

                const std::size_t payload_capacity = available > reserved ? available - reserved : 0;

                const auto result = std::format_to_n(data_.data() + size_, payload_capacity, format,
                                                     std::forward<Args>(args)...);

                if (result.size > payload_capacity)
                {
                    size_ += payload_capacity;
                    append(marker);
                }
                else
                {
                    size_ += static_cast<std::size_t>(result.size);
                }

                append('\n');
            }

            const char* data() const
            {
                return data_.data();
            }

            std::size_t size() const
            {
                return size_;
            }

          private:
            std::array<char, capacity> data_{};
            std::size_t size_ = 0;
        };

        template <typename... Args>
        inline void write(Level level, const std::source_location& location,
                          std::format_string<Args...> format, Args&&... args)
        {
            Line line;
            const LevelInfo info = level_info(level);
            const bool use_color = color_enabled().load(std::memory_order_relaxed);

            line.append("[");

            if (use_color)
            {
                line.append(info.color);
            }

            line.append(info.name);

            if (use_color)
            {
                line.append("\x1b[0m");
            }

            line.append("] ");

            if (source_location_enabled().load(std::memory_order_relaxed))
            {
                line.append_source_location(location);
                line.append(" | ");
            }

            line.append_format(format, std::forward<Args>(args)...);

            std::lock_guard<std::mutex> lock(output_mutex());

            std::FILE* output = level >= Level::Error ? stderr : stdout;

            std::fwrite(line.data(), 1, line.size(), output);
        }
    } // namespace detail

    inline void set_level(Level level)
    {
        detail::runtime_level().store(static_cast<int>(level), std::memory_order_relaxed);
    }

    inline Level get_level()
    {
        return static_cast<Level>(detail::runtime_level().load(std::memory_order_relaxed));
    }

    inline bool should_log(Level level)
    {
        return level != Level::Off &&
               static_cast<int>(level) >= detail::runtime_level().load(std::memory_order_relaxed);
    }

    inline void set_color_enabled(bool enabled)
    {
        detail::color_enabled().store(enabled, std::memory_order_relaxed);
    }

    inline void set_source_location_enabled(bool enabled)
    {
        detail::source_location_enabled().store(enabled, std::memory_order_relaxed);
    }

    inline void flush()
    {
        std::lock_guard<std::mutex> lock(detail::output_mutex());

        std::fflush(stdout);
        std::fflush(stderr);
    }

    template <typename... Args>
    inline void log(Level level, const std::source_location& location, std::format_string<Args...> format,
                    Args&&... args)
    {
        if (!should_log(level))
        {
            return;
        }

        detail::write(level, location, format, std::forward<Args>(args)...);
    }
} // namespace fastlog

#define LOG_DETAIL_LOG(level, ...) \
    do { \
        if (::fastlog::should_log(level)) \
        { \
            ::fastlog::detail::write( \
                level, \
                std::source_location::current(), \
                __VA_ARGS__); \
        } \
    } while (false)

#if LOG_ACTIVE_LEVEL <= 0
#define LOG_TRACE(...) \
    LOG_DETAIL_LOG(::fastlog::Level::Trace, __VA_ARGS__)
#else
#define LOG_TRACE(...) do { } while (false)
#endif

#if LOG_ACTIVE_LEVEL <= 1
#define LOG_DEBUG(...) \
    LOG_DETAIL_LOG(::fastlog::Level::Debug, __VA_ARGS__)
#else
#define LOG_DEBUG(...) do { } while (false)
#endif

#if LOG_ACTIVE_LEVEL <= 2
#define LOG_INFO(...) \
    LOG_DETAIL_LOG(::fastlog::Level::Info, __VA_ARGS__)
#else
#define LOG_INFO(...) do { } while (false)
#endif

#if LOG_ACTIVE_LEVEL <= 3
#define LOG_WARNING(...) \
    LOG_DETAIL_LOG(::fastlog::Level::Warning, __VA_ARGS__)
#else
#define LOG_WARNING(...) do { } while (false)
#endif

#if LOG_ACTIVE_LEVEL <= 4
#define LOG_ERROR(...) \
    LOG_DETAIL_LOG(::fastlog::Level::Error, __VA_ARGS__)
#else
#define LOG_ERROR(...) do { } while (false)
#endif

#if LOG_ACTIVE_LEVEL <= 5
#define LOG_CRITICAL(...) \
    LOG_DETAIL_LOG(::fastlog::Level::Critical, __VA_ARGS__)
#else
#define LOG_CRITICAL(...) do { } while (false)
#endif
