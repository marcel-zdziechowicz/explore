#include <boost/graph/named_function_params.hpp>
#include <tuple>

#include <boost/graph/reverse_graph.hpp>

#include "explore/explore.hpp"

namespace Explore {
	void InitializePlugins(
		State& state, DependencyGraph& graph,
		OrderedPlugins& order, PluginsMap& plugins
	) {
		PluginNames already_called = {};
		for (auto it = order.begin(); it != order.end();) {
			auto& plugin = plugins[*it];
			already_called.insert(plugin.name);
			auto succeeded = plugin.Init(*state.api, plugin);
			if (succeeded) {
				++it;
				continue;
			}

			auto vertex = [&]() -> Vertex {
				auto [it, end] = boost::vertices(graph);
				for (; it != end; it++) {
					if (graph[*it] == plugin.name) {
						return *it;
					}
				}
				return {};
			}();

			auto unload = FindDependentPlugins(state, graph, vertex);
			UnloadPlugins(state, graph, plugins, order, unload);

			if (order.empty()) {
				break;
			}

			for (auto new_it = order.begin(); new_it != order.end(); ++new_it) {
				if (already_called.find(*new_it) != already_called.end()) {
					it = new_it;
					++it;
				} else {
					it = order.begin();
				}
			}
		}
	}
}
