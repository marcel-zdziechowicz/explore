#include <cctype>
#include <dlfcn.h>
#include <fstream>
#include <iterator>
#include <optional>
#include <variant>
#include <print>

#include <boost/graph/exception.hpp>
#include <boost/graph/directed_graph.hpp>
#include <boost/graph/topological_sort.hpp>
#include <boost/graph/graphviz.hpp>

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
	
		const auto addons = fs::path(std::format("{}s/", addon));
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

		try {
			dlerror(); // Discards all errors
			void* handle = dlopen(addon_path.c_str(), RTLD_NOW | RTLD_LOCAL);
			if (handle == nullptr) {
				Log(state, ERROR, std::format("Failed dlopen - {}.", dlerror()));
				return nullptr;
			}

			return handle;
		} catch (const std::exception& error) {
			Log(state, ERROR, std::format("Exception caught: {}", error.what()));
			return nullptr;
		} catch (...) {
			Log(state, ERROR, std::format("Exception caught from {} at: {}", addon, path));
			return nullptr;
		}
	}

	// TODO: Template this
	std::optional<std::variant<Plugin, Simulation>> BuildAndLoadAddon
		(State& state, const char* addon, const fs::path& addon_path) {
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
		const char* name_symbol = "ExplorePlugin_Name";
		const char* deps_symbol = "ExplorePlugin_Dependencies";

		Log(state, DEBUG, "=========== STEP TWO =========");
		// NOTE: Step One.
		//
		// Function iterates through plugins loading
		// symbols and cleaning up the plugins that fail.
		// It doesn't yet initialize anything. Plugins are
		// in a dry state where almost no code should run.

		for (auto it = state.plugins.begin(); it != state.plugins.end(); it++) {
			auto& plugin = *it;		

			auto PluginInit = FindSymbol<Plugins::Init_t>
				(state, plugin.handle, init_symbol);
			if (PluginInit == nullptr) {
				// NOTE: It's logged in the FindSymbol
				ClosePlugin(state, plugin);
				it = state.plugins.erase(it) - 1;
				continue;
			}

			plugin.Init = PluginInit;

			auto PluginName = FindSymbol<Plugins::Name_t>
				(state, plugin.handle, name_symbol);
			if (PluginName == nullptr) {
				// NOTE: It's logged in the FindSymbol
				ClosePlugin(state, plugin);
				it = state.plugins.erase(it) - 1;
				continue;
			}

			plugin.Name = PluginName;

			try {
				plugin.Name(plugin.name);
			} catch (const std::exception& error) {
				Log(state, ERROR, std::format("Exception caught: {}", error.what()));
				ClosePlugin(state, plugin);
				it = state.plugins.erase(it) - 1;
				continue;
			} catch (...) {
				Log(state, ERROR, std::format("Exception caught from plugin at: {}", plugin.path));
				ClosePlugin(state, plugin);
				it = state.plugins.erase(it) - 1;
				continue;
			}

			if (plugin.name.empty()) {
				Log(state, ERROR, std::format("Plugin name cannot be empty: {}", plugin.path));
				ClosePlugin(state, plugin);
				it = state.plugins.erase(it) - 1;
				continue;
			}

			auto PluginDependencies = FindSymbol<Plugins::Dependencies_t>
				(state, plugin.handle, deps_symbol);
			if (PluginDependencies) {
				try {
					plugin.Dependencies = PluginDependencies;
					plugin.Dependencies(plugin.dependencies);
				} catch (const std::exception& error) {
					Log(state, ERROR, std::format("Exception caught: {}", error.what()));
					ClosePlugin(state, plugin);
					it = state.plugins.erase(it) - 1;
					continue;
				} catch (...) {
					Log(state, ERROR, std::format("Exception caught from plugin {}", plugin.name));
					ClosePlugin(state, plugin);
					it = state.plugins.erase(it) - 1;
					continue;
				}
			}
		}

		for (const auto& plugin: state.plugins) {
			std::print(
				"Plugin name: {}\n\t"
				"Init={}\n\t" "Name={}\n\t" "Dependencies={}\n\t"
				"handle={}\n\t" "path={}\n\t" "dependencies={}\n\n",
				plugin.name,
				(void*)plugin.Init, (void*)plugin.Name, (void*)plugin.Dependencies,
				plugin.handle, plugin.path, plugin.dependencies
			);
		}

		Log(state, DEBUG, "=========== STEP TWO =========");

		// NOTE: Step Two.
		//
		// Now that all symbols are loaded vertices are
		// added to the graph.

		for (auto& plugin: state.plugins) {
			auto name = std::string(plugin.name);
			auto vertex = state.dependency_graph.add_vertex(&plugin);
			state.dependency_map[name] = vertex;
		}

		std::println("Dependency map: {}", state.dependency_map);

		Log(state, DEBUG, "=========== STEP THREE =========");

		// NOTE: Step three.
		//
		// After vertices are added. The loop iterates
		// over the dependencies looking for missing
		// dependencies. If a plugin is found it get
		// terminated

		for (auto it = state.plugins.begin(); it != state.plugins.end(); it++) {
			auto& plugin = *it;
			for (const auto& dependency: plugin.dependencies) {
				auto name =  std::string(dependency);

				if (not state.dependency_map.contains(name)) {
					Log(state, ERROR, std::format("Plugin '{}' is missing dependency '{}'. Closing plugin and its dependants.", plugin.name, name));
					// NOTE: This is mad. But I'll figure it out eventually
					
					// NOTE: Finding all plugins that depend on the one that has a missing
					// dependency and then closing them.
					for (auto it2 = state.plugins.begin(); it2 != state.plugins.end(); it2++) {
						if (std::ranges::contains(it2->dependencies, plugin.name)) {
							Log(state, WARNING, std::format("Closing plugin '{}', because its dependency '{}' failed", it2->name, plugin.name));
							// TODO: Close dependant
						}
					}
					// TODO: Close plugin 
					
					break;
				}

			}
		}

		Log(state, DEBUG, "=========== STEP FOUR =========");

		// NOTE: Step Four.
		//
		// Now everything should be fine and the graph
		// can be connected, by adding edges.

		for (auto& plugin: state.plugins) {
			auto plugin_name = std::string(plugin.name);
			for (const auto& dependency: plugin.dependencies) {
				auto dependency_name = std::string(dependency);
				state.dependency_graph.add_edge(
					state.dependency_map[plugin_name],
					state.dependency_map[dependency_name]
				);
			}
		}

		struct VertexWriter
		{
				const boost::directed_graph<Plugins::Plugin*>& graph;

				void operator()(std::ostream& out, boost::directed_graph<Plugins::Plugin*>::vertex_descriptor vertex) const
				{
						out << "[label=\"" << graph[vertex]->name << "\"]";
				}
		};


		std::ofstream file("plugins.dot");
		boost::write_graphviz(file, state.dependency_graph, VertexWriter{state.dependency_graph});
		boost::write_graphviz(std::cout, state.dependency_graph, VertexWriter{state.dependency_graph});

		Log(state, DEBUG, "=========== STEP FIVE =========");
		
		// NOTE: Step Five.
		//
		// The graph is ready to use. It's sorting time.
		// This step is an attempt to topologically sort
		// plugins and detect cycles.

		std::vector<State::Vertex> order = {};

		try {
			boost::topological_sort(state.dependency_graph, std::back_inserter(order));
		} catch (const boost::not_a_dag&) {
			Log(state, ERROR, "Shit");
			// Handle cycle
		}

		Log(state, DEBUG, "=========== STEP SIX =========");

		// NOTE: Step Six.
		//
		// After sorting plugins are then put back
		// in the state.plugins vector in the correct
		// order.

		std::vector<Plugin> sorted_plugins = {};
		for (const auto& vertex: order) {
			sorted_plugins.push_back(*state.dependency_graph[vertex]);
		}

		for (const auto& plugin: sorted_plugins) {
			std::println("{}", plugin.name);
		}

		state.plugins = sorted_plugins;

		Log(state, DEBUG, "=========== STEP SEVEN =========");

		// NOTE: Step Seven.
		//
		// Now plugins can be initialized in the
		// correct order.

		for (auto& plugin: state.plugins) {
			CallPlugin(state, plugin, plugin.Init, plugin);
		}

		// TODO: Log INFO state.plugins.size() how many were initialized


		// NOTE: Step Eigth.
		//
		// Populating and sorting extension point vectors.

		PopulateExtensionPointVector<&State::start_frame_funcs, &Plugin::StartFrame>(state);
		PopulateExtensionPointVector<&State::end_frame_funcs, &Plugin::EndFrame>(state);
		PopulateExtensionPointVector<&State::before_step_funcs, &Plugin::BeforeStep>(state);
		PopulateExtensionPointVector<&State::after_step_funcs, &Plugin::AfterStep>(state);

		SortExtensionPoint<&State::start_frame_funcs, &Plugin::StartFrame>(state);
		SortExtensionPoint<&State::end_frame_funcs, &Plugin::EndFrame>(state);
		SortExtensionPoint<&State::before_step_funcs, &Plugin::BeforeStep>(state);
		SortExtensionPoint<&State::after_step_funcs, &Plugin::AfterStep>(state);
	}

	std::vector<Plugin> BuildAndLoadPlugins(State &state) {
		std::vector<Plugin> retval = {};
		for (const auto& path: state.plugin_paths) {
			auto load_result = BuildAndLoadAddon(state, "plugin", path);
			if (not load_result.has_value()) {
				continue;
			}

			auto plugin = load_result.value();
			if (std::holds_alternative<Plugin>(plugin)) {
				retval.push_back(std::get<Plugin>(plugin));
			}
		}
		return retval;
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

