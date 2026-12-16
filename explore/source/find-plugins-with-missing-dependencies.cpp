#include <boost/graph/depth_first_search.hpp>

#include "explore/explore.hpp"

namespace Explore {
	std::unordered_set<std::string_view>
	FindPluginsWithMissingDependencies(State& state, const std::unordered_map<std::string_view, Plugin>& plugins, DependencyGraph& graph) {
		std::unordered_set<std::string_view> visited = {};
		auto [begin, end] = boost::vertices(graph);
		for (auto it = begin; it != end; it++) {
			const auto& name = graph[*it];

			if (plugins.contains(name)) {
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
