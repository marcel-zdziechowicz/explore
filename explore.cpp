#include <print>
#include <utility>
#include <algorithm>
#include <filesystem>

#include <explore/explore.hpp>

using Explore::Plugins::Plugin;
using Explore::State;

namespace Explore {
	template<typename Func, typename... Args>
	inline void CallPlugin(State& state, Plugin& plugin, Func func, Args&&... args) {
		try {
			state.active_source = plugin.name;
			if (not func(*state.api, std::forward<Args>(args)...)) {
				// TODO: Log and TerminatePlugin
			}
		} catch (const std::exception& error) {
			// TODO: Log and TerminatePlugin
		} catch (...) {
			// TODO: Log and TerminatePlugin
		}
		state.active_source = state.source;
		return;
	}

	template<auto Field, typename... Args>
	inline void InvokeAll(State& state, Args&&... args) {
		std::ranges::for_each(state.*Field, [&](auto& func){
			Explore::CallPlugin(state, *func.second, func.first, std::forward<Args>(args)...);
		});
	}

	template<auto Funcs, auto Func>
	void SortExtensionPoint(State& state) {
		// Explore::SortExtensionPoint<&State::before_step_funcs, &Plugin::BeforeStep>(state);
		std::ranges::sort(state.*Funcs, std::ranges::greater{}, [](const auto& func) {
			auto plugin = func.second;
			auto priority = (plugin.*Func).second;
			return priority;
		});
	}
}

int main(int argc, char** argv) {

	Explore::State state = {
		.running = true
	};

	auto log_path = state.log_info.path;
	state.log_info.file_stream.open(log_path, std::ios::app);
	if (not state.log_info.file_stream.is_open()) {
		std::println(stderr, "[Explore][ERROR] - Could not open log file.");
		return 74;
	}

	auto config = Explore::GetConfig(state, argc, argv);
	if (not config.has_value()) {
		return config.error();
	}

	// NOTE: API must be initialized before any plugin or simulation.
	Explore::API api(state);
	state.api = &api;

	state.config = config.value();
	state.plugins = Explore::Platforms::BuildAndLoadPlugins(state);
	state.simulations = Explore::Platforms::DetectSimulations();

	if (state.plugins.empty() and state.simulations.empty()) {
		Explore::Log(state, Explore::INFO,
			"No simulations nor plugins. Stopping.");
		state.running = false;
	} else {
		Explore::Log(state, Explore::DEBUG, "Entering the main loop.");
	}

	while (state.running) {
		Explore::InvokeAll<&State::start_frame_funcs>(state);

		if (state.active_simulation) {
			Explore::InvokeAll<&State::before_step_funcs>(state);

			state.active_source = state.active_simulation->name;
			state.active_simulation->RunStep(*state.api, 1.0);
			state.active_source = state.source;

			Explore::InvokeAll<&State::after_step_funcs>(state);
		}

		Explore::InvokeAll<&State::end_frame_funcs>(state);
	}

	Explore::Log(state, Explore::DEBUG, "Exitted main loop. Cleaning up.");
	Explore::Platforms::CloseSimulations(state);
	Explore::Platforms::ClosePlugins(state);
	state.log_info.file_stream.close();

	return 0;
}
