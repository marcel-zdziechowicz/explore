#ifndef LOGGER_HPP_
#define LOGGER_HPP_

#include <source_location>
#include <filesystem>
#include <fstream>

namespace Explore {

	enum LogLevel { UNKNOWN, DEBUG, INFO, WARNING, ERROR };

	struct State;

	struct LogInfo {
		std::filesystem::path path = "log.json";
		std::ofstream file_stream;
	};

	std::string_view LogLevelToString(LogLevel log_level);
	std::string_view LogLevelToColoredString(LogLevel log_level);
	LogLevel StringToLogLevel(const std::string_view& log_level);

	void Log(
		State& state,
		LogLevel log_level,
		const std::string& message,
		std::source_location location = std::source_location::current()
	);
}

#endif // !LOGGER_HPP_
