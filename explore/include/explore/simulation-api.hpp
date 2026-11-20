#ifndef SIMULATION_API_HPP_	
#define SIMULATION_API_HPP_

#include <string_view>
#include <filesystem>

namespace Explore {
	class API;
}

namespace Explore::Simulations {
	struct Simulation;

	void RunStep(API& api, double dt);
	void Cleanup(API& api);

	using RunStep_t = decltype(RunStep);
	using Cleanup_t = decltype(Cleanup);
	using Init_t = bool (API&, Simulation&);

	extern "C"
	struct Simulation {
		std::string_view name;
		std::string_view description;
		std::string_view author;
		std::string_view version;
		void* data;
		RunStep_t* RunStep;
		Cleanup_t* Cleanup;
		std::filesystem::path path;
		void* handle;
	};
}

#endif // !SIMULATION_API_HPP_	
