#include "explore/explore.hpp"

namespace Explore {
	void UnloadPlugins(State& state, DependencyGraph& graph, DependencyMap& map, std::unordered_set<Plugin*>& plugins) {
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
		FixDependencyGraphIndices(graph);
	}
}
