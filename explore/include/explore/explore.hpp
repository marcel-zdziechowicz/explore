#ifndef EXPLORE_HPP_
#define EXPLORE_HPP_

#include <cstring>
#include <source_location>
#include <string_view>
#include <string>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <vector>
#include <expected>
#include <optional>
#include <utility>
#include <algorithm>

#include <dlfcn.h>

#include <clang-c/CXString.h>
#include <clang-c/Index.h>

#include <boost/graph/depth_first_search.hpp>
#include <boost/graph/directed_graph.hpp>
#include <boost/graph/reverse_graph.hpp>

#include "explore/plugin-api.hpp"
#include "explore/simulation-api.hpp"

namespace Explore {
	using Simulations::Simulation;
	using Plugins::Plugin;

	using Addon = std::variant<Plugin, Simulation>;
	using Path = std::filesystem::path;
	using Handle = void*;

	using DependencyGraph = boost::directed_graph<Plugin*>;
	using ReverseDependencyGraph = boost::reverse_graph<DependencyGraph>;
	using Vertex = DependencyGraph::vertex_descriptor;
	using DependencyMap = std::unordered_map<std::string, Vertex>;

	template <typename Func>
	using FuncPair = std::pair<Func*, Plugin*>;

	template<typename Func>
	using FuncsVector = std::vector<FuncPair<Func>>;

	struct Config { std::string log_level; };

	enum LogLevel { UNKNOWN, DEBUG, INFO, WARNING, ERROR };

	struct LogInfo {
		Path path = "log.json";
		std::ofstream file_stream;
	};

	struct State {
		Config config = {};
		LogInfo log_info = {};

		std::vector<Path> simulation_paths = {};
		std::vector<Simulation> loaded_simulations = {};
		Simulation* active_simulation = nullptr;

		std::vector<Plugins::Plugin> plugins = {};
		std::vector<Path> plugin_paths = {};
		FuncsVector<Plugins::StartFrame_t> start_frame_funcs = {};
		FuncsVector<Plugins::EndFrame_t> end_frame_funcs = {};
		FuncsVector<Plugins::BeforeStep_t> before_step_funcs = {};
		FuncsVector<Plugins::AfterStep_t> after_step_funcs = {};

		std::string active_source = "Explore";
		std::string source = "Explore";
		Handle command_queue = nullptr;
		bool running = false;
		Explore::API* api = nullptr;
	};

	struct FieldInfo {
		std::string name;
		std::string type;
		std::size_t offset;
		std::size_t size;
		std::size_t alignment;
		std::size_t stride;
		std::size_t count;
		bool is_array;
	};

	class API {
		public:
			API(State& state): mState{state} {};

			// What addon can do with the application
			API& Shutdown();
			API& Restart();
			API& Recompile();
			API& Log(LogLevel log_level, const std::string& message, std::source_location location = std::source_location::current());

			// What addon can do with simulations
			API& GetSimulations() const;
			API& GetSimulation() const;
			API& GetSimulationData(const void** data, int layout);
			API& SelectSimulation();
			API& InitializeSimulation();
			API& UnloadSimulation();
			API& StopSimulation();
			API& StartSimulation();
			API& ResumeSimulation();
			API& RestartSimulation();

			// What addon can do with plugins
			API& GetPlugins() const;
			API& GetPlugin() const;
			API& LoadPlugin();
			API& LoadPlugins();
			API& ReloadPlugins();
			API& ReloadPlugin();
			API& UnloadPlugin();
			API& UnloadPlugins();
		
			// What plugin can do with itself
			API& RequestUnload();
		private:
			State& mState;
	};

	/**
	 * @brief Loads configuration and parse arguments.
	 *
	 * @param state Engine state object.
	 * @param argc Argument count.
	 * @param argv Argument values.
	 *
	 * @return Configuration on success and exit code on failure.
	 */
	std::expected<Config, int> GetConfig(State& state, int argc, char** argv);

