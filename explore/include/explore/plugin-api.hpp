#ifndef PLUGIN_API_HPP_	
#define PLUGIN_API_HPP_

#include <string_view>
#include <filesystem>
#include <vector>

namespace Explore {
	class API;
}

namespace Explore::Plugins {
	struct Plugin;

	bool StartFrame(API& api);
	bool EndFrame(API& api);
	bool BeforeStep(API& api);
	bool AfterStep(API& api);
	bool Cleanup(API& api);

	using StartFrame_t = decltype(StartFrame);
	using EndFrame_t = decltype(EndFrame);
	using BeforeStep_t = decltype(BeforeStep);
	using AfterStep_t = decltype(AfterStep);
	using Cleanup_t = decltype(Cleanup);
	using Init_t = bool (API&, Plugin&);
	using Name_t = void (std::string_view& name);
	using Dependencies_t = void (std::vector<std::string_view>&);

	extern "C"
	struct Plugin {
		std::string_view name;
		std::string_view description;
		std::string_view author;
		std::string_view version;
		std::vector<std::string_view> dependencies;
		std::pair<StartFrame_t*, std::size_t> StartFrame;
		std::pair<EndFrame_t*, std::size_t> EndFrame;
		std::pair<BeforeStep_t*, std::size_t> BeforeStep;
		std::pair<AfterStep_t*, std::size_t> AfterStep;
		Cleanup_t* Cleanup;
		Init_t* Init;
		Name_t* Name;
		Dependencies_t* Dependencies;
		std::filesystem::path path;
		void* handle;
	};
}

#endif // !PLUGIN_API_HPP_	
