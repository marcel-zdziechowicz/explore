#include "explore/explore.hpp"

namespace Explore {
	void ClosePlugin(State& state, Plugin& plugin) {
		if (plugin.Cleanup) {
			plugin.Cleanup(*state.api);
		}

		dlerror();
		dlclose(plugin.handle);
		auto error = dlerror();

		if (error != nullptr) {
			Explore::Log(state, Explore::ERROR,
				std::format("Failed to close plugin: {}", error));
		}
	}

	void ClosePlugins(State& state) {
		for (auto it = state.plugins.rbegin(); it != state.plugins.rend(); ++it) {
			ClosePlugin(state, *it);
		}
	}
}