	/**
	 * @brief Finds paths for valid addons.
	 *
	 * Given "plugin" or "simulation" iterates over
	 * directory to find valid addons. 
	 *
	 * @param addon Either "plugin" or "simulation".
	 * @return Vector of paths to addon.
	 */
	std::vector<Path> FindAddonPaths(const char* addon);

	bool BuildAddon(State& state, const char* addon, const Path& path);

	Handle LoadAddon(State& state, const char* addon, const Path& path);

	std::optional<Addon> BuildAndLoadAddon (State& state, const char* addon, const Path& path);

	std::vector<Plugin> BuildAndLoadPlugins(State& state);
	void InitializePlugins(State& state, DependencyGraph& graph, DependencyMap& map, std::vector<Plugin>& plugins);
	std::optional<Simulation> BuildAndLoadSimulation(State& state, const Path& path);

	void ClosePlugin(State& state, Plugin& plugin);
	void ClosePlugins(State& state);
	void CloseSimulation(State& state, Simulation& simulation);
	void CloseSimulations(State& state);

	template<typename SymbolType>
	SymbolType* FindSymbol(State& state, void* handle, const char* symbol_name);
	bool LoadSymbols(State& state, Plugin& plugin);

	/**
	 * @brief Creates a reversed dependency graph.
	 *
	 * Given a collection of plugins, this function creates a reversed dependency
	 * graph, where edges point from dependencies to the plugins that depend on them.
	 *
	 * For a given plugin `vertex`, its dependencies are represented by its incoming
	 * edges (`boost::in_edges`). The dependency vertices can be obtained using
	 * `boost::source` on those edges.
	 *
	 * @param plugins Collection of plugins.
	 *
	 * @return DependencyGraph and DependencyMap.
	 */
	std::pair<DependencyGraph, DependencyMap> MakeDependencyGraph(std::vector<Plugin>& plugins);

	std::unordered_set<Plugin*> FindPluginsWithMissingDependencies (State& state, DependencyGraph& graph);
	std::unordered_set<Plugin*> FindPluginsWithCycles(State& state, DependencyGraph& graph);
	void UnloadPlugins(State& state, DependencyGraph& graph, DependencyMap& map, std::unordered_set<Plugin*>& plugins);

	/**
	 * @brief Sorts dependency graph and returns ordered collection of plugins.
	 * 
	 * Assumption:
	 *	- graph doesn't have cycles.
	 *
	 */
	std::vector<Plugin> SortDependencyGraph(State& state, DependencyGraph& graph);
	std::unordered_set<Plugin*> FindDependentPlugins(State& state, DependencyGraph& graph, Vertex& vertex);
	void FixDependencyGraphIndices(DependencyGraph& graph);

	std::string_view LogLevelToString(LogLevel log_level);
	std::string_view LogLevelToColoredString(LogLevel log_level);
	LogLevel StringToLogLevel(const std::string_view& log_level);
	void Log(State& state, LogLevel log_level, const std::string& message, std::source_location location = std::source_location::current());
	inline std::optional<std::unordered_map<std::string, FieldInfo>> AnalyzeSimulationSource(State& state, const Path& index_file);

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

