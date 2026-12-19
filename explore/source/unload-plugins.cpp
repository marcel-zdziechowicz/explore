#include <boost/graph/reverse_graph.hpp>
#include <boost/graph/subgraph.hpp>
#include <iterator>

#include "explore/explore.hpp"

namespace Explore {
	void UnloadPlugins(
		State& state, DependencyGraph& graph, PluginsMap& plugins,
		OrderedPlugins& order, PluginNames& unload
	) {
		RemoveFunctionsOfPlugins<&State::start_frame_funcs>(state, unload);
		RemoveFunctionsOfPlugins<&State::end_frame_funcs>(state, unload);
		RemoveFunctionsOfPlugins<&State::before_step_funcs>(state, unload);
		RemoveFunctionsOfPlugins<&State::after_step_funcs>(state, unload);

		for (auto order_it = order.rbegin(); order_it != order.rend();) {
			bool erased = false;
			for (auto name_it = unload.begin(); name_it != unload.end();) {
				if (*order_it != *name_it) {
					++name_it;
					continue;
				}

				auto [begin, end] = boost::vertices(graph);
				for (auto vertex_it = begin; vertex_it != end; ++vertex_it) {
					if (graph[*vertex_it] != *name_it) {
						continue;
					}

					boost::clear_vertex(*vertex_it, graph);
					boost::remove_vertex(*vertex_it, graph);

					auto key = std::string(*name_it);
					ClosePlugin(state, plugins[*name_it]);
					plugins.erase(key);

					auto next = order.erase(std::next(order_it).base());
					order_it = std::make_reverse_iterator(next);
					erased = true;

					break;
				}

				break;
			}

			if (erased == false) {
				++order_it;
			}
		}

		FixDependencyGraphIndices(graph);
	}
}
