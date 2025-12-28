#ifndef LOGGER_HPP
#define LOGGER_HPP

#include <boost/log/core.hpp>
#include <boost/log/expressions.hpp>
#include <boost/log/sinks/text_file_backend.hpp>
#include <boost/log/sources/severity_logger.hpp>
#include <boost/log/trivial.hpp>
#include <boost/log/utility/setup/common_attributes.hpp>
#include <boost/log/utility/setup/console.hpp>
#include <boost/log/utility/setup/file.hpp>

namespace logging = boost::log;
namespace keywords = boost::log::keywords;

namespace miniflux {

class Logger {
public:
    /**
     * @brief Initialize the logging system
     * @param level Minimum severity level (trace, debug, info, warning, error, fatal)
     * @param log_to_file Whether to also log to a file
     * @param filename Log file name (default: miniflux.log)
     */
    static void init(logging::trivial::severity_level level = logging::trivial::info,
                     bool log_to_file = false, const std::string& filename = "miniflux.log") {
        // Add common attributes (timestamp, thread id, etc.)
        logging::add_common_attributes();

        // Console sink with formatting
        auto console_sink = logging::add_console_log(
            std::cout, keywords::format = "[%TimeStamp%] [%Severity%] %Message%");

        // Set minimum severity level
        logging::core::get()->set_filter(logging::trivial::severity >= level);

        // Optional file sink
        if (log_to_file) {
            logging::add_file_log(keywords::file_name = filename,
                                  keywords::format = "[%TimeStamp%] [%Severity%] %Message%",
                                  keywords::auto_flush = true);
        }
    }

    /**
     * @brief Set the logging level at runtime
     * @param level New minimum severity level
     */
    static void setLevel(logging::trivial::severity_level level) {
        logging::core::get()->set_filter(logging::trivial::severity >= level);
    }

    /**
     * @brief Disable all logging
     */
    static void disable() {
        logging::core::get()->set_logging_enabled(false);
    }

    /**
     * @brief Enable logging
     */
    static void enable() {
        logging::core::get()->set_logging_enabled(true);
    }
};

} // namespace miniflux

// Convenience macros for logging
#define LOG_TRACE BOOST_LOG_TRIVIAL(trace)
#define LOG_DEBUG BOOST_LOG_TRIVIAL(debug)
#define LOG_INFO BOOST_LOG_TRIVIAL(info)
#define LOG_WARNING BOOST_LOG_TRIVIAL(warning)
#define LOG_ERROR BOOST_LOG_TRIVIAL(error)
#define LOG_FATAL BOOST_LOG_TRIVIAL(fatal)

#endif // LOGGER_HPP