	template<auto Field, typename... Args>
	inline void InvokeAll(State& state, Args&&... args) {
		auto& funcs_vec = state.*Field;
		std::unordered_set<decltype(funcs_vec[0].first)> already_called = {};
		for (auto it = funcs_vec.begin(); it != funcs_vec.end(); it++) {
			auto& [func, plugin] = *it;
			try {
				already_called.insert(func);
				state.active_source = plugin->name;
				if (not func(*state.api, std::forward<Args>(args)...)) {
					state.active_source = state.source;
					Log(state, ERROR, std::format("Plugin '{}' failed.", plugin->name));
					auto [graph, map] = MakeDependencyGraph(state.plugins);

					auto vertex = [&]() -> Vertex {
						for (auto [it, end] = boost::vertices(graph); it != end; it++) {
							if (graph[*it] == plugin) {
								return *it;
							}
						}
						return {};
					}();

					if (vertex == Vertex{}) {
						// TODO: Figure out what to do
						exit(EXIT_FAILURE);
					}

					auto to_unload = FindDependentPlugins(state, graph, vertex);
					UnloadPlugins(state, graph, map, to_unload);

					for (auto it2 = funcs_vec.begin(); it2 != funcs_vec.end(); ++it2) {
						if (already_called.find(it2->first) != already_called.end()) {
							it = it2;
						}
					}
				}
				state.active_source = state.source;
			} catch (const std::exception& error) {
				state.active_source = state.source;
				Log(state, ERROR, std::format("Exception caught from plugin '{}': {}", plugin->name, error.what()));
				auto [graph, map] = MakeDependencyGraph(state.plugins);

				auto vertex = [&]() -> Vertex {
					for (auto [it, end] = boost::vertices(graph); it != end; it++) {
						if (graph[*it] == plugin) {
							return *it;
						}
					}
					return {};
				}();

				if (vertex == Vertex{}) {
					// TODO: Figure out what to do
					exit(EXIT_FAILURE);
				}

				auto to_unload = FindDependentPlugins(state, graph, vertex);
				UnloadPlugins(state, graph, map, to_unload);

				for (auto it2 = funcs_vec.begin(); it2 != funcs_vec.end(); ++it2) {
					if (already_called.find(it2->first) != already_called.end()) {
						it = it2;
					}
				}
			} catch (...) {
				state.active_source = state.source;
				Log(state, ERROR, std::format("Unknown exception caught from plugin '{}'.", plugin->name));
				auto [graph, map] = MakeDependencyGraph(state.plugins);
				auto to_unload = FindDependentPlugins(state, graph, map[std::string(plugin->name)]);
				UnloadPlugins(state, graph, map, to_unload);

				for (auto it2 = funcs_vec.begin(); it2 != funcs_vec.end(); ++it2) {
					if (already_called.find(it2->first) != already_called.end()) {
						it = it2;
					}
				}
			}
		}
	}

	template<auto Funcs>
	void RemoveFunctionsOfPlugins(State& state, const std::unordered_set<Plugin*>& plugins) {
		auto& funcs = state.*Funcs;
		for (auto func_it = funcs.begin(); func_it != funcs.end();) {
			auto plugin_it = plugins.begin();

			for (; plugin_it != plugins.end(); ++plugin_it) {
				if (func_it->second == *plugin_it) {
					func_it = funcs.erase(func_it);
					break;
				}
			}

			if (plugin_it == plugins.end()) {
				++func_it;
			}
		}
	}

	template<auto StateField, auto PluginField>
	void SortExtensionPoint(State& state) {
		// EXAMPLE: SortExtensionPoint<&State::before_step_funcs, &Plugin::BeforeStep>(state);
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

	struct Visitor: boost::default_dfs_visitor {
		// TODO: Maybe Add plugin name that failed
		std::unordered_set<Plugin*>& mVisited;
		State& mState;

		Visitor(State& state, std::unordered_set<Plugin*>& visited)
			: mVisited(visited), mState(state) {}

		void discover_vertex(Vertex vertex, const ReverseDependencyGraph& graph) const {
			// TODO: Log that this plugin will be closed and tell who's fault is this
			// NOTE: In the reverse graph out_edges point dependants
			// And in_edges point dependencies. And vertex is called when
			// one of the dependencies fails.

			Log(mState, ERROR, std::format(
				"Plugin '{}' will be closed, because '{}' failed",
				"current-plugin", "last-plugin"
			));
			auto plugin = graph[vertex];

			mVisited.insert(plugin);
		}
	};
}

#endif // !EXPLORE_HPP_
