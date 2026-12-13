#include "explore/explore.hpp"

namespace Explore {
	std::optional<Simulation> BuildAndLoadSimulation(State& state, const Path& path) {
		auto load_result = BuildAndLoadAddon(state, "simulation", path);
		if (not load_result.has_value()) {
			return std::nullopt;
		}

		auto simulation_variant = load_result.value();
		if (not std::holds_alternative<Simulation>(simulation_variant)) {
			return std::nullopt;
		}

		auto simulation = std::get<Simulation>(simulation_variant);

		const char* symbol = "ExploreSimulation_Init";
		auto SimulationInit = FindSymbol<Simulations::Init_t>
			(state, simulation.handle, symbol);

		if (SimulationInit == nullptr) {
			CloseSimulation(state, simulation);
			return std::nullopt;
		}

		if (not SimulationInit(*state.api, simulation)) {
			CloseSimulation(state, simulation);
			return std::nullopt;
		}

		return simulation;
	}
}
