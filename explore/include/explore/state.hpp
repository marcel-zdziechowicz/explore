#ifndef STATE_HPP_
#define STATE_HPP_

#include <filesystem>
#include <vector>
#include <expected>

#include <boost/graph/directed_graph.hpp>
#include <boost/graph/reverse_graph.hpp>

#include "explore/logger.hpp"
#include "explore/plugin-api.hpp"
#include "explore/simulation-api.hpp"
#include "explore/engine-api.hpp"

namespace Explore {

	struct Config {
		std::string log_level;
	};

	struct State {
		Config config = {};
		LogInfo log_info = {};

		/*
		 * ========================================================================
		 * >>>>>>>>>>>>>>>>>>>>>>>>>>>> SIMULATIONS <<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<
		 * ========================================================================
		 */

		std::vector<std::filesystem::path> simulation_paths = {};
		std::vector<Simulations::Simulation> loaded_simulations = {};
		Simulations::Simulation* active_simulation = nullptr;

		/*
		 * ========================================================================
		 * >>>>>>>>>>>>>>>>>>>>>>>>>>>>>> PLUGINS <<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<
		 * ========================================================================
		 */

		template<typename Func>
		using FuncsVector_t = std::vector<std::pair<Func*, Plugins::Plugin*>>;

		std::vector<Plugins::Plugin> plugins = {};
		std::vector<std::filesystem::path> plugin_paths = {};
		FuncsVector_t<Plugins::StartFrame_t> start_frame_funcs = {};
		FuncsVector_t<Plugins::EndFrame_t> end_frame_funcs = {};
		FuncsVector_t<Plugins::BeforeStep_t> before_step_funcs = {};
		FuncsVector_t<Plugins::AfterStep_t> after_step_funcs = {};

		std::string active_source = "Explore";
		std::string source = "Explore";
		void* command_queue = nullptr;
		bool running = false;
		Explore::API* api = nullptr;

		using DependencyGraph = boost::directed_graph<Plugins::Plugin*>;
		using ReverseDependencyGraph = boost::reverse_graph<DependencyGraph>;
		using Vertex = DependencyGraph::vertex_descriptor;
		using DependencyMap = std::unordered_map<std::string, Vertex>;

		DependencyGraph dependency_graph = {};
		DependencyMap dependency_map = {};
	};

	std::expected<Config, int> GetConfig(State& state, int argc, char** argv);
}

#endif // !STATE_HPP_

