#include <boost/graph/topological_sort.hpp>

#include "explore/explore.hpp"

namespace Explore {
	std::vector<Plugin> SortDependencyGraph(State& state, DependencyGraph& graph) {
		std::vector<Vertex> order = {};
		std::vector<Plugin> sorted_plugins = {};

		try {
			boost::topological_sort(graph, std::back_inserter(order));
		} catch (const boost::not_a_dag& error) {
			Log(state, ERROR, "Unexpected cycles found after cycle detection.");
			order.clear();
		}

		for (auto& vertex: order) {
			auto plugin = graph[vertex];
			sorted_plugins.push_back(*plugin);
		}

		return sorted_plugins;
	}
}
