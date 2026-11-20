#include <print>

#include "explore/logger.hpp"
#include "explore/state.hpp"

namespace Explore {
	std::string_view LogLevelToString(LogLevel log_level) {
		switch (log_level) {
			case DEBUG:		return "DEBUG";
			case INFO:		return "INFO";
			case WARNING: return "WARNING";
			case ERROR:		return "ERROR";
			default:			return "UNKNOWN";
		}
	}

	std::string_view LogLevelToColoredString(LogLevel log_level) {
		switch (log_level) {
			case DEBUG:   return "\x1b[90m[DEBUG]\x1b[0m";
			case INFO:    return "\x1b[32m[INFO]\x1b[0m";
			case WARNING: return "\x1b[33m[WARNING]\x1b[0m";
			case ERROR:   return "\x1b[31m[ERROR]\x1b[0m";
			default:      return "\x1b[35m[UNKNOWN]\x1b[0m";
		}
	}

	LogLevel StringToLogLevel(const std::string_view& log_level) {
		if (log_level == "DEBUG") {
			return DEBUG;
		} else if (log_level == "INFO") {
			return INFO;
		} else if (log_level == "WARNING") {
			return WARNING;
		} else if (log_level == "ERROR") {
			return ERROR;
		} else {
			return UNKNOWN;
		}
	}

	void Log(
		State& state,
		LogLevel log_level,
		const std::string& message,
		std::source_location location
	) {

		using namespace std::chrono;
		auto timestamp = duration_cast<milliseconds>(
				system_clock::now().time_since_epoch()
		).count();

		auto verbosity_level = StringToLogLevel(state.config.log_level);
		if (verbosity_level > ERROR) {
			verbosity_level = ERROR;
		}

		auto json_formatter = [](const std::string_view& key, const auto& value) {
			return std::format("\"{}\": \"{}\"", key, value);
		};

		auto json_number_formatter = [](const std::string_view& key, const auto& value) {
			return std::format("\"{}\": {}", key, value);
		};

		const auto file_log = std::format(
			"{{ {}, {}, {}, {}, {}, {}, {}, {} }}\n",
			json_formatter("source", state.active_source),
			json_formatter("level", LogLevelToString(log_level)),
			json_number_formatter("timestamp", timestamp),
			json_formatter("message", message),
			json_formatter("file", location.file_name()),
			json_number_formatter("line", location.line()),
			json_number_formatter("column", location.column()),
			json_formatter("function", location.function_name())
		);

		const auto terminal_log = std::format(
			"\x1b[36m[{}]\x1b[0m{} - {}",
			state.active_source,
			LogLevelToColoredString(log_level),
			message
		);

		auto file_open = state.log_info.file_stream.is_open();
		if (not file_open) {
			std::println(stderr,
				"\x1b[36m[Explore]\x1b[0m\x1b[31m[ERROR]\x1b[0m - Log file is not open."
			);
		}

		if (log_level >= verbosity_level and file_open) {
			state.log_info.file_stream << file_log;
		}

		auto is_stdout = (log_level <= INFO);
		auto stream = is_stdout ? stdout : stderr;
		if (log_level >= verbosity_level) {
			std::println(stream, "{}", terminal_log);
		}
	}
}
