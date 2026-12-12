#include "explore/addons.hpp"

namespace Explore {
	namespace fs = std::filesystem;

	bool BuildAddon(State& state, const char* addon, const fs::path& path) {
		// TODO: Handle addon different than "simulation" or "plugin"

		if (not fs::is_directory(path)) {
			Log(state, WARNING, std::format("Path {} is not a directory.", path));
			return false;
		}

		const auto cmake_path = path / "CMakeLists.txt";
		if (not fs::exists(cmake_path)) {
			Log(state, WARNING, std::format("No 'CMakeLists.txt' found in {}.", path));
			return false;
		}

		const auto addon_source = path / std::format("{}.cpp", addon);
		if (not fs::exists(addon_source)) {
			Log(state, WARNING, std::format("No {} found in {}.", addon_source, path));
			return false;
		}

		const auto build_path = path / "build";
		const auto command = std::format(
			"cmake -S {} -B {} >/dev/null 2>&1 "
			"&& cmake --build {} >/dev/null 2>&1",
			path, build_path, build_path);
		auto status = std::system(command.c_str());

		if (status != 0) {
			Log(state, ERROR, "To print cmake errors change the cmake command first in BuildAddon");
			Log(state, ERROR, std::format("Building {} '{}' failed with status code: {}.",
				addon, path.filename(), status));
			return false;
		}

		return true;
	}
}

