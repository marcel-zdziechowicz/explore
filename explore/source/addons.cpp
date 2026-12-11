#include <boost/graph/properties.hpp>
#include <boost/property_map/property_map.hpp>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <dlfcn.h>
#include <iterator>
#include <optional>
#include <variant>

#include <boost/graph/strong_components.hpp>
#include <boost/graph/depth_first_search.hpp>
#include <boost/graph/reverse_graph.hpp>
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

		// TODO: Handle addon different than "simulation" or "plugin"
		// TODO: Handle when path doesn't exist
		// TODO: Handle when path is not a directory
		// TODO: Handle insufficient permissions

		for (auto addon_directory: fs::directory_iterator(addons)) {
			if (not fs::is_directory(addon_directory)) {
				continue;
			}

			const auto addon_path = addon_directory.path();
			const auto addon_source = addon_path / std::format("{}.cpp", addon);
			if (not fs::exists(addon_source)) {
				// TODO: Log INFO
				continue;
			}

			const auto cmake_path = addon_path / "CMakeLists.txt";
			if (not fs::exists(cmake_path)) {
				// TODO: Log INFO
				continue;
			}

			retval.push_back(addon_path);
		}
		return retval;
	}

	bool BuildAddon(State& state, const char* addon, const fs::path& path) {
		// TODO: Handle addon different than "simulation" or "plugin"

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
		const auto command = std::format(
			"cmake -S {} -B {} >/dev/null 2>&1 "
			"&& cmake --build {} >/dev/null 2>&1",
			path, build_path, build_path);
		auto status = std::system(command.c_str());

		if (status != 0) {
			Log(state, ERROR, "To print cmake errors change the cmake command first in BuildAddon");
			Log(state, ERROR, std::format("Building {} '{}' failed with status code: {}.",
				addon, path.filename(), status));
			return false;
		}

		return true;
	}

	void* LoadAddon(State& state, const char* addon, const fs::path& path) {
		// TODO: Handle addon different than "simulation" or "plugin"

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

	struct VertexWriter {
    const boost::directed_graph<Plugins::Plugin*>& graph;

		using explore_graph = boost::directed_graph<Plugin*>;
		using explore_vertex_t = explore_graph::vertex_descriptor;

    void operator()(std::ostream& out, explore_vertex_t vertex) const {
			if (graph[vertex] != nullptr) {
				out << "[label=\"" << graph[vertex]->name << "\"]";
			}
    }
	};

	// NOTE: This function is not yet finished
	// and is not yet analyzed for improvements
	// error handling, etc.
	void InitializePlugins(State& state) {
		const char* init_symbol = "ExplorePlugin_Init";
		const char* name_symbol = "ExplorePlugin_Name";
		const char* deps_symbol = "ExplorePlugin_Dependencies";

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
				Log(state, ERROR, std::format("Exception caught from {} in {}",
					name_symbol, plugin.path.filename()));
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

		for (auto& plugin: state.plugins) {
			auto name = std::string(plugin.name);

			if (state.dependency_map.contains(name)) {
				auto vertex = state.dependency_map[name];
				state.dependency_graph[vertex] = &plugin;
			} else {
				auto vertex = state.dependency_graph.add_vertex(&plugin);
				state.dependency_map[name] = vertex;
			}

			for (const auto& dependency_sv: plugin.dependencies) {
				auto dependency = std::string(dependency_sv);
				if (not state.dependency_map.contains(dependency)) {
					auto vertex = state.dependency_graph.add_vertex(nullptr);
					state.dependency_map[dependency] = vertex;
				}
			}
		}

		for (const auto& [plugin_name, plugin_vertex]: state.dependency_map) {
			auto plugin = state.dependency_graph[plugin_vertex];

			if (plugin == nullptr) {
				continue;
			}

			for (const auto& dependency: plugin->dependencies) {
				auto dependency_name = std::string(dependency);
				auto dependency_vertex = state.dependency_map[dependency_name];
				state.dependency_graph.add_edge(plugin_vertex, dependency_vertex);
			}
		}

		{
			std::ofstream file("original_plugins.dot");
			boost::write_graphviz(file, state.dependency_graph,
				VertexWriter{state.dependency_graph});
		}

		auto reverse_graph = boost::make_reverse_graph(state.dependency_graph);

		std::unordered_set<Plugin*> visited = {};

		struct Visitor: boost::default_dfs_visitor {
			// TODO: Add plugin name that failed
			std::unordered_set<Plugin*>& mVisited;
			State& mState;

			Visitor(State& state, std::unordered_set<Plugin*>& visited)
				: mVisited(visited), mState(state) {}

			void discover_vertex(State::Vertex vertex, const boost::reverse_graph<boost::directed_graph<Plugin*>>& graph) const {
				// TODO: Log that this plugin will be closed and tell who's fault is this
				// NOTE: In the reverse graph out_edges point dependants
				// And in_edges point dependencies. And vertex is called when
				// one of the dependencies fails.

				Log(mState, ERROR, std::format(
					"Plugin '{}' will be closed, because '{}' failed",
					"current-plugin", "last-plugin"
				));
				auto plugin = graph[vertex];

				mVisited.insert(plugin);
			}
		};

		{
			auto [begin, end] = boost::vertices(reverse_graph);
			for (auto it = begin; it != end; it++) {
				if (reverse_graph[*it] != nullptr) {
					continue;
				}

				std::vector<boost::default_color_type> colors(
					boost::num_vertices(reverse_graph)
				);

				auto color_map = boost::make_iterator_property_map(
					colors.begin(),
					boost::get(boost::vertex_index, reverse_graph)
				);

				boost::depth_first_visit(reverse_graph, *it, Visitor(state, visited), color_map);
			}
		}

		for (auto plugin: visited) {
			auto [begin, end] = boost::vertices(state.dependency_graph);
			for (auto it = begin; it != end; it++) {
				if (state.dependency_graph[*it] == plugin) {
					boost::clear_vertex(*it, state.dependency_graph);
					boost::remove_vertex(*it, state.dependency_graph);

					if (plugin != nullptr) {
						auto name = std::string(plugin->name);
						state.dependency_map.erase(name);
						ClosePlugin(state, *plugin);
					}

					break;
				}
			}
		}

		{
			std::ofstream file("no_missing_plugins.dot");
			boost::write_graphviz(file, state.dependency_graph,
				VertexWriter{state.dependency_graph});
		}

		auto index_map = boost::get(boost::vertex_index, state.dependency_graph);
		unsigned int index = 0;
		for (auto [it, end] = boost::vertices(state.dependency_graph); it != end; ++it) {
			boost::put(index_map, *it, index++);
		}

		std::vector<std::int32_t> components(boost::num_vertices(state.dependency_graph));
		boost::strong_components(state.dependency_graph,
			boost::make_iterator_property_map(
				components.begin(),
				boost::get(boost::vertex_index, state.dependency_graph)
			)
		);

		visited.clear();
		std::unordered_map<std::int32_t, std::vector<State::Vertex>> cycles = {};
		std::unordered_set<Plugin*> self_dependent_plugins = {};
		for (std::size_t i = 0; i < components.size(); i++) {
			auto vertex = boost::vertex(i, state.dependency_graph);
			cycles[components[i]].push_back(vertex);
		}

		for (const auto& [_, vertices]: cycles) {
			if (vertices.empty()) {
				continue;
			}

			if (vertices.size() == 1) {
				auto [begin, end] = boost::in_edges(vertices[0], reverse_graph);
				for (auto it = begin; it != end; it++) {
					auto source_vertex = boost::source(*it, reverse_graph);
					if (vertices[0] == source_vertex) {
						self_dependent_plugins.insert(reverse_graph[vertices[0]]);
						auto plugin = state.dependency_graph[vertices[0]];
						Log(state, WARNING, std::format(
							"Plugin '{}' declares itself as its dependency",
							plugin->name
						));
					}
				}
				continue;
			}

			std::string message = "Cycle detected. Plugins involved:\n";
			for (auto vertex: vertices) {
				auto plugin_name = state.dependency_graph[vertex]->name;
				message += std::format("\t==> {}\n", plugin_name);
			}
			message.pop_back();
			Log(state, ERROR, message);

			for (auto vertex: vertices) {
				std::vector<boost::default_color_type> colors(
					boost::num_vertices(reverse_graph)
				);

				auto color_map = boost::make_iterator_property_map(
					colors.begin(),
					boost::get(boost::vertex_index, reverse_graph)
				);

				boost::depth_first_visit(
					reverse_graph,
					vertex,
					Visitor(state, visited),
					color_map
				);
			}
		}

		for (auto plugin: visited) {
			auto [begin, end] = boost::vertices(state.dependency_graph);
			for (auto it = begin; it != end; it++) {
				if (state.dependency_graph[*it] == plugin) {
					boost::clear_vertex(*it, state.dependency_graph);
					boost::remove_vertex(*it, state.dependency_graph);

					if (plugin != nullptr) {
						auto name = std::string(plugin->name);
						state.dependency_map.erase(name);
						ClosePlugin(state, *plugin);
					}

					break;
				}
			}
		}

		for (auto plugin: self_dependent_plugins) {
			auto [begin, end] = boost::vertices(state.dependency_graph);
			for (auto it = begin; it != end; it++) {
				auto another_plugin = state.dependency_graph[*it];
				if (plugin == another_plugin) {
					boost::remove_edge(*it, *it, state.dependency_graph);
					break;
				}
			}
		}

		{
			auto index_map = boost::get(boost::vertex_index, state.dependency_graph);
			unsigned int index = 0;
			for (auto [it, end] = boost::vertices(state.dependency_graph); it != end; ++it) {
				boost::put(index_map, *it, index++);
			}
		}

		{
			std::ofstream file("no_cycles.dot");
			boost::write_graphviz(file, state.dependency_graph,
				VertexWriter{state.dependency_graph});
		}

		std::vector<State::Vertex> order;

		try {
			boost::topological_sort(state.dependency_graph, std::back_inserter(order));
		} catch (const boost::not_a_dag& error) {
			Log(state, ERROR, "Unexpected cycles found after cycle detection.");
			exit(EXIT_FAILURE);
		}

		std::vector<Plugin> sorted_plugins = {};
		for (auto& vertex: order) {
			auto plugin = state.dependency_graph[vertex];
			sorted_plugins.push_back(*plugin);
		}

		state.plugins = sorted_plugins;

		for (auto& plugin: state.plugins) {
			CallPlugin(state, plugin, plugin.Init, plugin);
		}

		Log(state, INFO, std::format("Initialized {} plugins.", state.plugins.size()));

		PopulateExtensionPointVector<&State::start_frame_funcs, &Plugin::StartFrame>(state);
		PopulateExtensionPointVector<&State::end_frame_funcs, &Plugin::EndFrame>(state);
		PopulateExtensionPointVector<&State::before_step_funcs, &Plugin::BeforeStep>(state);
		PopulateExtensionPointVector<&State::after_step_funcs, &Plugin::AfterStep>(state);

		SortExtensionPoint<&State::start_frame_funcs, &Plugin::StartFrame>(state);
		SortExtensionPoint<&State::end_frame_funcs, &Plugin::EndFrame>(state);
		SortExtensionPoint<&State::before_step_funcs, &Plugin::BeforeStep>(state);
		SortExtensionPoint<&State::after_step_funcs, &Plugin::AfterStep>(state);
	}

	// NOTE: This function is not yet analyzed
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

	// NOTE: This function is not yet analyzed
	std::optional<Simulation> BuildAndLoadSimulation(State& state, const fs::path& path) {
		auto load_result = BuildAndLoadAddon(state, "simulation", path);
		if (not load_result.has_value()) {
			return std::nullopt;
		}

		auto simulation_variant = load_result.value();
		if (not std::holds_alternative<Simulation>(simulation_variant)) {
			return std::nullopt;
		}

		auto simulation = std::get<Simulation>(simulation_variant);

		const char* symbol = "ExploreSimulation_Init";
		auto SimulationInit = FindSymbol<Simulations::Init_t>
			(state, simulation.handle, symbol);

		if (SimulationInit == nullptr) {
			CloseSimulation(state, simulation);
			return std::nullopt;
		}

		if (not SimulationInit(*state.api, simulation)) {
			CloseSimulation(state, simulation);
			return std::nullopt;
		}

		return simulation;
	}

	// NOTE: This function is not yet analyzed and
	// should not be until InitializePlugins is not
	// implemented fully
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

	// NOTE: Not analyzed
	void ClosePlugins(State& state) {
		for (auto& plugin: state.plugins) {
			ClosePlugin(state, plugin);
		}
	}

	// NOTE: Not analyzed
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

	// NOTE: Not analyzed
	void CloseSimulations(State& state) {
		for (auto& simulation: state.loaded_simulations) {
			CloseSimulation(state, simulation);
		}
	}

}

