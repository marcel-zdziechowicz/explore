#include "explore/explore.hpp"

namespace Explore {
	std::pair<DependencyGraph, DependencyMap> MakeDependencyGraph(std::vector<Plugin>& plugins) {
		DependencyGraph graph = {};
		DependencyMap map = {};

		for (auto& plugin: plugins) {
			auto name = std::string(plugin.name);

			if (map.contains(name)) {
				auto vertex = map[name];
				graph[vertex] = &plugin;
			} else {
				auto vertex = graph.add_vertex(&plugin);
				map[name] = vertex;
			}

			for (auto it = plugin.dependencies.begin(); it != plugin.dependencies.end();) {
				auto dependency = std::string(*it);

				if (dependency == name) {
					// TODO: Log(state, WARNING, std::format(
					// 	"Plugin '{}' declares itself as its dependency",
					// 	plugin->name
					// ));
					plugin.dependencies.erase(it);
					continue;
				}

				if (not map.contains(dependency)) {
					auto vertex = graph.add_vertex(nullptr);
					map[dependency] = vertex;
				}

				it++;
			}
		}

		for (const auto& [plugin_name, plugin_vertex]: map) {
			auto plugin = graph[plugin_vertex];

			if (plugin == nullptr) {
				continue;
			}

			for (const auto& dependency: plugin->dependencies) {
				auto dependency_name = std::string(dependency);
				auto dependency_vertex = map[dependency_name];
				graph.add_edge(dependency_vertex, plugin_vertex);
			}
		}
		
		return { graph, map };
	}
}
