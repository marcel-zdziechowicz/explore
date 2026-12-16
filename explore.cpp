#include <print>
#include <fstream>
#include <filesystem>

#include <boost/graph/graphviz.hpp>

#include <explore/explore.hpp>

struct VertexWriter {
	const boost::directed_graph<Explore::Plugin*>& graph;

	using explore_graph = boost::directed_graph<Explore::Plugin*>;
	using explore_vertex_t = explore_graph::vertex_descriptor;

	void operator()(std::ostream& out, explore_vertex_t vertex) const {
		if (graph[vertex] != nullptr) {
			out << "[label=\"" << graph[vertex]->name << "\"]";
		}
	}
};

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
	state.simulation_paths = Explore::FindAddonPaths("simulation");
	state.plugin_paths = Explore::FindAddonPaths("plugin");
	state.plugins = Explore::BuildAndLoadPlugins(state);

	{
		auto begin = state.plugins.begin();
		auto end = state.plugins.end();
		for (auto it = begin; it != end;) {
			if (not Explore::LoadSymbols(state, *it)) {
				it = state.plugins.erase(it);
			} else {
				it++;
			}
		}
	}

	auto [graph, map] = Explore::MakeDependencyGraph(state.plugins);

	constexpr bool visualize = true;
	if constexpr (visualize) {
		std::ofstream file("original_plugins.dot");
		boost::write_graphviz(file, graph, VertexWriter{graph});
		std::system("dot -Tsvg original_plugins.dot -o original_plugins.svg");
	}

	{
		auto plugins_to_unload = Explore::FindPluginsWithMissingDependencies(state, graph);
		Explore::UnloadPlugins(state, graph, map, plugins_to_unload);
	}

	if constexpr (visualize) {
		std::ofstream file("no_missing_plugins.dot");
		boost::write_graphviz(file, graph, VertexWriter{graph});
		std::system("dot -Tsvg no_missing_plugins.dot -o no_missing_plugins.svg");
	}

	// NOTE: Running explore reveal that wrong cycles are detected.
	// Which means that graph, map or plugins vector are broken here
	// already. The corruption might only deepen from here.
	
	{
		auto plugins_to_unload = Explore::FindPluginsWithCycles(state, graph);
		UnloadPlugins(state, graph, map, plugins_to_unload);
	}

	state.plugins = Explore::SortDependencyGraph(state, graph);
	std::tie(graph, map) = Explore::MakeDependencyGraph(state.plugins);

	if constexpr (visualize) {
		std::ofstream file("no_cycles.dot");
		boost::write_graphviz(file, graph, VertexWriter{graph});
		std::system("dot -Tsvg no_cycles.dot -o no_cycles.svg");
	}

	Explore::InitializePlugins(state, graph, map, state.plugins);
	
	if constexpr (visualize) {
		std::ofstream file("initialized_plugins.dot");
		boost::write_graphviz(file, graph, VertexWriter{graph});
		std::system("dot -Tsvg initialized_plugins.dot -o initialized_plugins.svg");
	}

	using Explore::State;
	using Explore::Plugin;

	PopulateExtensionPointVector<&State::start_frame_funcs, &Plugin::StartFrame>(state);
	PopulateExtensionPointVector<&State::end_frame_funcs, &Plugin::EndFrame>(state);
	PopulateExtensionPointVector<&State::before_step_funcs, &Plugin::BeforeStep>(state);
	PopulateExtensionPointVector<&State::after_step_funcs, &Plugin::AfterStep>(state);

	SortExtensionPoint<&State::start_frame_funcs, &Plugin::StartFrame>(state);
	SortExtensionPoint<&State::end_frame_funcs, &Plugin::EndFrame>(state);
	SortExtensionPoint<&State::before_step_funcs, &Plugin::BeforeStep>(state);
	SortExtensionPoint<&State::after_step_funcs, &Plugin::AfterStep>(state);

	{
		auto path = state.simulation_paths[0];
		auto simulation = Explore::BuildAndLoadAddon(state, "simulation", path);

		if (not simulation.has_value()) {
			Log(state, Explore::ERROR, "Failed to build and load simulation.");
			return 69;
		}
		
		state.loaded_simulations.push_back
			(std::get<Explore::Simulations::Simulation>(simulation.value()));

		state.active_simulation = &state.loaded_simulations[0];

		auto InitializeSimulation = Explore::FindSymbol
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
	Explore::CloseSimulations(state);
	Explore::ClosePlugins(state);

	state.log_info.file_stream.close();

	return 0;
}
