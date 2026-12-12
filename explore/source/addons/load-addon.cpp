#include "explore/addons.hpp"

namespace Explore {
	namespace fs = std::filesystem;

	void* LoadAddon(State& state, const char* addon, const fs::path& path) {
		// TODO: Handle addon different than "simulation" or "plugin"

		if (not fs::is_directory(path)) {
			Log(state, WARNING, std::format("Path {} is not a directory.", path));
			return nullptr;
		}

		const auto addon_path = path / std::format("build/lib{}.so", addon);

		std::string capitalized_addon = addon;
		capitalized_addon[0] = std::toupper(addon[0]);
		if (not fs::exists(addon_path)) {
			Log(state, ERROR, std::format("{} at {} doesn't exist.",
				capitalized_addon, addon_path));
			return nullptr;
		}

		dlerror(); // Discards all errors
		void* handle = dlopen(addon_path.c_str(), RTLD_NOW | RTLD_LOCAL);
		if (handle == nullptr) {
			Log(state, ERROR, std::format("Failed dlopen - {}.", dlerror()));
			return nullptr;
		}

		return handle;
	}
}
