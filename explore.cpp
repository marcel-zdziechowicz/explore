#include "explore/addons.hpp"
#include "explore/simulation-api.hpp"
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
	state.simulation_paths = Explore::Platforms::DetectAddons("simulation");
	state.plugin_paths = Explore::Platforms::DetectAddons("plugin");
	state.plugins = Explore::Platforms::BuildAndLoadPlugins(state);

	{
		auto begin = state.plugins.begin();
		auto end = state.plugins.end();
		for (auto it = begin; it != end; it++) {
			if (not Explore::LoadSymbols(state, *it)) {
				it = state.plugins.erase(it) - 1;
			}
		}
	}

	auto [graph, map] = MakeDependencyGraph(state.plugins);
	ConnectDependencyGraph(graph, map);

	{ // TODO: Remove when this is all done
		std::ofstream file("original_plugins.dot");
		boost::write_graphviz(file, graph, VertexWriter{graph});
		std::system("dot -Tsvg original_plugins.dot -o original_plugins.svg");
	}

	auto reverse_graph = boost::make_reverse_graph(graph);

	{
		auto plugins_to_unload = FindPluginsWithMissingDependencies(state, reverse_graph);
		UnloadPlugins(state, graph, map, plugins_to_unload);
	}

	{ // TODO: Remove when this is all done
		std::ofstream file("no_missing_plugins.dot");
		boost::write_graphviz(file, graph, VertexWriter{graph});
		std::system("dot -Tsvg no_missing_plugins.dot -o no_missing_plugins.svg");
	}

	{
		auto plugins_to_unload = FindPluginsWithCycles(state, reverse_graph);
		UnloadPlugins(state, graph, map, plugins_to_unload);
	}

	{ // TODO: Remove when this is all done
		std::ofstream file("no_cycles.dot");
		boost::write_graphviz(file, graph, VertexWriter{graph});
		std::system("dot -Tsvg no_cycles.dot -o no_cycles.svg");
	}

	state.plugins = SortDependencyGraph(state, graph);

	Explore::Platforms::InitializePlugins(state);

	{
		auto path = state.simulation_paths[0];
		auto simulation = Explore::Platforms::BuildAndLoadAddon(state, "simulation", path);

		if (not simulation.has_value()) {
			Log(state, Explore::ERROR, "Failed to build and load simulation.");
			return 69;
		}
		
		state.loaded_simulations.push_back
			(std::get<Explore::Simulations::Simulation>(simulation.value()));

		state.active_simulation = &state.loaded_simulations[0];

		auto InitializeSimulation = Explore::Platforms::FindSymbol
			<Explore::Simulations::Init_t>
			(state, state.active_simulation->handle, "ExploreSimulation_Init");

		InitializeSimulation(*state.api, *state.active_simulation);
	}

	if (state.plugins.empty() and state.loaded_simulations.empty()) {
		Explore::Log(state, Explore::INFO,
			"No simulations nor plugins. Stopping.");
		state.running = false;
	} else {
		Explore::Log(state, Explore::DEBUG, "Entering the main loop.");
	}

	// while (state.running) {
		Log(state, Explore::DEBUG, "=========== FIRST ITERATION ============");
		Explore::InvokeAll<&State::start_frame_funcs>(state);

		if (state.active_simulation) {
			Explore::InvokeAll<&State::before_step_funcs>(state);

			state.active_source = state.active_simulation->name;
			state.active_simulation->RunStep(*state.api, 1.0);
			state.active_source = state.source;

			Explore::InvokeAll<&State::after_step_funcs>(state);
		}

		Explore::InvokeAll<&State::end_frame_funcs>(state);

		Log(state, Explore::DEBUG, "=========== SECOND ITERATION ============");
		Explore::InvokeAll<&State::start_frame_funcs>(state);

		if (state.active_simulation) {
			Explore::InvokeAll<&State::before_step_funcs>(state);

			state.active_source = state.active_simulation->name;
			state.active_simulation->RunStep(*state.api, 1.0);
			state.active_source = state.source;

			Explore::InvokeAll<&State::after_step_funcs>(state);
		}

		Explore::InvokeAll<&State::end_frame_funcs>(state);
	// }

	Explore::Log(state, Explore::DEBUG, "Exitted main loop. Cleaning up.");
	Explore::Platforms::CloseSimulations(state);
	Explore::Platforms::ClosePlugins(state);
	state.log_info.file_stream.close();

	return 0;
}
