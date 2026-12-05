#ifndef ADDONS_HPP_
#define ADDONS_HPP_

#include <cstring>
#include <filesystem>
#include <vector>

#include <dlfcn.h>

#include "explore/logger.hpp"
#include "explore/state.hpp"
#include "explore/plugin-api.hpp"
#include "explore/simulation-api.hpp"

namespace Explore::Platforms {

	std::vector<std::filesystem::path> DetectAddons(const char* addon);
	bool BuildAddon(State& state, const char* addon, const std::filesystem::path& path);
	void* LoadAddon(State& state, const char* addon, const std::filesystem::path& path);
	std::optional<std::variant<Plugins::Plugin, Simulations::Simulation>> BuildAndLoadAddon
		(State& state, const char* addon, const std::filesystem::path& addon_path);

	std::vector<std::filesystem::path> DetectPlugins();
	std::vector<std::filesystem::path> DetectSimulations();
	std::vector<Plugins::Plugin> BuildAndLoadPlugins(State& state);
	void InitializePlugins(State& state);
	std::optional<Simulations::Simulation> BuildAndLoadSimulation
		(State& state, const std::filesystem::path& path);
	void ClosePlugin(State& state, Plugins::Plugin& plugin);
	void ClosePlugins(State& state);
	void CloseSimulation(State& state, Simulations::Simulation& simulation);
	void CloseSimulations(State& state);

	template<typename SymbolType>
	SymbolType* FindSymbol(State& state, void* handle, const char* symbol_name) {
		dlerror(); // Discard all errors
		void* symbol = dlsym(handle, symbol_name);
		SymbolType* symbol_ptr = nullptr;
		std::memcpy(&symbol_ptr, &symbol, sizeof(symbol_ptr));

		if (symbol_ptr == nullptr) {
			Log(state, ERROR, std::format("Failed to find symbol: {}", dlerror()));
			return nullptr;
		}

		return symbol_ptr;
	}
}

#endif // !ADDONS_HPP_

