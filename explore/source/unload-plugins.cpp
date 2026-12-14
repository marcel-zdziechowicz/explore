#include "explore/explore.hpp"

namespace Explore {
	void UnloadPlugins(State& state, DependencyGraph& graph, DependencyMap& map, std::unordered_set<Plugin*>& plugins) {
		RemoveFunctionsOfPlugins<&State::start_frame_funcs>(state, plugins);
		RemoveFunctionsOfPlugins<&State::end_frame_funcs>(state, plugins);
		RemoveFunctionsOfPlugins<&State::before_step_funcs>(state, plugins);
		RemoveFunctionsOfPlugins<&State::after_step_funcs>(state, plugins);

		// TODO: Erase plugin
		for (auto it = state.plugins.rbegin(); it != state.plugins.rend(); ++it) {
			for (auto& plugin: plugins) {
				if (&(*it) != plugin) {
					continue;
				}

				auto [begin, end] = boost::vertices(graph);
				for (auto it = begin; it != end; it++) {
					if (graph[*it] == plugin) {
						boost::clear_vertex(*it, graph);
						boost::remove_vertex(*it, graph);
						if (plugin != nullptr) {
							auto name = std::string(plugin->name);
							map.erase(name);
							ClosePlugin(state, *plugin);
						}
						break;
					}
				}

				break;
			}
		}

		FixDependencyGraphIndices(graph);
	}
}
