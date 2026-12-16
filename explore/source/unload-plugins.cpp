#include <boost/graph/reverse_graph.hpp>
#include <boost/graph/subgraph.hpp>
#include <iterator>

#include "explore/explore.hpp"

namespace Explore {
	void UnloadPlugins(
		State& state,
		DependencyGraph& graph,
		PluginsMap& plugins,
		OrderedPlugins& order,
		PluginNames& unload
	) {
		RemoveFunctionsOfPlugins<&State::start_frame_funcs>(state, unload);
		RemoveFunctionsOfPlugins<&State::end_frame_funcs>(state, unload);
		RemoveFunctionsOfPlugins<&State::before_step_funcs>(state, unload);
		RemoveFunctionsOfPlugins<&State::after_step_funcs>(state, unload);

		// NOTE: Removing elements from `order` is unnecessary complexity
		for (auto order_it = order.rbegin(); order_it != order.rend(); ++order_it) {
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

					auto key = std::string(name);
					ClosePlugin(state, plugins[name]);
					plugins.erase(key);

					break;
				}

				break;
			}
		}

		for (auto it = state.plugins.rbegin(); it != state.plugins.rend();) {
			bool erased = false;
			for (auto& plugin: plugins) {
				if (&(*it) != plugin) {
					continue;
				}

				auto [begin, end] = boost::vertices(graph);
				for (auto it2 = begin; it2 != end; it2++) {
					if (graph[*it2] != plugin) {
						continue;
					}

					boost::clear_vertex(*it2, graph);
					boost::remove_vertex(*it2, graph);

					// TODO: Instead of holding pointers to plugins in the graph
					// vertices keep plugin names and carefully manage the dependency map.

					if (plugin != nullptr) {
						auto name = std::string(plugin->name);
						map.erase(name);
						ClosePlugin(state, *plugin);
					}

					// TODO: Switch to normal iterator based for-loop
					// for `plugins` and `plugins.erase(plugin);`

					auto next = state.plugins.erase(std::next(it).base());
					it = std::make_reverse_iterator(next);
					erased = true;
					break;
				}

				break;
			}
			
			if (erased == false) {
				it++;
			}
		}

		FixDependencyGraphIndices(graph);
	}
}
