#include "explore/addons.hpp"
#include <print>
#include <filesystem>

#include <explore/explore.hpp>

using Explore::State;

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
	state.simulations = Explore::Platforms::DetectAddons("simulation");
	state.plugin_paths = Explore::Platforms::DetectAddons("plugin");
	state.plugins = Explore::Platforms::BuildAndLoadPlugins(state);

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
