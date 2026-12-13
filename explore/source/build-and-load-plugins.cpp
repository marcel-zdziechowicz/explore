#include "explore/explore.hpp"

namespace Explore {
	std::vector<Plugin> BuildAndLoadPlugins(State &state) {
		std::vector<Plugin> retval = {};
		for (const auto& path: state.plugin_paths) {
			auto load_result = BuildAndLoadAddon(state, "plugin", path);
			if (not load_result.has_value()) {
				continue;
			}

			auto plugin = load_result.value();
			if (std::holds_alternative<Plugin>(plugin)) {
				retval.push_back(std::get<Plugin>(plugin));
			}
		}
		return retval;
	}
}
