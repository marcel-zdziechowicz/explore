#include <boost/graph/depth_first_search.hpp>

#include "explore/explore.hpp"

namespace Explore {
	std::unordered_set<Plugin*> FindPluginsWithMissingDependencies (State& state, DependencyGraph& graph) {
		std::unordered_set<Plugin*> visited = {};
		auto [begin, end] = boost::vertices(graph);
		for (auto it = begin; it != end; it++) {
			if (graph[*it] != nullptr) {
				continue;
			}

			std::vector<boost::default_color_type> colors(
				boost::num_vertices(graph)
			);

			auto color_map = boost::make_iterator_property_map(
				colors.begin(), boost::get(boost::vertex_index, graph)
			);

			boost::depth_first_visit(
				graph, *it,
				Visitor(state, visited),
				color_map
			);
		}

		return visited;
	}
}
