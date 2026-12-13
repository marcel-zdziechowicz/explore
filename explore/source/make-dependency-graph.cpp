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

			for (const auto& dependency_sv: plugin.dependencies) {
				auto dependency = std::string(dependency_sv);
				if (not map.contains(dependency)) {
					auto vertex = graph.add_vertex(nullptr);
					map[dependency] = vertex;
				}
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
				graph.add_edge(plugin_vertex, dependency_vertex);
			}
		}
		
		return { graph, map };
	}
}
