#include "explore/explore.hpp"
#include <iterator>

namespace Explore {
	void UnloadPlugins(State& state, DependencyGraph& graph, DependencyMap& map, std::unordered_set<Plugin*>& plugins) {
		RemoveFunctionsOfPlugins<&State::start_frame_funcs>(state, plugins);
		RemoveFunctionsOfPlugins<&State::end_frame_funcs>(state, plugins);
		RemoveFunctionsOfPlugins<&State::before_step_funcs>(state, plugins);
		RemoveFunctionsOfPlugins<&State::after_step_funcs>(state, plugins);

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
