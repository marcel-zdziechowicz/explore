#include "explore/explore.hpp"

namespace Explore {
	std::pair<DependencyGraph, DependencyMap>
	MakeDependencyGraph(State& state, std::unordered_map<std::string_view, Plugin>& plugins) {
		DependencyGraph graph = {};
		DependencyMap map = {};

		for (auto& [name, plugin]: plugins) {
			if (map.contains(name)) {
				auto vertex = map[name];
				graph[vertex] = name;
			} else {
				auto vertex = graph.add_vertex(name);
				map[name] = vertex;
			}
			
			for (auto it = plugin.dependencies.begin(); it != plugin.dependencies.end();) {
				auto& dependency = *it;
				if (dependency == name) {
					Log(state, WARNING, std::format(
						"Plugin '{}' declares itself as its dependency", name
					));
					it = plugin.dependencies.erase(it);
					continue;
				}

				if (not map.contains(dependency)) {
					auto vertex = graph.add_vertex(dependency);
					map[dependency] = vertex;
				}

				graph.add_edge(map[dependency], map[name]);

				++it;
			}
		}
		
		return { graph, map };
	}
}
