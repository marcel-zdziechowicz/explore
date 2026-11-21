#include <boost/graph/exception.hpp>
#include <cctype>
#include <dlfcn.h>
#include <iterator>
#include <optional>
#include <variant>

#include <boost/graph/directed_graph.hpp>
#include <boost/graph/topological_sort.hpp>

#include "explore/addons.hpp"
#include "explore/logger.hpp"
#include "explore/plugin.hpp"
#include "explore/plugin-api.hpp"
#include "explore/simulation-api.hpp"

namespace Explore::Platforms {
	namespace fs = std::filesystem;
	using Plugins::Plugin;
	using Simulations::Simulation;

	std::vector<fs::path> DetectAddons(const char* addon) {
		std::vector<fs::path> retval = {};
	
		const auto addons = fs::path(addon);
		for (auto addon_directory: fs::directory_iterator(addons)) {
			if (not fs::is_directory(addon_directory)) {
				continue;
			}

			const auto addon_path = addon_directory.path();
			const auto addon_source = addon_path / std::format("{}.cpp", addon);
			if (not fs::exists(addon_source)) {
				continue;
			}

			const auto cmake_path = addon_path / "CMakeLists.txt";
			if (not fs::exists(cmake_path)) {
				continue;
			}

			retval.push_back(addon_path);
		}
		return retval;
	}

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

	std::optional<std::variant<Plugin, Simulation>> BuildAndLoadAddon(State& state, const char* addon, fs::path& addon_path) {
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

	void InitializePlugins(State& state) {
		const char* init_symbol = "ExplorePlugin_Init";
		const char* deps_symbol = "ExplorePlugin_Dependencies";

		std::unordered_map<std::string, Plugin*> plugin_ptrs = {};

		using Graph = boost::directed_graph<Plugin*>;
		using Vertex = Graph::vertex_descriptor;

		Graph graph = {};
		std::unordered_map<std::string, Vertex> vertices = {};

		// NOTE: Removing a plugin after it fails needs needs a check of the graph,
		// because if other plugins depend on it they need to be unloaded first?

		// TODO: Make it a normal iterator based for loop (can't erase in range-based)
		for (auto& plugin: state.plugins) {
			auto PluginInit = FindSymbol<Plugins::Init_t>(state, plugin.handle, init_symbol);
			if (PluginInit == nullptr) {
				// TODO: Log, ClosePlugin, Erase
				continue;
			}

			plugin.Init = PluginInit;

			auto PluginDependencies = FindSymbol<Plugins::Dependencies_t>(state, plugin.handle, deps_symbol);
			if (PluginDependencies == nullptr) {
				// No dependencies - continue
				continue;
			} else {
				// TODO:: try/catch
				PluginDependencies(plugin.name, plugin.dependencies);
			}

			if (plugin.name.empty() and not plugin.dependencies.empty()) {
				// ERROR - plugin specifies dependencies and not its name
				// TODO: Log, Close, Erase
				continue;
			}

			if (plugin.name.empty()) {
				// NOTE:This is normal, plugin doesn't have dependencies.
				// It needs to be added to graph, but doesn't need to be
				// tracked by vertices hash map, because it won't have any
				// edges
				graph.add_vertex(&plugin);
				continue;
			}

			std::string plugin_name(plugin.name);
			vertices[plugin_name] = graph.add_vertex(&plugin);
		}

		// TODO: Plugins need ExplorePlugin_Name(std::string_view& name),
		// because every plugin needs to be tracked in the vertices hash map.
		// Explanation: If a plugin that doesn't have dependencies it doesn't give share its
		// name before initialization, therefore a plugin that needs this plugin
		// without dependecies as a dependecy won't be available in the vertices
		// map when the graph edges are created.

		for (auto& plugin: state.plugins) {
			for (const auto& dependency: plugin.dependencies) {
				auto name = std::string(dependency);
				if (not vertices.contains(name)) {
					// ERROR - Plugin missing dependency
					// TODO: Log, Close, Erase,
				}
				graph.add_edge(vertices[name], vertices[plugin_name]);
			}
		}


		std::vector<Graph::vertex_descriptor> order = {};
		
		try {
			boost::topological_sort(graph, std::back_inserter(order));
		} catch (boost::not_a_dag&) {
			// Handle cycle
		}

		// TODO: Sort state.plugins based on order vector

		for (auto& plugin: state.plugins) {
			CallPlugin(state, plugin, plugin.Init, plugin);
		}

		PopulateExtensionPointVector<&State::start_frame_funcs, &Plugin::StartFrame>(state);
		PopulateExtensionPointVector<&State::end_frame_funcs, &Plugin::EndFrame>(state);
		PopulateExtensionPointVector<&State::before_step_funcs, &Plugin::BeforeStep>(state);
		PopulateExtensionPointVector<&State::after_step_funcs, &Plugin::AfterStep>(state);

		SortExtensionPoint<&State::start_frame_funcs, &Plugin::StartFrame>(state);
		SortExtensionPoint<&State::end_frame_funcs, &Plugin::EndFrame>(state);
		SortExtensionPoint<&State::before_step_funcs, &Plugin::BeforeStep>(state);
		SortExtensionPoint<&State::after_step_funcs, &Plugin::AfterStep>(state);
	}

	std::optional<Simulation> BuildAndLoadSimulation(State& state, const fs::path& path) {
		// TODO: Use BuildAndLoadAddon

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

