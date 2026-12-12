#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <dlfcn.h>
#include <iterator>
#include <optional>
#include <unordered_set>
#include <variant>

#include <boost/graph/properties.hpp>
#include <boost/property_map/property_map.hpp>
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

	bool LoadSymbols(State& state, Plugin& plugin) {
		const char* init_symbol = "ExplorePlugin_Init";
		const char* name_symbol = "ExplorePlugin_Name";
		const char* deps_symbol = "ExplorePlugin_Dependencies";

		auto PluginInit = FindSymbol<Plugins::Init_t>
			(state, plugin.handle, init_symbol);
		if (PluginInit == nullptr) {
			// NOTE: It's logged in the FindSymbol
			ClosePlugin(state, plugin);
			return false;
		}

		plugin.Init = PluginInit;

		auto PluginName = FindSymbol<Plugins::Name_t>
			(state, plugin.handle, name_symbol);
		if (PluginName == nullptr) {
			// NOTE: It's logged in the FindSymbol
			ClosePlugin(state, plugin);
			return false;
		}

		plugin.Name = PluginName;

		try {
			plugin.Name(plugin.name);
		} catch (const std::exception& error) {
			Log(state, ERROR, std::format("Exception caught: {}", error.what()));
			ClosePlugin(state, plugin);
			return false;
		} catch (...) {
			Log(state, ERROR, std::format("Exception caught from {} in {}",
				name_symbol, plugin.path.filename()));
			ClosePlugin(state, plugin);
			return false;
		}

		if (plugin.name.empty()) {
			Log(state, ERROR, std::format("Plugin name cannot be empty: {}", plugin.path));
			ClosePlugin(state, plugin);
			return false;
		}

		auto PluginDependencies = FindSymbol<Plugins::Dependencies_t>
			(state, plugin.handle, deps_symbol);

		if (PluginDependencies == nullptr) {
			return true;
		}

		try {
			plugin.Dependencies = PluginDependencies;
			plugin.Dependencies(plugin.dependencies);
		} catch (const std::exception& error) {
			Log(state, ERROR, std::format("Exception caught: {}", error.what()));
			ClosePlugin(state, plugin);
			return false;
		} catch (...) {
			Log(state, ERROR, std::format("Exception caught from plugin {}", plugin.name));
			ClosePlugin(state, plugin);
			return false;
		}

		return true;
	}

	std::pair<State::DependencyGraph, State::DependencyMap>
	MakeDependencyGraph(std::vector<Plugin>& plugins) {
		State::DependencyGraph graph = {};
		State::DependencyMap map = {};

		for (auto& plugin: plugins) {
			auto name = std::string(plugin.name);

			if (map.contains(name)) {
				auto vertex = map[name];
				graph[vertex] = &plugin;
			} else {
				auto vertex = graph.add_vertex(&plugin);
				map[name] = vertex;
			}

			for (const auto& dependency_sv: plugin.dependencies) {
				auto dependency = std::string(dependency_sv);
				if (not map.contains(dependency)) {
					auto vertex = graph.add_vertex(nullptr);
					map[dependency] = vertex;
				}
			}
		}
		
		return { graph, map };
	}

	void ConnectDependencyGraph(State::DependencyGraph& graph, State::DependencyMap& map) {
		for (const auto& [plugin_name, plugin_vertex]: map) {
			auto plugin = graph[plugin_vertex];

			if (plugin == nullptr) {
				continue;
			}

			for (const auto& dependency: plugin->dependencies) {
				auto dependency_name = std::string(dependency);
				auto dependency_vertex = map[dependency_name];
				graph.add_edge(plugin_vertex, dependency_vertex);
			}
		}
	}

	std::unordered_set<Plugin*>
	FindPluginsWithMissingDependencies
	(State& state, State::ReverseDependencyGraph& reverse_graph) {
		std::unordered_set<Plugin*> visited = {};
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

			boost::depth_first_visit(
				reverse_graph, *it,
				Visitor(state, visited),
				color_map
			);
		}

		return visited;
	}

	void UnloadPlugins(
			State& state,
			State::DependencyGraph& graph,
			State::DependencyMap& map,
			std::unordered_set<Plugin*>& plugins
	) {
		for (auto plugin: plugins) {
			auto [begin, end] = boost::vertices(graph);
			for (auto it = begin; it != end; it++) {
				if (graph[*it] == plugin) {
					boost::clear_vertex(*it, graph);
					boost::remove_vertex(*it, graph);
					if (plugin != nullptr) {
						auto name = std::string(plugin->name);
						map.erase(name);
						ClosePlugin(state, *plugin);
					}
					break;
				}
			}
		}
		
		auto index_map = boost::get(boost::vertex_index, graph);
		unsigned int index = 0;
		for (auto [it, end] = boost::vertices(graph); it != end; it++) {
			boost::put(index_map, *it, index++);
		}
	}

	std::unordered_set<Plugin*> FindPluginsWithCycles(State& state, State::ReverseDependencyGraph& reverse_graph) {
		std::unordered_map<std::int32_t, std::vector<State::Vertex>> cycles = {};
		std::unordered_set<Plugin*> self_dependent_plugins = {};
		std::unordered_set<Plugin*> visited = {};
		auto num_vertices = boost::num_vertices(reverse_graph);
		std::vector<std::int32_t> components(num_vertices);

		boost::strong_components(reverse_graph,
			boost::make_iterator_property_map(
				components.begin(),
				boost::get(boost::vertex_index, reverse_graph)
			)
		);

		for (std::size_t i = 0; i < components.size(); i++) {
			auto vertex = boost::vertex(i, reverse_graph);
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
						auto plugin = reverse_graph[vertices[0]];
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
				auto plugin_name = reverse_graph[vertex]->name;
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

		for (auto plugin: self_dependent_plugins) {
			auto [begin, end] = boost::vertices(reverse_graph);
			for (auto it = begin; it != end; it++) {
				auto another_plugin = reverse_graph[*it];
				if (plugin == another_plugin) {
					boost::remove_edge(*it, *it, reverse_graph);
					break;
				}
			}
		}

		auto index_map = boost::get(boost::vertex_index, reverse_graph);
		unsigned int index = 0;
		for (auto [it, end] = boost::vertices(reverse_graph); it != end; it++) {
			boost::put(index_map, *it, index++);
		}

		return visited;
	}

	std::vector<Plugin> SortDependencyGraph(State& state, State::DependencyGraph& graph) {
		std::vector<State::Vertex> order = {};
		std::vector<Plugin> sorted_plugins = {};

		try {
			boost::topological_sort(graph, std::back_inserter(order));
		} catch (const boost::not_a_dag& error) {
			Log(state, ERROR, "Unexpected cycles found after cycle detection.");
			order.clear();
		}

		for (auto& vertex: order) {
			auto plugin = graph[vertex];
			sorted_plugins.push_back(*plugin);
		}

		return sorted_plugins;
	}


	// NOTE: This function is not yet finished
	// and is not yet analyzed for improvements
	// error handling, etc.
	void InitializePlugins(State& state, std::vector<Plugin>& plugins) {
		for (auto& plugin: plugins) {
			try {
				state.active_source = plugin.name;
				if (not plugin.Init(*state.api, plugin)) {
					Log(state, ERROR, std::format(
						"Failed to initialize plugin '{}'", plugin.name
					));

					visited.clear();

					std::vector<boost::default_color_type> colors(
						boost::num_vertices(reverse_graph)
					);

					auto color_map = boost::make_iterator_property_map(
						colors.begin(),
						boost::get(boost::vertex_index, reverse_graph)
					);

					State::Vertex vertex = {};
					auto [begin, end] = boost::vertices(state.dependency_graph);
					for (auto it = begin; it != end; it++) {
						// NOTE: I think &plugin might differ from the
						// address in the graph after plugins are copied
						// after sorting. If it's true the graph should be
						// recreated. And if that is true neither graph
						// nor the map is needed if it will be regenerated
						// every time something happens
						if (state.dependency_graph[*it] == &plugin) {
							vertex = *it;
							break;
						}
					}

					boost::depth_first_visit(
						reverse_graph,
						vertex,
						Visitor(state, visited),
						color_map
					);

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
				}

				// TODO:Sort plugins again
				// Recurse
				// break/return
			} catch (const std::exception& error) {
				Log(state, ERROR, std::format(
					"Exception caught from plugin '{}': {}",
					plugin.name, error.what())
				);
				// TODO: Close plugin
			} catch (...) {
				Log(state, ERROR, std::format(
					"Unknown exception caught from plugin '{}'", plugin.name
				));
				// TODO: Close plugin
			}
			state.active_source = state.source;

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
