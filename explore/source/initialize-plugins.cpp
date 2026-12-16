#include <cstdlib>
#include <tuple>

#include <boost/graph/reverse_graph.hpp>

#include "explore/explore.hpp"

namespace Explore {
	using namespace Explore;

	std::vector<Plugin> HandlePluginThatFailedInit(State& state, DependencyGraph& graph, DependencyMap& map, Plugin& plugin) {
		std::unordered_set<Plugin*> visited = {};
		std::string plugin_name(plugin.name);

		auto vertex = [&]() -> Vertex {
			for (auto [it, end] = boost::vertices(graph); it != end; it++) {
				if (graph[*it] == &plugin) {
					return *it;
				}
			}
			return {};
		}();

		if (vertex == Vertex{}) {
			// TODO: Figure out what to do
			Log(state, ERROR, "Kurwa, to się miało nie wydarzyć!");
			exit(EXIT_FAILURE);
		}

		// auto plugins_to_unload = FindDependentPlugins(state, graph, map[plugin_name]);
		auto plugins_to_unload = FindDependentPlugins(state, graph, vertex);
		visited.insert(plugins_to_unload.begin(), plugins_to_unload.end());

		// TODO: The plugins must be unloaded in the correct order
		UnloadPlugins(state, graph, map, visited);
		auto sorted_plugins = SortDependencyGraph(state, graph);
		std::tie(graph, map) = Explore::MakeDependencyGraph(sorted_plugins);
		return sorted_plugins;
	}
}

namespace Explore {
	void InitializePlugins(State& state, DependencyGraph& graph, DependencyMap& map, std::vector<Plugin>& plugins) {
		for (auto& plugin: plugins) {
			try {
				state.active_source = plugin.name;
				if (not plugin.Init(*state.api, plugin)) {
					state.active_source = state.source;
					Log(state, ERROR, std::format(
						"Failed to initialize plugin '{}'", plugin.name
					));

					plugins = HandlePluginThatFailedInit(state, graph, map, plugin);
					InitializePlugins(state, graph, map, plugins);
					return;
				}
			} catch (const std::exception& error) {
				state.active_source = state.source;
				Log(state, ERROR, std::format(
					"Exception caught from plugin '{}': {}",
					plugin.name, error.what())
				);

				plugins = HandlePluginThatFailedInit(state, graph, map, plugin);
				InitializePlugins(state, graph, map, plugins);
				return;
			} catch (...) {
				state.active_source = state.source;
				Log(state, ERROR, std::format(
					"Unknown exception caught from plugin '{}'", plugin.name
				));

				plugins = HandlePluginThatFailedInit(state, graph, map, plugin);
				InitializePlugins(state, graph, map, plugins);
				return;
			}
			state.active_source = state.source;
		}
	}
}
