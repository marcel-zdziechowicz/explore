#include "explore/addons.hpp"

namespace Explore {
	namespace fs = std::filesystem;
	using Plugins::Plugin;
	using Simulations::Simulation;

	std::optional<std::variant<Plugin, Simulation>> BuildAndLoadAddon
		(State& state, const char* addon, const fs::path& addon_path) {
		// NOTE: BuildAddon and LoadAddon already log wrong addon value

		if (not BuildAddon(state, addon, addon_path)) {
			// NOTE: It's logged in BuildAddon
			return std::nullopt;
		}

		auto handle = LoadAddon(state, addon, addon_path);
		if (handle == nullptr) {
			// NOTE: It's logged in LoadSimulation
			return std::nullopt;
		}

		if (addon == std::string_view("plugin")) {
			Plugin plugin = {};
			plugin.handle = handle;
			plugin.path = addon_path;
			return plugin;
		}
		else if (addon == std::string_view("simulation")) {
			Simulation simulation = {};
			simulation.handle = handle;
			simulation.path = addon_path;
			return simulation;
		}

		return std::nullopt;
	}
}
