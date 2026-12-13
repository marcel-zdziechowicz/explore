#include "explore/explore.hpp"

namespace Explore {
	bool LoadSymbols(State& state, Plugin& plugin) {
		const char* init_symbol = "ExplorePlugin_Init";
		const char* name_symbol = "ExplorePlugin_Name";
		const char* deps_symbol = "ExplorePlugin_Dependencies";

		auto PluginInit = FindSymbol<Plugins::Init_t>
			(state, plugin.handle, init_symbol);
		if (PluginInit == nullptr) {
			// NOTE: It's logged in the FindSymbol
			ClosePlugin(state, plugin);
			return false;
		}

		plugin.Init = PluginInit;

		auto PluginName = FindSymbol<Plugins::Name_t>
			(state, plugin.handle, name_symbol);
		if (PluginName == nullptr) {
			// NOTE: It's logged in the FindSymbol
			ClosePlugin(state, plugin);
			return false;
		}

		plugin.Name = PluginName;

		try {
			plugin.Name(plugin.name);
		} catch (const std::exception& error) {
			Log(state, ERROR, std::format("Exception caught: {}", error.what()));
			ClosePlugin(state, plugin);
			return false;
		} catch (...) {
			Log(state, ERROR, std::format("Exception caught from {} in {}",
				name_symbol, plugin.path.filename()));
			ClosePlugin(state, plugin);
			return false;
		}

		if (plugin.name.empty()) {
			Log(state, ERROR, std::format("Plugin name cannot be empty: {}", plugin.path));
			ClosePlugin(state, plugin);
			return false;
		}

		auto PluginDependencies = FindSymbol<Plugins::Dependencies_t>
			(state, plugin.handle, deps_symbol);

		if (PluginDependencies == nullptr) {
			return true;
		}

		try {
			plugin.Dependencies = PluginDependencies;
			plugin.Dependencies(plugin.dependencies);
		} catch (const std::exception& error) {
			Log(state, ERROR, std::format("Exception caught: {}", error.what()));
			ClosePlugin(state, plugin);
			return false;
		} catch (...) {
			Log(state, ERROR, std::format("Exception caught from plugin {}", plugin.name));
			ClosePlugin(state, plugin);
			return false;
		}

		return true;
	}
}
