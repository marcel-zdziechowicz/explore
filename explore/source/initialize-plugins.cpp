#include <boost/graph/reverse_graph.hpp>

#include "explore/explore.hpp"

namespace {
	using namespace Explore;

	std::vector<Plugin> HandlePluginThatFailedInit(State& state, DependencyGraph& graph, DependencyMap& map, Plugin& plugin) {
		std::unordered_set<Plugin*> visited = {};
		std::string plugin_name(plugin.name);
		auto plugins_to_unload = FindDependentPlugins(state, graph, map[plugin_name]);
		visited.insert(plugins_to_unload.begin(), plugins_to_unload.end());

		// TODO: Graph and map must be recreated after sorting (I think)

		// NOTE: I think &plugin might differ from the address in the graph after plugins are copied
		// after sorting. If it's true the graph should be recreated. And if that is true neither graph
		// nor the map is needed if it will be regenerated every time something happens

		// TODO: The plugins must be unloaded in the correct order
		UnloadPlugins(state, graph, map, visited);
		auto sorted_plugins = SortDependencyGraph(state, graph);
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

					auto sorted_plugins = HandlePluginThatFailedInit(state, graph, map, plugin);
					InitializePlugins(state, graph, map, sorted_plugins);
					return;
				}
			} catch (const std::exception& error) {
				state.active_source = state.source;
				Log(state, ERROR, std::format(
					"Exception caught from plugin '{}': {}",
					plugin.name, error.what())
				);

				auto sorted_plugins = HandlePluginThatFailedInit(state, graph, map, plugin);
				InitializePlugins(state, graph, map, sorted_plugins);
				return;
			} catch (...) {
				state.active_source = state.source;
				Log(state, ERROR, std::format(
					"Unknown exception caught from plugin '{}'", plugin.name
				));

				auto sorted_plugins = HandlePluginThatFailedInit(state, graph, map, plugin);
				InitializePlugins(state, graph, map, sorted_plugins);
				return;
			}
			state.active_source = state.source;
		}
	}
}
