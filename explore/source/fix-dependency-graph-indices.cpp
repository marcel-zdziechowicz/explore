#include "explore/explore.hpp"

namespace Explore {
	void FixDependencyGraphIndices(DependencyGraph& graph) {
		auto index_map = boost::get(boost::vertex_index, graph);
		unsigned int index = 0;
		for (auto [it, end] = boost::vertices(graph); it != end; it++) {
			boost::put(index_map, *it, index++);
		}
	}
}
