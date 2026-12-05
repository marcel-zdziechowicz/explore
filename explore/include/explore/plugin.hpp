#ifndef PLUGIN_HPP_
#define PLUGIN_HPP_

#include <utility>
#include <algorithm>

#include "explore/state.hpp"
#include "explore/plugin-api.hpp"

namespace Explore {
	
	template<typename Func, typename... Args>
	inline void CallPlugin(State& state, Plugins::Plugin& plugin, Func func, Args&&... args) {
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
			CallPlugin(state, *func.second, func.first, std::forward<Args>(args)...);
		});
	}

	template<auto StateField, auto PluginField>
	void SortExtensionPoint(State& state) {
		// EXAMPLE: Explore::SortExtensionPoint<&State::before_step_funcs, &Plugin::BeforeStep>(state);
		std::ranges::sort(state.*StateField, std::ranges::greater{}, [](const auto& func_pair) {
			auto plugin = func_pair.second;
			auto priority = (plugin->*PluginField).second;
			return priority;
		});
	}

	template<auto StateField, auto PluginField>
	void PopulateExtensionPointVector(State& state) {
		// EXAMPLE: PopulateExtensionPointVector<&State::start_frame_funcs, &Plugin::StartFrame>(state);
		std::ranges::for_each(state.plugins, [&](auto& plugin) {
			if ((plugin.*PluginField).first != nullptr) {
				(state.*StateField).push_back({ (plugin.*PluginField).first, &plugin });
			}
		});
	}
}

#endif // !PLUGIN_HPP_
