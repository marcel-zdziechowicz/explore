#include <print>
#include <fstream>
#include <filesystem>

#include <boost/graph/graphviz.hpp>

#include <explore/explore.hpp>

struct VertexWriter {
	const Explore::DependencyGraph& graph;

	void operator()(std::ostream& out, Explore::Vertex vertex) const {
		out << "[label=\"" << graph[vertex] << "\"]";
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

	auto plugins = Explore::BuildAndLoadPlugins(state);
	{
		auto begin = plugins.begin();
		auto end = plugins.end();
		for (auto it = begin; it != end;) {
			if (not Explore::LoadSymbols(state, *it)) {
				it = plugins.erase(it);
			} else {
				++it;
			}
		}
	}

	Explore::PluginsMap plugins_map = {};
	for (auto it = plugins.begin(); it != plugins.end(); ++it) {
		plugins_map[it->name] = *it;
	}

	constexpr bool visualize = true;
	auto [graph, map] = Explore::MakeDependencyGraph(state, plugins_map);
	Explore::OrderedPlugins order = {};
	{
		if constexpr (visualize) {
			std::ofstream file("original_plugins.dot");
			boost::write_graphviz(file, graph, VertexWriter{graph});
			std::system("dot -Tsvg original_plugins.dot -o original_plugins.svg");
		}

		order.clear();
		for (const auto& plugin: plugins) {
			order.push_back(plugin.name);
		}

		auto plugins_to_unload = Explore::FindPluginsWithMissingDependencies(state, plugins_map, graph);
		Explore::UnloadPlugins(state, graph, plugins_map, order, plugins_to_unload);

		if constexpr (visualize) {
			std::ofstream file("no_missing_plugins.dot");
			boost::write_graphviz(file, graph, VertexWriter{graph});
			std::system("dot -Tsvg no_missing_plugins.dot -o no_missing_plugins.svg");
		}
	}

	{
		auto plugins_to_unload = Explore::FindPluginsWithCycles(state, graph);

		order.clear();
		for (const auto& plugin: plugins) {
			order.push_back(plugin.name);
		}

		Explore::UnloadPlugins(state, graph, plugins_map, order, plugins_to_unload);
		order = Explore::SortDependencyGraph(state, graph);

		if constexpr (visualize) {
			std::ofstream file("no_cycles.dot");
			boost::write_graphviz(file, graph, VertexWriter{graph});
			std::system("dot -Tsvg no_cycles.dot -o no_cycles.svg");
		}
	}

	{
		Explore::InitializePlugins(state, graph, order, plugins_map);
		
		if constexpr (visualize) {
			std::ofstream file("initialized_plugins.dot");
			boost::write_graphviz(file, graph, VertexWriter{graph});
			std::system("dot -Tsvg initialized_plugins.dot -o initialized_plugins.svg");
		}
	}

	using Explore::State;
	using Explore::Plugin;

	PopulateExtensionPointVector<&State::start_frame_funcs, &Plugin::StartFrame>
		(state, plugins_map);
	PopulateExtensionPointVector<&State::end_frame_funcs, &Plugin::EndFrame>
		(state, plugins_map);
	PopulateExtensionPointVector<&State::before_step_funcs, &Plugin::BeforeStep>
		(state, plugins_map);
	PopulateExtensionPointVector<&State::after_step_funcs, &Plugin::AfterStep>
		(state, plugins_map);

	SortExtensionPoint<&State::start_frame_funcs, &Plugin::StartFrame>
		(state, plugins_map);
	SortExtensionPoint<&State::end_frame_funcs, &Plugin::EndFrame>
		(state, plugins_map);
	SortExtensionPoint<&State::before_step_funcs, &Plugin::BeforeStep>
		(state, plugins_map);
	SortExtensionPoint<&State::after_step_funcs, &Plugin::AfterStep>
		(state, plugins_map);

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
		Explore::InvokeAll<&State::start_frame_funcs>
			(state, graph, plugins_map, order);

		if (state.active_simulation) {
			Explore::InvokeAll<&State::before_step_funcs>
				(state, graph, plugins_map, order);

			state.active_source = state.active_simulation->name;
			state.active_simulation->RunStep(*state.api, 1.0);
			state.active_source = state.source;

			Explore::InvokeAll<&State::after_step_funcs>
				(state, graph, plugins_map, order);
		}

		Explore::InvokeAll<&State::end_frame_funcs>
			(state, graph, plugins_map, order);

		Log(state, Explore::DEBUG, "=========== SECOND ITERATION ============");
		Explore::InvokeAll<&State::start_frame_funcs>
			(state, graph, plugins_map, order);

		if (state.active_simulation) {
			Explore::InvokeAll<&State::before_step_funcs>
				(state, graph, plugins_map, order);

			state.active_source = state.active_simulation->name;
			state.active_simulation->RunStep(*state.api, 1.0);
			state.active_source = state.source;

			Explore::InvokeAll<&State::after_step_funcs>
				(state, graph, plugins_map, order);
		}

		Explore::InvokeAll<&State::end_frame_funcs>
			(state, graph, plugins_map, order);
	// }

	Explore::Log(state, Explore::DEBUG, "Exitted main loop. Cleaning up.");
	Explore::CloseSimulations(state);
	Explore::ClosePlugins(state);

	state.log_info.file_stream.close();

	return 0;
}
