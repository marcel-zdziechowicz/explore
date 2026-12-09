#include <print>
#include <explore/explore.hpp>

static constexpr std::string_view PLUGIN_NAME = "Plugin J";

namespace Explore::Plugins {

	extern "C"
	__attribute__((visibility("default")))
	bool ExplorePlugin_Name(std::string_view& name) {
		std::println("{} - Name", PLUGIN_NAME);
		name = PLUGIN_NAME;
		return true;
	}

	extern "C"
	__attribute__((visibility("default")))
	bool ExplorePlugin_Dependencies(std::vector<std::string_view>& dependencies) {
		std::println("{} - Dependencies", PLUGIN_NAME);
		dependencies = {};
		// dependencies = { "NonExistentDependency" };
		return true;
	}

	extern "C"
	__attribute__((visibility("default")))
	bool ExplorePlugin_Init(API& explore, Plugin& plugin) {
		explore.Log(DEBUG, std::format("{} - Init", PLUGIN_NAME));
		
		plugin.StartFrame = { StartFrame, 0 };
		plugin.EndFrame = { EndFrame, 0 };
		plugin.BeforeStep = { BeforeStep, 0 };
		plugin.AfterStep = { AfterStep, 0 };
		plugin.Cleanup = Cleanup;

		return true;
	}

	bool StartFrame(API& explore) {
		explore.Log(DEBUG, std::format("{} - StartFrame", PLUGIN_NAME));
		return true;
	}

	bool EndFrame(API& explore) {
		explore.Log(DEBUG, std::format("{} - EndFrame", PLUGIN_NAME));
		return true;
	}

	bool BeforeStep(API& explore) {
		explore.Log(DEBUG, std::format("{} - BeforeStep", PLUGIN_NAME));
		return true;
	}

	bool AfterStep(API& explore) {
		explore.Log(DEBUG, std::format("{} - AfterStep", PLUGIN_NAME));
		return true;
	}

	bool Cleanup(API& explore) {
		explore.Log(DEBUG, std::format("{} - Cleanup", PLUGIN_NAME));
		return true;
	}
}

