#include <boost/graph/depth_first_search.hpp>

#include "explore/explore.hpp"

namespace Explore {
	std::unordered_set<Plugin*> FindPluginsWithMissingDependencies (State& state, DependencyGraph& graph) {
		auto reverse_graph = boost::make_reverse_graph(graph);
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
}
