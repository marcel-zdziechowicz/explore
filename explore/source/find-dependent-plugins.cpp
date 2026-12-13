#include <boost/graph/depth_first_search.hpp>

#include "explore/explore.hpp"

namespace Explore {
	std::unordered_set<Plugin*> FindDependentPlugins(State& state, DependencyGraph& graph, Vertex& vertex) {
		std::unordered_set<Plugin*> visited;

		std::vector<boost::default_color_type> colors(
			boost::num_vertices(graph)
		);

		auto color_map = boost::make_iterator_property_map(
			colors.begin(),
			boost::get(boost::vertex_index, graph)
		);

		boost::depth_first_visit(
			graph,
			vertex,
			Visitor(state, visited),
			color_map
		);

		return visited;
	}
}
