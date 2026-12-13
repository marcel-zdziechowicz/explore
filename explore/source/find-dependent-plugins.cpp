#include <boost/graph/depth_first_search.hpp>
#include <boost/graph/reverse_graph.hpp>

#include "explore/explore.hpp"

namespace Explore {
	std::unordered_set<Plugin*> FindDependentPlugins(State& state, DependencyGraph& graph, Vertex& vertex) {
		auto reverse_graph = boost::make_reverse_graph(graph);
		std::unordered_set<Plugin*> visited;

		std::vector<boost::default_color_type> colors(
			boost::num_vertices(reverse_graph)
		);

		auto color_map = boost::make_iterator_property_map(
			colors.begin(),
			boost::get(boost::vertex_index, reverse_graph)
		);

		boost::depth_first_visit(
			reverse_graph,
			vertex,
			Visitor(state, visited),
			color_map
		);

		return visited;
	}
}
