#ifndef ENGINE_API_HPP_
#define ENGINE_API_HPP_

#include "explore/logger.hpp"

namespace Explore {
	struct State;
	class API {
		public:
			API(State& state): mState{state} {};

			// What addon can do with the application
			void Shutdown();
			void Restart();
			void Recompile();
			void Log(LogLevel log_level, const std::string& message, std::source_location location = std::source_location::current());

			// What addon can do with simulations
			void GetSimulations() const;
			void GetSimulation() const;
			void GetSimulationData(const void** data, int layout);
			void SelectSimulation();
			void InitializeSimulation();
			void UnloadSimulation();
			void StopSimulation();
			void StartSimulation();
			void ResumeSimulation();
			void RestartSimulation();

			// What addon can do with plugins
			void GetPlugins() const;
			void GetPlugin() const;
			void LoadPlugin();
			void LoadPlugins();
			void ReloadPlugins();
			void ReloadPlugin();
			void UnloadPlugin();
			void UnloadPlugins();
		
			// What plugin can do with itself
			void RequestUnload();
		private:
			State& mState;
	};
}

#endif // !ENGINE_API_HPP_
