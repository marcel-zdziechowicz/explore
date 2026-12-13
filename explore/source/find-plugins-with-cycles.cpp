#include <boost/graph/strong_components.hpp>
#include <boost/graph/reverse_graph.hpp>

#include "explore/explore.hpp"

namespace Explore {
	std::unordered_set<Plugin*> FindPluginsWithCycles(State& state, DependencyGraph& graph) {
		auto reverse_graph = boost::make_reverse_graph(graph);
		std::unordered_map<std::int32_t, std::vector<Vertex>> cycles = {};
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
				auto plugins_to_unload = FindDependentPlugins(state, graph, vertex);
				visited.insert(plugins_to_unload.begin(), plugins_to_unload.end());
			}
		}

		for (auto plugin: self_dependent_plugins) {
			auto [begin, end] = boost::vertices(graph);
			for (auto it = begin; it != end; it++) {
				auto another_plugin = graph[*it];
				if (plugin == another_plugin) {
					boost::remove_edge(*it, *it, graph);
					break;
				}
			}
		}

		FixDependencyGraphIndices(graph);

		return visited;
	}
}
