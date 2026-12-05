#include <algorithm>
#include <CLI/CLI.hpp>
#include <toml++/toml.hpp>

#include "explore/state.hpp"
#include "explore/logger.hpp"

namespace Explore {
	std::expected<Config, int> GetConfig(State& state, int argc, char** argv) {

		std::vector<std::string> accepted_log_level = { "DEBUG", "INFO", "WARNING", "ERROR" };
		Config config = {};

		const std::filesystem::path config_path = "explore.toml";
		if (not std::filesystem::exists(config_path)) {
			std::ofstream{ config_path };
		}

		try {
			toml::table table = toml::parse_file(config_path.c_str());

			auto log_level = table["main"]["log_level"];
			if (log_level and not log_level.is_string()) {
				Log(state, ERROR, "Invalid type for 'log_level' in 'explore.toml'");
				return std::unexpected(78);
			}

			auto matching_level = std::ranges::find(
				accepted_log_level, log_level.value<std::string>());

			if (log_level and matching_level == accepted_log_level.end()) {
				Log(state, ERROR, "Invalid value for 'log_level' in 'explore.toml'");
				return std::unexpected(78);
			}

			config.log_level = log_level.value_or<std::string>("DEBUG");

		} catch (const toml::parse_error& error) {
			auto source = error.source();
			Log(state, ERROR, std::format(
					"{}:{}:{} - {}",
					*source.path,
					source.begin.line,
					source.begin.column,
					error.description()
			));

			return std::unexpected(78);
		}

		CLI::App app("Explore");
		try {
			app.add_option("-l,--log-level", config.log_level,
				"Minimum severity level for log messages")
				->check(CLI::IsMember(accepted_log_level));

			app.parse(argc, argv);
		} catch (const CLI::CallForHelp& error){
			std::puts(app.help().c_str());
			return std::unexpected(error.get_exit_code());
		} catch (const CLI::Error& error) {
			Log(state, ERROR, std::format("Error in CLI arguments: {}", error.what()));
			return std::unexpected(error.get_exit_code());
		}

		return config;
	}
}

