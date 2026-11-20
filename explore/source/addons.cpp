#include <cctype>
#include <dlfcn.h>
#include <optional>

#include "explore/addons.hpp"
#include "explore/logger.hpp"
#include "explore/plugin-api.hpp"
#include "explore/simulation-api.hpp"

namespace Explore::Platforms {
	namespace fs = std::filesystem;
	using Plugins::Plugin;
	using Simulations::Simulation;

	bool BuildAddon(State& state, const char* addon, const fs::path& path) {
		if (not fs::is_directory(path)) {
			Log(state, WARNING, std::format("Path {} is not a directory.", path));
			return false;
		}

		const auto cmake_path = path / "CMakeLists.txt";
		if (not fs::exists(cmake_path)) {
			Log(state, WARNING, std::format("No 'CMakeLists.txt' found in {}.", path));
			return false;
		}

		const auto addon_source = path / std::format("{}.cpp", addon);
		if (not fs::exists(addon_source)) {
			Log(state, WARNING, std::format("No {} found in {}.", addon_source, path));
			return false;
		}

		const auto build_path = path / "build";
		const auto command = std::format("cmake -S {} -B {} && cmake --build {}",
			path, build_path, build_path);
		auto status = std::system(command.c_str());

		if (status != 0) {
			Log(state, ERROR, std::format("Building {} '{}' failed with status code: {}.",
				addon, path.filename(), status));
			return false;
		}

		return true;
	}

	void* LoadAddon(State& state, const char* addon, const fs::path& path) {
		if (not fs::is_directory(path)) {
			Log(state, WARNING, std::format("Path {} is not a directory.", path));
			return nullptr;
		}

		const auto addon_path = path / std::format("build/lib{}.so", addon);

		std::string capitalized_addon = addon;
		capitalized_addon[0] = std::toupper(addon[0]);
		if (not fs::exists(addon_path)) {
			Log(state, ERROR, std::format("{} at {} doesn't exist.",
				capitalized_addon, addon_path));
			return nullptr;
		}

		dlerror(); // Discards all errors
		void* handle = dlopen(addon_path.c_str(), RTLD_NOW | RTLD_LOCAL);

		if (handle == nullptr) {
			Log(state, ERROR, std::format("Failed dlopen - {}.", dlerror()));
			return nullptr;
		}

		return handle;
	}

	std::vector<Plugin> BuildAndLoadPlugins(State& state) {
		std::vector<Plugin> retval = {};
		for (auto const& plugin_dir: fs::directory_iterator("plugins/")) {
			if (not fs::is_directory(plugin_dir.path())) {
				continue;
			}

			if (not BuildAddon(state, "plugin", plugin_dir.path())) {
				continue;
			}

			auto handle = LoadAddon(state, "plugin", plugin_dir.path());
			if (handle == nullptr) {
				continue;
			}

			const char* symbol = "ExplorePlugin_Init";
			auto PluginInit = FindSymbol<Plugins::Init_t>(state, handle, symbol);
			if (PluginInit == nullptr) {
				continue;
			}

			Plugin plugin = {};
			plugin.handle = handle;

			if (not PluginInit(*state.api, plugin)) {
				continue;
			}

			retval.push_back(plugin);
		}
		return retval;
	}

	std::vector<fs::path> DetectSimulations() {
		std::vector<fs::path> retval = {};
		for (auto simulation: fs::directory_iterator("./simulations/")) {
			if (not fs::is_directory(simulation)) {
				continue;
			}

			const auto simulation_source = simulation.path() / "simulation.cpp";
			if (not fs::exists(simulation_source)) {
				continue;
			}

			const auto cmake_path = simulation.path() / "CMakeLists.txt";
			if (not fs::exists(cmake_path)) {
				continue;
			}

			retval.push_back(simulation.path());
		}
		return retval;
	}

	std::optional<Simulation> BuildAndLoadSimulation(State& state, const fs::path& path) {
		if (not BuildAddon(state, "simulation", path)) {
			return std::nullopt;
		}

		void* handle = LoadAddon(state, "simulation", path);
		if (handle == nullptr) {
			return std::nullopt;
		}

		const char* symbol = "ExploreSimulation_Init";
		auto SimulationInit = FindSymbol<Simulations::Init_t>(state, handle, symbol);
		if (SimulationInit == nullptr) {
			return std::nullopt;
		}

		Simulation simulation = {};
		simulation.handle = handle;

		if (not SimulationInit(*state.api, simulation)) {
			return std::nullopt;
		}

		return simulation;
	}

	void ClosePlugin(State& state, Plugins::Plugin& plugin) {
		if (plugin.Cleanup) {
			plugin.Cleanup(*state.api);
		}

		dlerror();
		dlclose(plugin.handle);
		auto error = dlerror();

		if (error != nullptr) {
			Explore::Log(state, Explore::ERROR,
				std::format("Failed to close plugin: {}", error));
		}
	}

	void ClosePlugins(State& state) {
		for (auto& plugin: state.plugins) {
			ClosePlugin(state, plugin);
		}
	}

	void CloseSimulation(State& state, Simulations::Simulation& simulation) {
		if (simulation.Cleanup) {
			simulation.Cleanup(*state.api);
		}

		dlerror();
		dlclose(simulation.handle);
		auto error = dlerror();

		if (error != nullptr) {
			Explore::Log(state, Explore::ERROR,
				std::format("Failed to close simulation: {}", error));
		}
	}

	void CloseSimulations(State& state) {
		for (auto& simulation: state.loaded_simulations) {
			CloseSimulation(state, simulation);
		}
	}

}

