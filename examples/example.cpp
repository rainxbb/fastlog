#include <fastlog/fastlog.hpp>

#include <string>

int main()
{
    fastlog::set_level(fastlog::Level::Debug);

    const std::string host = "localhost";
    const int port = 8080;

    LOG_DEBUG("starting up");
    LOG_INFO("listening on {}:{}", host, port);
    LOG_WARNING("retry {} of {}", 2, 5);
    LOG_ERROR("could not connect to {}", host);

    // Enable source location in the log message
    fastlog::set_source_location_enabled(true);
    LOG_INFO("source location is now included");

    // Disable ANSI colors for terminals or log capture that don't support them.
    fastlog::set_color_enabled(false);
    LOG_INFO("plain output");

    fastlog::flush();
}
